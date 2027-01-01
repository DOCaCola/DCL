#include "color_mode.hpp"
#include <dcl/windows_web_browser.hpp>
#include "activex_host.hpp"
#include "edge_session.hpp"
#include <exdispid.h>

namespace Dcl::Detail
{
	namespace
	{
		std::wstring BrowserString(BSTR Value)
		{
			return Value ? std::wstring(Value, SysStringLen(Value)) : std::wstring{};
		}

		struct TBrowserArguments
		{
			DISPPARAMS& Params;

			VARIANT& At(UINT Index) const
			{
				if (Index >= Params.cArgs)
					throw DISP_E_BADPARAMCOUNT;
				auto* V = &Params.rgvarg[Params.cArgs - Index - 1];
				while (V->vt == (VT_BYREF | VT_VARIANT))
				{
					if (!V->pvarVal || V == V->pvarVal)
						throw DISP_E_TYPEMISMATCH;
					V = V->pvarVal;
				}
				return *V;
			}

			VARIANT& Typed(UINT Index, VARTYPE Type) const
			{
				auto& V = At(Index);
				if (V.vt != Type || ((Type & VT_BYREF) && !V.byref))
					throw DISP_E_TYPEMISMATCH;
				return V;
			}

			std::wstring Text(UINT Index) const
			{
				auto& V = At(Index);
				return V.vt == VT_EMPTY ? std::wstring{} : BrowserString(Typed(Index, VT_BSTR).bstrVal);
			}
		};

		struct TBrowserSink final : RuntimeClass<RuntimeClassFlags<ClassicCom>, ChainInterfaces<DWebBrowserEvents2, IDispatch>>
		{
			TComponentRef<TWebBrowser> Owner;
			bool CanGoBack = false, CanGoForward = false;

			HRESULT STDMETHODCALLTYPE GetTypeInfoCount(UINT* Count) override
			{
				if (!Count)
					return E_POINTER;
				*Count = 0;
				return S_OK;
			}

			HRESULT STDMETHODCALLTYPE GetTypeInfo(UINT, LCID, ITypeInfo**) override
			{
				return E_NOTIMPL;
			}

			HRESULT STDMETHODCALLTYPE GetIDsOfNames(REFIID, LPOLESTR*, UINT, LCID, DISPID*) override
			{
				return DISP_E_UNKNOWNNAME;
			}

			HRESULT STDMETHODCALLTYPE Invoke(DISPID Id, REFIID, LCID, WORD, DISPPARAMS* Params, VARIANT*, EXCEPINFO*, UINT*) override
			{
				if (!Owner)
					return S_OK;
				if (!Params)
					return E_POINTER;
				try
				{
					auto& C = *Owner.Get();
					TDispatchScope Scope(C.GetContext());
					const TBrowserArguments Args{ *Params };
					switch (Id)
					{
						case DISPID_BEFORENAVIGATE2:
						{
							auto* Cancel = Args.Typed(6, VT_BOOL | VT_BYREF).pboolVal;
							auto& Flags = Args.At(2);
							TBrowserBeforeNavigate Event{ { Args.Typed(0, VT_DISPATCH).pdispVal, Args.Text(1) },
								Flags.vt == VT_EMPTY ? 0 : Args.Typed(2, VT_I4).lVal, Args.Text(3), Args.At(4), Args.Text(5),
								*Cancel != VARIANT_FALSE };
							C.GetOnBeforeNavigate2().Invoke(Event);
							*Cancel = Event.Cancel ? VARIANT_TRUE : VARIANT_FALSE;
							break;
						}
						case DISPID_NAVIGATECOMPLETE2:
						case DISPID_DOCUMENTCOMPLETE:
						{
							TBrowserNavigation Event{ Args.Typed(0, VT_DISPATCH).pdispVal, Args.Text(1) };
							(Id == DISPID_DOCUMENTCOMPLETE ? C.GetOnDocumentComplete() : C.GetOnNavigateComplete2()).Invoke(Event);
							break;
						}
						case DISPID_TITLECHANGE:
							C.GetOnTitleChange().Invoke(Args.Text(0));
							break;
						case DISPID_STATUSTEXTCHANGE:
							C.GetOnStatusTextChange().Invoke(Args.Text(0));
							break;
						case DISPID_COMMANDSTATECHANGE:
						{
							const auto Command = Args.Typed(0, VT_I4).lVal;
							const bool Enabled = Args.Typed(1, VT_BOOL).boolVal != VARIANT_FALSE;
							bool Changed = false;
							if (Command == CSC_NAVIGATEBACK)
								Changed = std::exchange(CanGoBack, Enabled) != Enabled;
							else if (Command == CSC_NAVIGATEFORWARD)
								Changed = std::exchange(CanGoForward, Enabled) != Enabled;
							const ComPtr<TBrowserSink> Self(this);
							C.GetOnCommandStateChange().Invoke(Command, Enabled);
							if (Changed && Owner)
								C.GetOnHistoryChanged().Invoke();
							break;
						}
						case DISPID_PROGRESSCHANGE:
							C.GetOnProgressChange().Invoke(Args.Typed(0, VT_I4).lVal, Args.Typed(1, VT_I4).lVal);
							break;
						case DISPID_NEWWINDOW2:
						{
							auto** Target = Args.Typed(0, VT_BYREF | VT_DISPATCH).ppdispVal;
							auto* Cancel = Args.Typed(1, VT_BYREF | VT_BOOL).pboolVal;
							TBrowserNewWindow Event{ *Target, *Cancel != VARIANT_FALSE };
							C.GetOnNewWindow2().Invoke(Event);
							if (*Target)
								(*Target)->Release();
							*Target = Event.Browser.Detach();
							*Cancel = Event.Cancel ? VARIANT_TRUE : VARIANT_FALSE;
							break;
						}
					}
					return S_OK;
				}
				catch (HRESULT Error)
				{
					return Error;
				}
				catch (...)
				{
					return DISP_E_EXCEPTION;
				}
			}
		};
	} // namespace

	struct TWebBrowserHost
	{
		std::unique_ptr<TActiveXHost> Host;
		ComPtr<TBrowserSink> Sink;
		TBrowserEngine Engine = TBrowserEngine::IEOnly;
		std::wstring UserDataFolder, BrowserExecutableFolder;
		std::shared_ptr<TEdgeSession> Edge;
		TEvent<HRESULT> Created;
		TEvent<> HistoryChanged;
		bool Busy = false;
		READYSTATE Ready = READYSTATE_UNINITIALIZED;

		explicit TWebBrowserHost(TWebBrowser& C)
			: Created(C)
			, HistoryChanged(C)
		{
		}

		void Close()
		{
			if (auto Session = std::exchange(Edge, {}))
				Session->Close();
			if (Sink)
			{
				Sink->Owner = {};
				Sink.Reset();
			}
			Browser.Reset();
			Host.reset();
			Busy = false;
			Ready = READYSTATE_UNINITIALIZED;
		}

		void Open(TWebBrowser& C)
		{
			Close();
			const bool Prefer = Engine == TBrowserEngine::EdgeIfAvailable;
			if (Engine == TBrowserEngine::IEOnly ||
				(Prefer && EdgeRuntimeVersion(BrowserExecutableFolder) == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)))
			{
				OpenIE(C);
				return;
			}
			TEdgeOptions Options;
			Options.UserDataFolder = UserDataFolder;
			Options.BrowserExecutableFolder = BrowserExecutableFolder;
			Options.DefaultScriptDialogsEnabled = !C.Silent_;
			TEdgeCallbacks E;
			Ready = READYSTATE_LOADING;
			E.Created = [this](HRESULT R)
			{
				Ready = SUCCEEDED(R) ? READYSTATE_COMPLETE : READYSTATE_UNINITIALIZED;
				Created.Invoke(R);
			};
			E.Starting = [this, &C](TEdgeNavigationStarting& V)
			{
				Busy = true;
				Ready = READYSTATE_LOADING;
				const VARIANT Empty{};
				TBrowserBeforeNavigate Event{ { nullptr, V.URI }, 0, {}, Empty, {}, V.Cancel };
				C.GetOnBeforeNavigate2().Invoke(Event);
				V.Cancel = Event.Cancel;
			};
			E.Completed = [this, &C](const TEdgeNavigationResult& V)
			{
				Busy = false;
				Ready = READYSTATE_COMPLETE;
				const auto Session = Edge;
				const TComponentRef<TWebBrowser> Self(C);
				const TBrowserNavigation Navigation{ nullptr, Session->Source() };
				if (V.Success)
					C.GetOnDocumentComplete().Invoke(Navigation);
				if (Self && Edge == Session)
					C.GetOnNavigateComplete2().Invoke(Navigation);
			};
			E.Title = [&C](const std::wstring& V)
			{
				C.GetOnTitleChange().Invoke(V);
			};
			E.History = [this, &C]
			{
				const auto Session = Edge;
				const TComponentRef<TWebBrowser> Self(C);
				const bool Back = Session->CanGoBack();
				const bool Forward = Session->CanGoForward();
				C.GetOnCommandStateChange().Invoke(CSC_NAVIGATEBACK, Back);
				if (Self && Edge == Session)
					C.GetOnCommandStateChange().Invoke(CSC_NAVIGATEFORWARD, Forward);
				if (Self && Edge == Session)
					HistoryChanged.Invoke();
			};
			E.NewWindow = [&C](TEdgeNewWindow& V)
			{
				TBrowserNewWindow Event{ nullptr, V.Handled };
				C.GetOnNewWindow2().Invoke(Event);
				V.Handled = Event.Cancel;
			};
			auto Session = std::make_shared<TEdgeSession>(C, Options, std::move(E));
			Edge = Session;
			Session->Start();
		}

		void Reopen(TWebBrowser& C)
		{
			if (C.HandleAllocated() && C.GetMode() == TCreationMode::Runtime)
				Open(C);
		}

		ComPtr<IWebBrowser2> Browser;

		template<auto Field, auto Set>
		struct TWrite final : TPreparedPropertyWrite
		{
			TComponentRef<TWebBrowser> Owner;
			bool Before, Next;

			TWrite(TWebBrowser& C, bool V)
				: Owner(C)
				, Before(C.*Field)
				, Next(V)
			{
			}

			bool IsCurrent() const override
			{
				return Owner && Owner.Get()->*Field == Before;
			}

			void Publish() noexcept override
			{
				Owner.Get()->*Field = Next;
			}

			void Complete() override
			{
				if (Owner)
					(Owner.Get()->*Set)(Next);
			}
		};

		template<auto Field, auto Set>
		static std::unique_ptr<TPreparedPropertyWrite> Prepare(TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
		{
			return std::make_unique<TWrite<Field, Set>>(DescriptorReceiver<TWebBrowser>(C), std::get<bool>(V.front()));
		}

		template<auto Field>
		using TOption = std::remove_cvref_t<decltype(std::declval<TWebBrowserHost>().*Field)>;

		template<auto Field>
		struct TOptionWrite final : TPreparedPropertyWrite
		{
			TComponentRef<TWebBrowser> Owner;
			TOption<Field> Before, After;

			TOptionWrite(TWebBrowser& C, const TPropertyValue& V)
				: Owner(C)
				, Before(C.Host_.get()->*Field)
			{
				if constexpr (std::same_as<TOption<Field>, TBrowserEngine>)
					After = static_cast<TBrowserEngine>(std::get<std::int64_t>(V));
				else
					After = std::get<std::wstring>(V);
			}

			bool IsCurrent() const override
			{
				return Owner && Owner.Get()->Host_.get()->*Field == Before;
			}

			void Publish() noexcept override
			{
				std::swap(Owner.Get()->Host_.get()->*Field, After);
			}

			void Complete() override
			{
				if (Owner && Before != Owner.Get()->Host_.get()->*Field)
					Owner.Get()->Host_->Reopen(*Owner.Get());
			}
		};

		template<auto Field>
		static std::unique_ptr<TPreparedPropertyWrite> PrepareOption(
			TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
		{
			return std::make_unique<TOptionWrite<Field>>(DescriptorReceiver<TWebBrowser>(C), V.front());
		}

		void OpenIE(TWebBrowser& C)
		{
			auto Next = std::make_unique<TActiveXHost>();
			Next->Create(C, CLSID_WebBrowser);
			ComPtr<IWebBrowser2> Interface;
			OleCheck(Next->Object.As(&Interface), "Query IWebBrowser2");
			auto Events = Make<TBrowserSink>();
			Events->Owner = TComponentRef<TWebBrowser>(C);
			Next->Advise(DIID_DWebBrowserEvents2, Events.Get());
			OleCheck(Interface->put_Silent(C.Silent_ ? VARIANT_TRUE : VARIANT_FALSE), "Set browser Silent");
			OleCheck(Interface->put_Offline(C.Offline_ ? VARIANT_TRUE : VARIANT_FALSE), "Set browser Offline");
			Next->Activate(OLEIVERB_INPLACEACTIVATE);
			Host = std::move(Next);
			Browser = std::move(Interface);
			Sink = std::move(Events);
		}
	};
} // namespace Dcl::Detail

namespace Dcl
{
	using Detail::ComPtr;
	using Detail::OleCheck;

	void TWebBrowser::OpenHost()
	{
		Host_->Open(*this);
	}

	ComPtr<IWebBrowser2> TWebBrowser::Browser() const
	{
		GetContext().CheckThread();
		if (!Host_->Browser)
			throw std::logic_error("The browser needs a realized runtime window.");
		return Host_->Browser;
	}

	void TWebBrowser::Navigate(std::wstring_view URL)
	{
		GetContext().CheckThread();
		if (!HandleAllocated())
			Realize();
		if (Host_->Edge)
		{
			Host_->Edge->Navigate(URL);
			return;
		}
		const auto Control = Browser();
		std::unique_ptr<OLECHAR, decltype(&SysFreeString)> Text(SysAllocStringLen(URL.data(), static_cast<UINT>(URL.size())), SysFreeString);
		if (!Text)
			throw std::bad_alloc();
		OleCheck(Control->Navigate(Text.get(), nullptr, nullptr, nullptr, nullptr), "Navigate browser");
	}

	void TWebBrowser::NativeHandleCreated()
	{
		if (GetMode() == TCreationMode::Runtime)
			OpenHost();
	}

	TWebBrowser::TWebBrowser(TConstructionKey Key)
		: TCustomControl(Key)
		, Host_(std::make_unique<Detail::TWebBrowserHost>(*this))
		, BeforeNavigate2_(*this)
		, NavigateComplete2_(*this)
		, DocumentComplete_(*this)
		, TitleChange_(*this)
		, CommandStateChange_(*this)
		, NewWindow2_(*this)
		, StatusTextChange_(*this)
		, ProgressChange_(*this)
	{
		SetGeometry(TChildGeometry{ { 0, 0 }, 300, 150 });
	}

	TWebBrowser::~TWebBrowser() noexcept = default;

	bool TWebBrowser::GetCanGoBack() const
	{
		GetContext().CheckThread();
		return Host_->Edge ? Host_->Edge->CanGoBack() : Host_->Sink && Host_->Sink->CanGoBack;
	}

	bool TWebBrowser::GetCanGoForward() const
	{
		GetContext().CheckThread();
		return Host_->Edge ? Host_->Edge->CanGoForward() : Host_->Sink && Host_->Sink->CanGoForward;
	}

	TEvent<>& TWebBrowser::GetOnHistoryChanged()
	{
		return Host_->HistoryChanged;
	}

	void TWebBrowser::GoBack()
	{
		CheckMutable();
		if (Host_->Edge)
		{
			Detail::EdgeCheck(Host_->Edge->Require().GoBack(), "WebView2 GoBack");
			return;
		}
		OleCheck(Browser()->GoBack(), "Browser GoBack");
	}

	void TWebBrowser::GoForward()
	{
		CheckMutable();
		if (Host_->Edge)
		{
			Detail::EdgeCheck(Host_->Edge->Require().GoForward(), "WebView2 GoForward");
			return;
		}
		OleCheck(Browser()->GoForward(), "Browser GoForward");
	}

	void TWebBrowser::GoHome()
	{
		CheckMutable();
		if (Host_->Edge)
			throw std::logic_error("WebView2 has no home page.");
		OleCheck(Browser()->GoHome(), "Browser GoHome");
	}

	void TWebBrowser::Refresh()
	{
		CheckMutable();
		if (Host_->Edge)
		{
			Detail::EdgeCheck(Host_->Edge->Require().Reload(), "WebView2 Refresh");
			return;
		}
		OleCheck(Browser()->Refresh(), "Browser Refresh");
	}

	void TWebBrowser::Stop()
	{
		CheckMutable();
		if (Host_->Edge)
		{
			Detail::EdgeCheck(Host_->Edge->Require().Stop(), "WebView2 Stop");
			return;
		}
		OleCheck(Browser()->Stop(), "Browser Stop");
	}

	std::wstring TWebBrowser::GetLocationURL() const
	{
		GetContext().CheckThread();
		if (Host_->Edge)
			return Host_->Edge->Source();
		BSTR Raw = nullptr;
		OleCheck(Browser()->get_LocationURL(&Raw), "Browser LocationURL");
		std::unique_ptr<OLECHAR, decltype(&SysFreeString)> Value(Raw, SysFreeString);
		return Detail::BrowserString(Value.get());
	}

	std::wstring TWebBrowser::GetLocationName() const
	{
		GetContext().CheckThread();
		if (Host_->Edge)
			return Host_->Edge->Title();
		BSTR Raw = nullptr;
		OleCheck(Browser()->get_LocationName(&Raw), "Browser LocationName");
		std::unique_ptr<OLECHAR, decltype(&SysFreeString)> Value(Raw, SysFreeString);
		return Detail::BrowserString(Value.get());
	}

	bool TWebBrowser::GetBusy() const
	{
		GetContext().CheckThread();
		if (Host_->Edge)
			return Host_->Busy;
		VARIANT_BOOL Value{};
		OleCheck(Browser()->get_Busy(&Value), "Browser Busy");
		return Value != VARIANT_FALSE;
	}

	READYSTATE TWebBrowser::GetReadyState() const
	{
		GetContext().CheckThread();
		if (Host_->Edge)
			return Host_->Ready;
		READYSTATE Value{};
		OleCheck(Browser()->get_ReadyState(&Value), "Browser ReadyState");
		return Value;
	}

	ComPtr<IDispatch> TWebBrowser::GetDocument() const
	{
		GetContext().CheckThread();
		if (Host_->Edge)
			return {};
		ComPtr<IDispatch> Value{};
		OleCheck(Browser()->get_Document(&Value), "Browser Document");
		return Value;
	}

	bool TWebBrowser::GetSilent() const
	{
		GetContext().CheckThread();
		return Silent_;
	}

	void TWebBrowser::SetSilent(bool Value)
	{
		CheckMutable();
		if (Host_->Browser)
			OleCheck(Browser()->put_Silent(Value ? VARIANT_TRUE : VARIANT_FALSE), "Set browser Silent");
		if (Host_->Edge)
			Host_->Edge->SetScriptDialogs(!Value);
		Silent_ = Value;
	}

	bool TWebBrowser::GetOffline() const
	{
		GetContext().CheckThread();
		return !Host_->Edge && Offline_;
	}

	void TWebBrowser::SetOffline(bool Value)
	{
		CheckMutable();
		if (Host_->Browser)
			OleCheck(Browser()->put_Offline(Value ? VARIANT_TRUE : VARIANT_FALSE), "Set browser Offline");
		Offline_ = Value;
	}

	TEvent<TBrowserBeforeNavigate&>& TWebBrowser::GetOnBeforeNavigate2()
	{
		return BeforeNavigate2_;
	}

	TEvent<const TBrowserNavigation&>& TWebBrowser::GetOnNavigateComplete2()
	{
		return NavigateComplete2_;
	}

	TEvent<const TBrowserNavigation&>& TWebBrowser::GetOnDocumentComplete()
	{
		return DocumentComplete_;
	}

	TEvent<const std::wstring&>& TWebBrowser::GetOnTitleChange()
	{
		return TitleChange_;
	}

	TEvent<long, bool>& TWebBrowser::GetOnCommandStateChange()
	{
		return CommandStateChange_;
	}

	TEvent<TBrowserNewWindow&>& TWebBrowser::GetOnNewWindow2()
	{
		return NewWindow2_;
	}

	TEvent<const std::wstring&>& TWebBrowser::GetOnStatusTextChange()
	{
		return StatusTextChange_;
	}

	TEvent<long, long>& TWebBrowser::GetOnProgressChange()
	{
		return ProgressChange_;
	}

	void TWebBrowser::ReleaseInteraction()
	{
		Host_->Close();
		TCustomControl::ReleaseInteraction();
	}

	bool TWebBrowser::NativeMessage(UINT M, WPARAM, LPARAM, LRESULT&)
	{
		if (Host_->Host && M == WM_SIZE)
			Host_->Host->Resize();
		if (Host_->Edge && M == WM_SIZE)
			Host_->Edge->Resize();
		if (Host_->Host && M == WM_SETFOCUS)
			Host_->Host->Activate(OLEIVERB_UIACTIVATE);
		if (Host_->Edge && M == WM_SETFOCUS)
			Host_->Edge->Focus();
		return false;
	}

	void TWebBrowser::PresentationChanged(const TPresentationChange& Change)
	{
		TCustomControl::PresentationChanged(Change);
		constexpr auto Scheme = TPresentationChangeFlags::Theme | TPresentationChangeFlags::Colors;
		if (Host_->Edge && (Change.Flags & Scheme) != TPresentationChangeFlags::None)
			Host_->Edge->ApplyColorScheme();
	}

	void TWebBrowser::Paint(HDC Dc, const RECT&)
	{
		if (GetMode() == TCreationMode::Runtime)
			return;
		RECT R{};
		GetClientRect(GetHandle(), &R);
		FrameRect(Dc, &R, ::Dcl::SystemColorBrush(COLOR_3DSHADOW));
		DrawTextW(Dc, L"Web Browser", -1, &R, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
	}

	TBrowserEngine TWebBrowser::GetSelectedEngine() const
	{
		GetContext().CheckThread();
		return Host_->Engine;
	}

	void TWebBrowser::SetSelectedEngine(TBrowserEngine Value)
	{
		CheckMutable();
		if (Value < TBrowserEngine::IEOnly || Value > TBrowserEngine::EdgeOnly)
			throw std::out_of_range("Invalid browser engine.");
		if (Host_->Engine == Value)
			return;
		Host_->Engine = Value;
		Host_->Reopen(*this);
	}

	std::wstring TWebBrowser::GetEdgeUserDataFolder() const
	{
		GetContext().CheckThread();
		return Host_->UserDataFolder;
	}

	void TWebBrowser::SetEdgeUserDataFolder(std::wstring_view Value)
	{
		CheckMutable();
		if (Host_->UserDataFolder == Value)
			return;
		Host_->UserDataFolder = Value;
		Host_->Reopen(*this);
	}

	std::wstring TWebBrowser::GetEdgeBrowserExecutableFolder() const
	{
		GetContext().CheckThread();
		return Host_->BrowserExecutableFolder;
	}

	void TWebBrowser::SetEdgeBrowserExecutableFolder(std::wstring_view Value)
	{
		CheckMutable();
		if (Host_->BrowserExecutableFolder == Value)
			return;
		Host_->BrowserExecutableFolder = Value;
		Host_->Reopen(*this);
	}

	TEvent<HRESULT>& TWebBrowser::GetOnCreateWebViewCompleted()
	{
		return Host_->Created;
	}

	const TClassIdentity& TWebBrowser::StaticIdentity()
	{
		static const TClassIdentity Id("TWebBrowser", &TCustomControl::StaticIdentity(),
			[]
			{
				auto Traits = TCustomControl::StaticIdentity().GetTraits();
				Traits.Construction = Dcl::TClassConstruction::Concrete;
				Traits.Visual = { true, false, false, false, false };
				Traits.Layout = { 63, true, true, true, false };
				Traits.TabStop = true;
				Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 300, 150 };
				return Traits;
			}());
		return Id;
	}

	const TClassIdentity& TWebBrowser::GetClassIdentity() const
	{
		return StaticIdentity();
	}

	const TClassDescriptor& TWebBrowser::StaticClass()
	{
		static const TClassDescriptor Type = []
		{
			using C = TWebBrowser;
			const auto& Layout = GetCustomControlLayoutMetadata();
			auto Props = Layout.Properties;
			auto Defaults = Layout.Defaults;
			Defaults.emplace_back("TabStop", true);
			using Host = Detail::TWebBrowserHost;
			const std::array<TPropertyChoice, 3> Engines{ { { 0LL, L"IEOnly", L"IE only" }, { 1LL, L"EdgeIfAvailable", L"Edge if available" },
				{ 2LL, L"EdgeOnly", L"Edge only" } } };
			Props.emplace_back(
				"SelectedEngine", TValueKind::Integer,
				[](const TComponent& O) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<C>(O).GetSelectedEngine());
				},
				[](TComponent& O, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<C>(O).SetSelectedEngine(static_cast<TBrowserEngine>(std::get<std::int64_t>(V)));
				},
				nullptr, TPropertyRole::PersistentValue,
				[](const TPropertyValue& V)
				{
					const auto N = std::get<std::int64_t>(V);
					if (N < 0 || N > 2)
						throw std::out_of_range("Invalid browser engine.");
				},
				nullptr,
				[](TComponent& O)
				{
					(void)Detail::DescriptorReceiver<C>(O);
				},
				L"Browser engine", Engines, TReferenceLoadPhase::References, nullptr, Host::PrepareOption<&Host::Engine>);
			Defaults.emplace_back("SelectedEngine", 0LL);
			Props.push_back(MakeProperty<C, std::wstring, &C::GetEdgeUserDataFolder, &C::SetEdgeUserDataFolder>("EdgeUserDataFolder", nullptr,
				TPropertyRole::PersistentValue, nullptr, L"WebView2 profile folder", {}, Host::PrepareOption<&Host::UserDataFolder>)
					.WithCategory(TPropertyCategory::Behavior));
			Defaults.emplace_back("EdgeUserDataFolder", std::wstring{});
			Props.push_back(MakeProperty<C, std::wstring, &C::GetEdgeBrowserExecutableFolder, &C::SetEdgeBrowserExecutableFolder>(
				"EdgeBrowserExecutableFolder", nullptr, TPropertyRole::PersistentValue, nullptr, L"Fixed WebView2 Runtime folder", {},
				Host::PrepareOption<&Host::BrowserExecutableFolder>)
					.WithCategory(TPropertyCategory::Behavior));
			Defaults.emplace_back("EdgeBrowserExecutableFolder", std::wstring{});
			Props.push_back(MakeProperty<C, bool, &C::GetSilent, &C::SetSilent>("Silent", nullptr, TPropertyRole::PersistentValue, nullptr,
				L"Suppress browser dialogs.", {}, Detail::TWebBrowserHost::Prepare<&C::Silent_, &C::SetSilent>)
					.WithCategory(TPropertyCategory::Behavior));
			Defaults.emplace_back("Silent", false);
			Props.push_back(MakeProperty<C, bool,
				+[](const C& Control)
				{
					return Control.Offline_;
				},
				&C::SetOffline>("Offline", nullptr, TPropertyRole::PersistentValue, nullptr, L"Use the browser in offline mode.", {},
				Detail::TWebBrowserHost::Prepare<&C::Offline_, &C::SetOffline>)
					.WithCategory(TPropertyCategory::Behavior));
			Defaults.emplace_back("Offline", false);
			Defaults.emplace_back("Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 300, 150 } });
			return TClassDescriptor(StaticIdentity(), &TCustomControl::StaticClass(), std::move(Props),
				{ MakeEvent<C, &C::GetOnHistoryChanged>("OnHistoryChanged", L"The browser reported a history change.")
						.WithCategory(TPropertyCategory::Behavior),
					MakeEvent<C, &C::GetOnCreateWebViewCompleted>(
						"OnCreateWebViewCompleted", L"The selected WebView2 engine finished initialization.")
						.WithCategory(TPropertyCategory::Behavior),
					MakeEvent<C, &C::GetOnBeforeNavigate2>("OnBeforeNavigate2", L"Inspect a navigation request or cancel it before it begins.")
						.WithCategory(TPropertyCategory::Behavior),
					MakeEvent<C, &C::GetOnNavigateComplete2>("OnNavigateComplete2", L"The browser selected a new location.")
						.WithCategory(TPropertyCategory::Behavior),
					MakeEvent<C, &C::GetOnDocumentComplete>("OnDocumentComplete", L"The document finished loading in the source browser or frame.")
						.WithCategory(TPropertyCategory::Behavior),
					MakeEvent<C, &C::GetOnTitleChange>("OnTitleChange", L"The document title changed.").WithCategory(TPropertyCategory::Behavior),
					MakeEvent<C, &C::GetOnCommandStateChange>("OnCommandStateChange", L"The availability of a browser command changed.")
						.WithCategory(TPropertyCategory::Behavior),
					MakeEvent<C, &C::GetOnNewWindow2>("OnNewWindow2", L"Supply a browser for the new window or cancel the request.")
						.WithCategory(TPropertyCategory::Behavior),
					MakeEvent<C, &C::GetOnStatusTextChange>("OnStatusTextChange", L"The browser status text changed.")
						.WithCategory(TPropertyCategory::Behavior),
					MakeEvent<C, &C::GetOnProgressChange>("OnProgressChange", L"The browser reported download progress and its maximum.")
						.WithCategory(TPropertyCategory::Behavior) },
				TClassConstruction::Concrete, std::move(Defaults), {}, TVisualCapabilities{ true, false, false }, nullptr, nullptr, nullptr,
				std::array<std::string_view, 1>{ "Caption" }, Layout.Capabilities);
		}();
		return Type;
	}
} // namespace Dcl
