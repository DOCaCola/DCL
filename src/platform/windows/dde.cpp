#include "cold_code.hpp"
#include <dcl/compiled_form_values.hpp>
#include <dcl/windows_dde.hpp>
#include "../../core/form_publication.hpp"
#include <dcl/windows_dialogs.hpp>
#include <dcl/windows_metadata_rows.hpp>
#include "owned_forms_access.hpp"
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <map>
#include <system_error>

namespace Dcl
{
	namespace Detail
	{
		namespace
		{
			struct TDdeString
			{
				DWORD Instance;
				HSZ Handle;

				TDdeString(DWORD I, std::wstring_view Text)
					: Instance(I)
					, Handle(nullptr)
				{
					if (Text.empty() || Text.size() > 255 || Text.find(L'\0') != Text.npos)
						throw std::invalid_argument("DDE names must contain 1 to 255 characters.");
					Handle = DdeCreateStringHandleW(I, std::wstring(Text).c_str(), CP_WINUNICODE);
					if (!Handle)
						throw std::system_error(DdeGetLastError(I), std::system_category(), "Create DDE name");
				}

				~TDdeString()
				{
					if (Handle)
						DdeFreeStringHandle(Instance, Handle);
				}
			};

			std::wstring DdeName(DWORD I, HSZ Name)
			{
				wchar_t Text[256]{};
				return { Text, DdeQueryStringW(I, Name, Text, 256, CP_WINUNICODE) };
			}

			bool SameName(std::wstring_view A, std::wstring_view B)
			{
				return CompareStringOrdinal(A.data(), static_cast<int>(A.size()), B.data(), static_cast<int>(B.size()), TRUE) == CSTR_EQUAL;
			}

			UINT ClipboardFormat(TDdeTextFormat Format)
			{
				return Format == TDdeTextFormat::Unicode ? CF_UNICODETEXT : CF_TEXT;
			}

			std::wstring DdeText(HDDEDATA Data, UINT Format)
			{
				DWORD Length{};
				const auto* Bytes = DdeAccessData(Data, &Length);
				if (!Bytes)
					throw std::runtime_error("DDE data is unavailable.");

				struct TAccess
				{
					HDDEDATA Data;

					~TAccess()
					{
						DdeUnaccessData(Data);
					}
				} Access{ Data };

				if (Format == CF_UNICODETEXT)
				{
					if (Length % sizeof(wchar_t))
						throw std::invalid_argument("Invalid Unicode DDE text.");
					const auto* First = reinterpret_cast<const wchar_t*>(Bytes);
					return { First, std::find(First, First + Length / sizeof(wchar_t), L'\0') };
				}
				const auto* First = reinterpret_cast<const char*>(Bytes);
				const int N = static_cast<int>(std::find(First, First + Length, '\0') - First);
				if (!N)
					return {};
				const int Size = MultiByteToWideChar(CP_ACP, 0, First, N, nullptr, 0);
				std::wstring Value(Size, L'\0');
				if (!MultiByteToWideChar(CP_ACP, 0, First, N, Value.data(), Size))
					throw std::system_error(GetLastError(), std::system_category(), "Decode DDE text");
				return Value;
			}

			std::string Ansi(std::wstring_view V)
			{
				if (V.empty())
					return {};
				if (V.size() > INT_MAX)
					throw std::length_error("DDE text is too large.");
				const auto Page = GetACP();
				const bool Utf8 = Page == CP_UTF8;
				const DWORD Flags = Utf8 ? WC_ERR_INVALID_CHARS : WC_NO_BEST_FIT_CHARS;
				BOOL Loss = FALSE;
				auto* UsedDefault = Utf8 ? nullptr : &Loss;
				const int Length = static_cast<int>(V.size());
				const int N = WideCharToMultiByte(Page, Flags, V.data(), Length, nullptr, 0, nullptr, UsedDefault);
				std::string Value(N, '\0');
				if (!N || !WideCharToMultiByte(Page, Flags, V.data(), Length, Value.data(), N, nullptr, UsedDefault) || Loss)
					throw std::invalid_argument("DDE text cannot be represented in the active code page.");
				return Value;
			}

			HDDEDATA SendDdeText(std::wstring Value, UINT Format, auto Send)
			{
				if (Format == CF_UNICODETEXT)
				{
					if (Value.size() >= MAXDWORD / sizeof(wchar_t))
						throw std::length_error("DDE text is too large.");
					return Send(reinterpret_cast<BYTE*>(Value.data()), static_cast<DWORD>((Value.size() + 1) * sizeof(wchar_t)));
				}
				auto Bytes = Ansi(Value);
				return Send(reinterpret_cast<BYTE*>(Bytes.data()), static_cast<DWORD>(Bytes.size() + 1));
			}

			TForm* DdeForm(const TComponent& C)
			{
				for (auto* Owner = C.GetOwner(); Owner; Owner = Owner->GetOwner())
					if (Owner->GetClassIdentity().IsA(TForm::StaticIdentity()))
						return static_cast<TForm*>(Owner);
				return nullptr;
			}

			std::wstring ComponentName(const TComponent& C)
			{
				const auto N = C.GetName();
				return { N.begin(), N.end() };
			}

			std::wstring ItemTopic(const TDdeServerItem& I)
			{
				if (auto* C = I.GetServerConv().Get())
					return ComponentName(*C);
				if (auto* Owner = I.GetOwner(); Owner && Owner->GetClassIdentity().IsA(TForm::StaticIdentity()))
					return std::wstring(static_cast<TForm&>(*Owner).GetCaption());
				return {};
			}
		} // namespace

		struct TDdeService : std::enable_shared_from_this<TDdeService>
		{
			DWORD Instance{};
			std::unique_ptr<TDdeString> Service;
			std::vector<TComponentRef<TDdeClientConv>> Clients;
			std::vector<TComponentRef<TDdeServerConv>> Servers;
			std::vector<TComponentRef<TDdeClientItem>> ClientItems;
			std::vector<TComponentRef<TDdeServerItem>> ServerItems;

			struct TConversation
			{
				TComponentRef<TDdeServerConv> Server;
				std::wstring Topic;
			};

			std::map<HCONV, TConversation> Conversations;

			static std::weak_ptr<TDdeService>& Current()
			{
				static thread_local std::weak_ptr<TDdeService> Service;
				return Service;
			}

			static std::shared_ptr<TDdeService> Acquire()
			{
				auto Result = Current().lock();
				if (!Result)
				{
					Result = std::make_shared<TDdeService>();
					const auto Error = DdeInitializeW(&Result->Instance, Callback, APPCLASS_STANDARD, 0);
					if (Error)
						throw std::system_error(Error, std::system_category(), "Initialize DDE");
					Current() = Result;
				}
				return Result;
			}

			~TDdeService()
			{
				if (Service)
					DdeNameService(Instance, Service->Handle, nullptr, DNS_UNREGISTER);
				Service.reset();
				if (Instance)
					DdeUninitialize(Instance);
			}

			void RegisterServer()
			{
				if (Service)
					return;
				auto Name = std::make_unique<TDdeString>(Instance, TDdeServerConv::GetServiceName());
				if (!DdeNameService(Instance, Name->Handle, nullptr, DNS_REGISTER))
					throw std::system_error(DdeGetLastError(Instance), std::system_category(), "Register DDE service");
				Service = std::move(Name);
			}

			TComponentRef<TDdeServerConv> Server(std::wstring_view Topic)
			{
				for (auto R : Servers)
					if (R && R.Get()->IsApplicationReady() && SameName(ComponentName(*R.Get()), Topic))
						return R;
				return {};
			}

			TComponentRef<TDdeServerItem> Item(std::wstring_view Topic, std::wstring_view Name)
			{
				for (auto R : ServerItems)
					if (R && R.Get()->IsApplicationReady() && SameName(ItemTopic(*R.Get()), Topic) && SameName(ComponentName(*R.Get()), Name))
						return R;
				return {};
			}

			static HDDEDATA CALLBACK Callback(UINT Type, UINT Format, HCONV Handle, HSZ TopicName, HSZ ItemName, HDDEDATA Data, ULONG_PTR, ULONG_PTR);
			void Advise(TDdeClientItem&, bool);
			void Disconnected(HCONV Handle);
			void Refresh(TDdeClientItem&);
			void Deliver(TDdeClientItem&, std::wstring);
			void Publish(TDdeServerItem&);
		};

		HDDEDATA CALLBACK TDdeService::Callback(
			UINT Type, UINT Format, HCONV Handle, HSZ TopicName, HSZ ItemName, HDDEDATA Data, ULONG_PTR, ULONG_PTR)
		{
			auto Manager = Current().lock();
			if (!Manager)
				return nullptr;
			TComponentRef<TForm> ReportTo;
			const auto Event = [&](TComponent& C, auto Call)
			{
				if (auto* Form = DdeForm(C))
					ReportTo = TComponentRef<TForm>(*Form);
				TDispatchScope Scope(C.GetContext());
				Call();
			};
			try
			{
				if (Type == XTYP_CONNECT || Type == XTYP_CONNECT_CONFIRM)
				{
					if (!Manager->Service || DdeCmpStringHandles(Manager->Service->Handle, ItemName) != 0)
						return nullptr;
					const auto Topic = DdeName(Manager->Instance, TopicName);
					auto Server = Manager->Server(Topic);
					const bool Found = Server ||
						std::ranges::any_of(Manager->ServerItems,
							[&](const auto& I)
							{
								return I && I.Get()->IsApplicationReady() && SameName(ItemTopic(*I.Get()), Topic);
							});
					if (!Found)
						return nullptr;
					if (Type == XTYP_CONNECT_CONFIRM)
					{
						Manager->Conversations[Handle] = { Server, Topic };
						if (Server)
							Event(*Server.Get(),
								[&]
								{
									Server.Get()->Open_.Invoke();
								});
					}
					return reinterpret_cast<HDDEDATA>(TRUE);
				}
				if (Type == XTYP_DISCONNECT)
				{
					auto Gone = Manager->Conversations.extract(Handle);
					if (!Gone.empty())
					{
						auto R = Gone.mapped().Server;
						if (R)
							Event(*R.Get(),
								[&]
								{
									R.Get()->Close_.Invoke();
								});
					}
				}
				if (Type == XTYP_DISCONNECT || Type == XTYP_ADVDATA)
				{
					const auto Clients = Manager->Clients;
					for (auto R : Clients)
						if (R && R.Get()->Conversation_ == Handle)
						{
							if (Type == XTYP_DISCONNECT)
							{
								R.Get()->Conversation_ = nullptr;
								Manager->Disconnected(Handle);
								Event(*R.Get(),
									[&]
									{
										R.Get()->Close_.Invoke();
									});
							}
							else
							{
								if (Format != ClipboardFormat(R.Get()->TextFormat_))
									return nullptr;
								const auto Name = DdeName(Manager->Instance, ItemName);
								const auto Items = Manager->ClientItems;
								for (auto Item : Items)
									if (Item && Item.Get()->Subscription_ == Handle && Item.Get()->SubscriptionFormat_ == Format &&
										SameName(Item.Get()->Item_, Name))
										Event(*Item.Get(),
											[&]
											{
												Manager->Deliver(*Item.Get(), DdeText(Data, Format));
											});
								return reinterpret_cast<HDDEDATA>(DDE_FACK);
							}
						}
					return nullptr;
				}
				const auto It = Manager->Conversations.find(Handle);
				if (It == Manager->Conversations.end())
					return nullptr;
				if (Type == XTYP_EXECUTE)
				{
					auto R = It->second.Server;
					if (!R || !R.Get()->ExecuteMacro_.GetReceiver())
						return nullptr;
					const TDdeMacro Message{ ParseStringListLines(DdeText(Data, CF_UNICODETEXT)) };
					Event(*R.Get(),
						[&]
						{
							R.Get()->ExecuteMacro_.Invoke(Message);
						});
					return reinterpret_cast<HDDEDATA>(DDE_FACK);
				}
				if (Format != CF_TEXT && Format != CF_UNICODETEXT)
					return nullptr;
				auto R = Manager->Item(It->second.Topic, DdeName(Manager->Instance, ItemName));
				if (!R)
					return nullptr;
				if (Type == XTYP_ADVSTART)
					return reinterpret_cast<HDDEDATA>(TRUE);
				if (Type == XTYP_REQUEST || Type == XTYP_ADVREQ)
				{
					return SendDdeText(SerializeStringListLines(R.Get()->Lines_), Format,
						[&](BYTE* Bytes, DWORD Count)
						{
							return DdeCreateDataHandle(Manager->Instance, Bytes, Count, 0, ItemName, Format, 0);
						});
				}
				if (Type == XTYP_POKE)
				{
					const auto Value = ParseStringListLines(DdeText(Data, Format));
					Event(*R.Get(),
						[&]
						{
							R.Get()->SetLines(Value);
							if (R)
								R.Get()->PokeData_.Invoke();
						});
					return reinterpret_cast<HDDEDATA>(DDE_FACK);
				}
			}
			catch (...)
			{
				if (ReportTo)
					TFormAccess::Report(*ReportTo.Get(), std::current_exception());
			}
			return nullptr;
		}

		void TDdeService::Deliver(TDdeClientItem& Item, std::wstring Text)
		{
			if (!Item.Conv_.Get()->Format_)
			{
				for (auto& C : Text)
				{
					if (C < L' ')
						C = L' ';
				}
			}
			auto Lines = ParseStringListLines(Text);
			if (Lines == Item.Lines_)
				return;
			Item.Lines_ = std::move(Lines);
			Item.Change_.Invoke();
		}

		void TDdeService::Refresh(TDdeClientItem& Item)
		{
			if (Item.Conv_ && Item.Conv_.Get()->Conversation_ && !Item.Item_.empty())
			{
				TDispatchScope Scope(Item.GetContext());
				const TComponentRef<TDdeClientItem> Self(Item);
				const auto Conversation = Item.Conv_;
				const auto Handle = Conversation.Get()->Conversation_;
				const auto Name = Item.Item_;
				auto Text = Conversation.Get()->RequestData(Name);
				if (Self && Conversation && Conversation.Get()->Conversation_ == Handle && Item.Conv_.Get() == Conversation.Get() &&
					Item.Item_ == Name)
					Deliver(Item, std::move(Text));
			}
		}

		void TDdeService::Advise(TDdeClientItem& Item, bool Start)
		{
			if (!Start)
			{
				const auto Conversation = std::exchange(Item.Subscription_, nullptr);
				const auto Name = std::exchange(Item.SubscriptionName_, nullptr);
				const auto Format = Item.SubscriptionFormat_;
				if (!Conversation)
					return;
				const bool Shared = std::ranges::any_of(ClientItems,
					[&](const auto& R)
					{
						return R && R.Get()->Subscription_ == Conversation && DdeCmpStringHandles(R.Get()->SubscriptionName_, Name) == 0;
					});
				if (!Shared)
					DdeClientTransaction(nullptr, 0, Conversation, Name, Format, XTYP_ADVSTOP, 1000, nullptr);
				DdeFreeStringHandle(Instance, Name);
				return;
			}
			if (Item.Subscription_ || !Item.Conv_ || !Item.Conv_.Get()->Conversation_ || Item.Item_.empty())
				return;
			const auto Conversation = Item.Conv_.Get()->Conversation_;
			const auto Format = ClipboardFormat(Item.Conv_.Get()->TextFormat_);
			TDdeString Name(Instance, Item.Item_);
			const bool Shared = std::ranges::any_of(ClientItems,
				[&](const auto& R)
				{
					return R && R.Get()->Subscription_ == Conversation && DdeCmpStringHandles(R.Get()->SubscriptionName_, Name.Handle) == 0;
				});
			if (!Shared && !DdeClientTransaction(nullptr, 0, Conversation, Name.Handle, Format, XTYP_ADVSTART, 1000, nullptr))
				throw std::system_error(DdeGetLastError(Instance), std::system_category(), "Start DDE item advice");
			Item.Subscription_ = Conversation;
			Item.SubscriptionFormat_ = Format;
			Item.SubscriptionName_ = std::exchange(Name.Handle, nullptr);
			const TComponentRef<TDdeClientItem> Self(Item);
			try
			{
				Refresh(Item);
			}
			catch (...)
			{
				if (Self && Item.Subscription_ == Conversation)
					Advise(Item, false);
				throw;
			}
		}

		void TDdeService::Disconnected(HCONV Handle)
		{
			for (auto R : ClientItems)
				if (R && R.Get()->Subscription_ == Handle)
				{
					R.Get()->Subscription_ = nullptr;
					DdeFreeStringHandle(Instance, std::exchange(R.Get()->SubscriptionName_, nullptr));
				}
		}

		void TDdeService::Publish(TDdeServerItem& I)
		{
			auto Topic = ItemTopic(I);
			if (Topic.empty() || I.GetName().empty() || !I.IsApplicationReady())
				return;
			TDdeString TopicId(Instance, Topic), ItemId(Instance, ComponentName(I));
			if (!DdePostAdvise(Instance, TopicId.Handle, ItemId.Handle))
				throw std::system_error(DdeGetLastError(Instance), std::system_category(), "Publish DDE item change");
		}

		struct TDdeDocumentService final : TLoadedService
		{
			void Activate(TComponent& Root) const override
			{
				if (auto Service = TDdeService::Current().lock())
				{
					const auto InDocument = [&](const TComponent& Client)
					{
						for (const auto* Owner = Client.GetOwner(); Owner; Owner = Owner->GetOwner())
							if (Owner == &Root)
								return true;
						return false;
					};
					const auto Clients = Service->Clients;
					for (auto R : Clients)
						if (R && InDocument(*R.Get()) && !R.Get()->IsConnected() && R.Get()->GetConnectMode() == TDdeConnectMode::Automatic &&
							!R.Get()->GetDdeService().empty() && !R.Get()->GetDdeTopic().empty())
							R.Get()->OpenLink();
				}
			}
		};
	} // namespace Detail

	using Detail::TDdeService;

	std::wstring TDdeServerConv::GetServiceName()
	{
		std::wstring Path(32768, L'\0');
		const auto N = GetModuleFileNameW(nullptr, Path.data(), static_cast<DWORD>(Path.size()));
		if (!N || N == Path.size())
			throw std::system_error(GetLastError(), std::system_category(), "Get DDE application name");
		Path.resize(N);
		auto File = std::filesystem::path(Path).filename().native();
		return File.substr(0, File.find(L'.'));
	}

	TDdeClientConv::TDdeClientConv(TConstructionKey Key)
		: TComponent(Key)
		, Open_(*this)
		, Close_(*this)
	{
		if (GetMode() == TCreationMode::Runtime)
		{
			Manager_ = TDdeService::Acquire();
			Manager_->Clients.emplace_back(*this);
			static const Detail::TDdeDocumentService Service;
			Service.Register(*this);
		}
	}

	TDdeServerConv::TDdeServerConv(TConstructionKey Key)
		: TComponent(Key)
		, Open_(*this)
		, Close_(*this)
		, ExecuteMacro_(*this)
	{
		if (GetMode() == TCreationMode::Runtime)
		{
			Manager_ = TDdeService::Acquire();
			Manager_->RegisterServer();
			Manager_->Servers.emplace_back(*this);
		}
	}

	TDdeClientItem::TDdeClientItem(TConstructionKey Key)
		: TComponent(Key)
		, Change_(*this)
	{
		if (GetMode() == TCreationMode::Runtime)
		{
			Manager_ = TDdeService::Acquire();
			Manager_->ClientItems.emplace_back(*this);
		}
	}

	TDdeServerItem::TDdeServerItem(TConstructionKey Key)
		: TComponent(Key)
		, Change_(*this)
		, PokeData_(*this)
	{
		if (GetMode() == TCreationMode::Runtime)
		{
			Manager_ = TDdeService::Acquire();
			Manager_->RegisterServer();
			Manager_->ServerItems.emplace_back(*this);
		}
	}

	TDdeClientConv::~TDdeClientConv() noexcept = default;
	TDdeServerConv::~TDdeServerConv() noexcept = default;
	TDdeClientItem::~TDdeClientItem() noexcept = default;
	TDdeServerItem::~TDdeServerItem() noexcept = default;

	void TDdeClientConv::PrepareDisposal() noexcept
	{
		if (Manager_)
		{
			if (auto H = std::exchange(Conversation_, nullptr))
			{
				Manager_->Disconnected(H);
				DdeDisconnect(H);
			}
			std::erase_if(Manager_->Clients,
				[&](const auto& R)
				{
					return R.GetIdentity() == GetIdentity();
				});
		}
		TComponent::PrepareDisposal();
	}

	void TDdeServerConv::PrepareDisposal() noexcept
	{
		if (Manager_)
		{
			for (;;)
			{
				const auto It = std::ranges::find_if(Manager_->Conversations,
					[&](const auto& Entry)
					{
						return Entry.second.Server.GetIdentity() == GetIdentity();
					});
				if (It == Manager_->Conversations.end())
					break;
				const auto H = It->first;
				Manager_->Conversations.erase(It);
				DdeDisconnect(H);
			}
			std::erase_if(Manager_->Servers,
				[&](const auto& R)
				{
					return R.GetIdentity() == GetIdentity();
				});
		}
		TComponent::PrepareDisposal();
	}

	void TDdeClientItem::PrepareDisposal() noexcept
	{
		if (Manager_)
		{
			Manager_->Advise(*this, false);
			std::erase_if(Manager_->ClientItems,
				[&](const auto& R)
				{
					return R.GetIdentity() == GetIdentity();
				});
		}
		TComponent::PrepareDisposal();
	}

	void TDdeServerItem::PrepareDisposal() noexcept
	{
		if (Manager_)
			std::erase_if(Manager_->ServerItems,
				[&](const auto& R)
				{
					return R.GetIdentity() == GetIdentity();
				});
		TComponent::PrepareDisposal();
	}

	bool TDdeClientConv::SetLink(std::wstring_view Service, std::wstring_view Topic)
	{
		CheckMutable();
		TDispatchScope Scope(GetContext());
		const TComponentRef<TDdeClientConv> Self(*this);
		std::wstring NewService(Service), NewTopic(Topic);
		CloseLink();
		if (!Self)
			return false;
		Service_.swap(NewService);
		Topic_.swap(NewTopic);
		return !Manager_ || IsLoading() || Mode_ == TDdeConnectMode::Manual || Service_.empty() || Topic_.empty() || OpenLink();
	}

	bool TDdeClientConv::OpenLink()
	{
		CheckMutable();
		if (Conversation_)
			return true;
		if (!Manager_ || !IsApplicationReady() || Service_.empty() || Topic_.empty())
			return false;
		TDispatchScope Scope(GetContext());
		const TComponentRef<TDdeClientConv> Self(*this);
		const auto Manager = Manager_;
		Detail::TDdeString Service(Manager->Instance, Service_), Topic(Manager->Instance, Topic_);
		const auto Handle = DdeConnect(Manager->Instance, Service.Handle, Topic.Handle, nullptr);
		if (!Handle)
			return false;
		if (!Self)
		{
			DdeDisconnect(Handle);
			return false;
		}
		Conversation_ = Handle;
		try
		{
			const auto Items = Manager_->ClientItems;
			for (auto R : Items)
				if (Self && Conversation_ && R && R.Get()->GetDdeConv().Get() == Self.Get())
					Manager_->Advise(*R.Get(), true);
			if (Self && Conversation_)
				Open_.Invoke();
		}
		catch (...)
		{
			if (Self)
				CloseLink();
			throw;
		}
		return Self && Conversation_;
	}

	void TDdeClientConv::CloseLink()
	{
		CheckMutable();
		if (!Conversation_)
			return;
		TDispatchScope Scope(GetContext());
		const TComponentRef<TDdeClientConv> Self(*this);
		const auto H = std::exchange(Conversation_, nullptr);
		Manager_->Disconnected(H);
		DdeDisconnect(H);
		if (Self)
			Close_.Invoke();
	}

	bool TDdeClientConv::IsConnected() const
	{
		GetContext().CheckThread();
		return Conversation_ != nullptr;
	}

	std::wstring TDdeClientConv::RequestData(std::wstring_view Item) const
	{
		GetContext().CheckThread();
		if (!Conversation_)
			throw std::logic_error("DDE conversation is closed.");
		const auto Manager = Manager_;
		Detail::TDdeString ItemName(Manager->Instance, Item);
		const auto Format = Detail::ClipboardFormat(TextFormat_);
		auto Data = DdeClientTransaction(nullptr, 0, Conversation_, ItemName.Handle, Format, XTYP_REQUEST, 3000, nullptr);
		if (!Data)
			throw std::system_error(DdeGetLastError(Manager->Instance), std::system_category(), "Request DDE item");

		struct TData
		{
			HDDEDATA H;

			~TData()
			{
				DdeFreeDataHandle(H);
			}
		} Owned{ Data };

		return Detail::DdeText(Data, Format);
	}

	bool TDdeClientConv::PokeData(std::wstring_view Item, std::wstring_view Value) const
	{
		GetContext().CheckThread();
		if (!Conversation_)
			return false;
		Detail::TDdeString ItemName(Manager_->Instance, Item);
		const auto Format = Detail::ClipboardFormat(TextFormat_);
		return Detail::SendDdeText(std::wstring(Value), Format,
				   [&](BYTE* Bytes, DWORD Count)
				   {
					   return DdeClientTransaction(Bytes, Count, Conversation_, ItemName.Handle, Format, XTYP_POKE, 3000, nullptr);
				   }) != nullptr;
	}

	bool TDdeClientConv::ExecuteMacro(std::wstring_view Command) const
	{
		GetContext().CheckThread();
		if (!Conversation_)
			return false;
		std::wstring Copy(Command);
		return DdeClientTransaction(reinterpret_cast<BYTE*>(Copy.data()), static_cast<DWORD>((Copy.size() + 1) * sizeof(wchar_t)), Conversation_,
				   nullptr, 0, XTYP_EXECUTE, 3000, nullptr) != nullptr;
	}

	std::wstring_view TDdeClientConv::GetDdeService() const
	{
		GetContext().CheckThread();
		return Service_;
	}

	void TDdeClientConv::SetDdeService(std::wstring_view V)
	{
		if (V != Service_ && !SetLink(V, Topic_))
			throw std::runtime_error("DDE service did not accept the connection.");
	}

	std::wstring_view TDdeClientConv::GetDdeTopic() const
	{
		GetContext().CheckThread();
		return Topic_;
	}

	void TDdeClientConv::SetDdeTopic(std::wstring_view V)
	{
		if (V != Topic_ && !SetLink(Service_, V))
			throw std::runtime_error("DDE topic did not accept the connection.");
	}

	TDdeConnectMode TDdeClientConv::GetConnectMode() const
	{
		GetContext().CheckThread();
		return Mode_;
	}

	void TDdeClientConv::SetConnectMode(TDdeConnectMode V)
	{
		CheckMutable();
		if (V != TDdeConnectMode::Manual && V != TDdeConnectMode::Automatic)
			throw std::invalid_argument("Unknown DDE connection mode.");
		TDispatchScope Scope(GetContext());
		const TComponentRef<TDdeClientConv> Self(*this);
		if (V != Mode_ && V == TDdeConnectMode::Automatic && Manager_ && !IsLoading() && !Service_.empty() && !Topic_.empty() && !OpenLink())
			throw std::runtime_error("Automatic DDE connection failed.");
		if (Self)
			Mode_ = V;
	}

	void TDdeClientConv::Reconnect()
	{
		const TComponentRef<TDdeClientConv> Self(*this);
		CloseLink();
		if (Self && Mode_ == TDdeConnectMode::Automatic && !Service_.empty() && !Topic_.empty() && !OpenLink())
			throw std::runtime_error("Automatic DDE connection failed.");
	}

	TDdeTextFormat TDdeClientConv::GetTextFormat() const
	{
		GetContext().CheckThread();
		return TextFormat_;
	}

	void TDdeClientConv::SetTextFormat(TDdeTextFormat V)
	{
		CheckMutable();
		if (V != TDdeTextFormat::Ansi && V != TDdeTextFormat::Unicode)
			throw std::invalid_argument("Invalid DDE text format.");
		if (V == TextFormat_)
			return;
		TextFormat_ = V;
		if (Manager_ && IsApplicationReady())
			Reconnect();
	}

	bool TDdeClientConv::GetFormatChars() const
	{
		GetContext().CheckThread();
		return Format_;
	}

	void TDdeClientConv::SetFormatChars(bool V)
	{
		CheckMutable();
		if (Format_ == V)
			return;
		Format_ = V;
		if (!Manager_ || !Conversation_)
			return;
		const auto Manager = Manager_;
		const TComponentRef<TDdeClientConv> Self(*this);
		const auto Items = Manager->ClientItems;
		for (auto R : Items)
			if (Self && R && R.Get()->GetDdeConv().Get() == Self.Get())
				Manager->Refresh(*R.Get());
	}

	TComponentRef<TDdeClientConv> TDdeClientItem::GetDdeConv() const
	{
		GetContext().CheckThread();
		return Conv_ ? Conv_ : decltype(Conv_){};
	}

	void TDdeClientItem::SetDdeConv(TComponentRef<TDdeClientConv> V)
	{
		CheckMutable();
		if (V)
			CheckRelationship(*V.Get());
		if (Conv_.GetIdentity() != V.GetIdentity())
		{
			if (Manager_)
				Manager_->Advise(*this, false);
			Conv_ = V;
		}
		if (Manager_)
			Manager_->Advise(*this, true);
	}

	std::wstring_view TDdeClientItem::GetDdeItem() const
	{
		GetContext().CheckThread();
		return Item_;
	}

	void TDdeClientItem::SetDdeItem(std::wstring_view V)
	{
		CheckMutable();
		if (Item_ != V)
		{
			std::wstring Next(V);
			if (Manager_)
				Manager_->Advise(*this, false);
			Item_.swap(Next);
		}
		if (Manager_)
			Manager_->Advise(*this, true);
	}

	std::wstring TDdeClientItem::GetText() const
	{
		GetContext().CheckThread();
		return Lines_.GetCount() ? std::wstring(Lines_.GetValues().front()) : std::wstring{};
	}

	const TStringList& TDdeClientItem::GetLines() const
	{
		GetContext().CheckThread();
		return Lines_;
	}

	TComponentRef<TDdeServerConv> TDdeServerItem::GetServerConv() const
	{
		GetContext().CheckThread();
		return Conv_ ? Conv_ : decltype(Conv_){};
	}

	void TDdeServerItem::SetServerConv(TComponentRef<TDdeServerConv> V)
	{
		CheckMutable();
		if (V)
			CheckRelationship(*V.Get());
		Conv_ = V;
	}

	const TStringList& TDdeServerItem::GetLines() const
	{
		GetContext().CheckThread();
		return Lines_;
	}

	void TDdeServerItem::SetLines(const TStringList& V)
	{
		CheckMutable();
		if (Lines_ == V)
			return;
		Lines_ = V;
		if (!Manager_ || !IsApplicationReady())
			return;
		TDispatchScope Scope(GetContext());
		const TComponentRef<TDdeServerItem> Self(*this);
		Change_.Invoke();
		if (Self)
			Manager_->Publish(*this);
	}

	std::wstring TDdeServerItem::GetText() const
	{
		GetContext().CheckThread();
		return Lines_.GetCount() ? std::wstring(Lines_.GetValues().front()) : std::wstring{};
	}

	void TDdeServerItem::SetText(std::wstring_view Value)
	{
		SetLines(ParseStringListLines(Value));
	}

	TEvent<>& TDdeClientConv::GetOnOpen()
	{
		return Open_;
	}

	TEvent<>& TDdeClientConv::GetOnClose()
	{
		return Close_;
	}

	TEvent<>& TDdeServerConv::GetOnOpen()
	{
		return Open_;
	}

	TEvent<>& TDdeServerConv::GetOnClose()
	{
		return Close_;
	}

	TEvent<const TDdeMacro&>& TDdeServerConv::GetOnExecuteMacro()
	{
		return ExecuteMacro_;
	}

	TEvent<>& TDdeClientItem::GetOnChange()
	{
		return Change_;
	}

	TEvent<>& TDdeServerItem::GetOnChange()
	{
		return Change_;
	}

	TEvent<>& TDdeServerItem::GetOnPokeData()
	{
		return PokeData_;
	}

	namespace
	{
		struct TDdeClipboard
		{
			explicit TDdeClipboard(HWND Owner)
			{
				if (!OpenClipboard(Owner))
					throw std::system_error(GetLastError(), std::system_category(), "Open DDE clipboard");
			}

			~TDdeClipboard()
			{
				CloseClipboard();
			}
		};

		struct TClipboardBlock
		{
			HGLOBAL H{};

			explicit TClipboardBlock(std::span<const std::byte> Bytes)
			{
				H = GlobalAlloc(GMEM_MOVEABLE, Bytes.size());
				if (!H)
					throw std::bad_alloc();
				auto* P = GlobalLock(H);
				if (!P)
				{
					GlobalFree(H);
					throw std::system_error(GetLastError(), std::system_category(), "Lock DDE clipboard data");
				}
				std::memcpy(P, Bytes.data(), Bytes.size());
				GlobalUnlock(H);
			}

			~TClipboardBlock()
			{
				if (H)
					GlobalFree(H);
			}

			void Give(UINT Format)
			{
				if (!SetClipboardData(Format, H))
					throw std::system_error(GetLastError(), std::system_category(), "Publish DDE clipboard data");
				H = nullptr;
			}
		};

		UINT LinkFormat()
		{
			const auto F = RegisterClipboardFormatW(L"Link");
			if (!F)
				throw std::system_error(GetLastError(), std::system_category(), "Register DDE Link format");
			return F;
		}

		std::optional<std::array<std::wstring, 3>> ReadLink()
		{
			const auto Format = LinkFormat();
			if (!IsClipboardFormatAvailable(Format))
				return {};
			TDdeClipboard Clipboard(nullptr);
			const auto H = GetClipboardData(Format);
			const auto Size = GlobalSize(H);
			const auto* Data = static_cast<const char*>(GlobalLock(H));
			if (!Data)
				throw std::system_error(GetLastError(), std::system_category(), "Read DDE Link clipboard data");

			struct TUnlock
			{
				HGLOBAL H;

				~TUnlock()
				{
					GlobalUnlock(H);
				}
			} Lock{ H };

			const auto* Limit = Data + Size;
			std::array<std::wstring, 3> Result;
			for (auto& Value : Result)
			{
				const auto* End = std::find(Data, Limit, '\0');
				if (End == Limit || End == Data || End - Data > 1020)
					throw std::invalid_argument("Malformed DDE clipboard link.");
				int N = static_cast<int>(End - Data);
				Value.resize(MultiByteToWideChar(CP_ACP, 0, Data, N, nullptr, 0));
				if (!MultiByteToWideChar(CP_ACP, 0, Data, N, Value.data(), static_cast<int>(Value.size())))
					throw std::invalid_argument("Invalid DDE clipboard name.");
				Data = End + 1;
			}
			return Result;
		}
	} // namespace

	void TDdeServerItem::CopyToClipboard() const
	{
		GetContext().CheckThread();
		const auto* F = Detail::DdeForm(*this);
		if (!F || !F->GetHandle())
			throw std::logic_error("Copying a DDE link requires a realized owning form.");
		std::string Names;
		for (const auto& S : { TDdeServerConv::GetServiceName(), Detail::ItemTopic(*this), Detail::ComponentName(*this) })
		{
			if (S.empty())
				throw std::logic_error("DDE clipboard links require a service, topic and item name.");
			Names += Detail::Ansi(S);
			Names.push_back('\0');
		}
		Names.push_back('\0');
		const auto PlainText = SerializeStringListLines(Lines_);
		TClipboardBlock Link{ std::as_bytes(std::span(Names)) };
		TClipboardBlock Plain{ std::as_bytes(std::span(PlainText.c_str(), PlainText.size() + 1)) };
		const auto Format = LinkFormat();
		TDdeClipboard Clipboard(F->GetHandle());
		if (!EmptyClipboard())
			throw std::system_error(GetLastError(), std::system_category(), "Empty clipboard for DDE link");
		Link.Give(Format);
		Plain.Give(CF_UNICODETEXT);
	}

	bool TDdeClientConv::PasteLink()
	{
		const auto Link = ReadLink();
		return Link && SetLink((*Link)[0], (*Link)[1]);
	}

	bool TDdeClientItem::PasteLink()
	{
		CheckMutable();
		auto Link = ReadLink();
		if (!Link || !Conv_)
			return false;
		TDispatchScope Scope(GetContext());
		const TComponentRef<TDdeClientItem> Self(*this);
		const auto Conversation = Conv_;
		SetDdeItem(L"");
		if (!Self || !Conversation || !Conversation.Get()->SetLink((*Link)[0], (*Link)[1]))
			return false;
		if (!Self || !Conversation || Conv_.Get() != Conversation.Get())
			return false;
		SetDdeItem((*Link)[2]);
		return true;
	}

	DCL_BEGIN_COLD_CODE
#include "dde_metadata.inc"
	DCL_END_COLD_CODE
} // namespace Dcl
