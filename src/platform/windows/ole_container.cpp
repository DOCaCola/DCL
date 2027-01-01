#include "cold_code.hpp"
#include <dcl/compiled_form_values.hpp>
#include "color_mode.hpp"
#include "clipboard.hpp"
#include "inplace_site.hpp"
#include "system_library.hpp"
#include <dcl/windows_menus.hpp>
#include "callback_failure.hpp"
#include <ole2.h>
#include <oledlg.h>
#include <wincrypt.h>
#include <wrl.h>
#include <algorithm>
#include <array>
#include <system_error>

namespace Dcl
{
	namespace Detail
	{
		void TOleFrame::ReleaseMenu()
		{
			ComPtr<TOleFrame> Frame = this;
			if (!Frame->Shared || Frame->Restoring || Frame->Invalidating)
				return;
			Frame->Invalidating = true;

			struct TExit
			{
				bool& Flag;

				~TExit()
				{
					Flag = false;
				}
			} Exit{ Frame->Invalidating };

			const auto PriorMenu = Frame->Shared;
			if (Frame->Installed)
			{
				auto Object = Frame->InPlaceObject;
				OleCheck(Object->UIDeactivate(), "Deactivate merged OLE menu");
				if (PriorMenu != Frame->Shared)
					return;
				Frame->Restore();
			}
			Frame->RemoveContainerItems();
		}

		bool TOleFrame::UsesMenu(HWND W, HMENU Source) const
		{
			return Installed && SourceMenu == Source && GetMenu(W) == Shared;
		}

		void TOleFrame::UpdateMenuItem(HMENU Source, UINT Position, const MENUITEMINFOW& Value)
		{
			auto* Frame = this;
			if (SourceMenu != Source)
				return;
			// The server inserts its groups between the copied container headings.
			std::size_t Heading = 0;
			const int Count = GetMenuItemCount(Frame->Shared);
			for (int I = 0; I < Count; ++I)
			{
				MENUITEMINFOW Info{ sizeof(Info) };
				Info.fMask = MIIM_DATA;
				if (!GetMenuItemInfoW(Frame->Shared, I, TRUE, &Info))
					throw std::system_error(GetLastError(), std::system_category(), "Read merged OLE heading");
				if (Info.dwItemData != reinterpret_cast<ULONG_PTR>(Frame))
					continue;
				if (Frame->SourceSlots.at(Heading++) != Position)
					continue;
				if (!SetMenuItemInfoW(Frame->Shared, I, TRUE, &Value))
					throw std::system_error(GetLastError(), std::system_category(), "Update merged OLE heading");
				return;
			}
		}

		void TOleFrame::AdjustClient(RECT& R) const
		{
			if (ControlWindow)
				return;
			R.left += Border.left;
			R.top += Border.top;
			R.right -= Border.right;
			R.bottom -= Border.bottom;
		}

		bool TOleFrame::TranslateKey(MSG& M)
		{
			auto Object = Active;
			return Object && Object->TranslateAccelerator(&M) == S_OK;
		}

		void TOleFrame::Resized()
		{
			if (!Active)
				return;
			ComPtr<TOleFrame> Frame = this;
			auto Object = Active;
			RECT R{};
			if (SUCCEEDED(Frame->GetBorder(&R)))
				Object->ResizeBorder(&R, Frame.Get(), TRUE);
		}

		struct TOleSite final : TInPlaceSite<TOleContainer>
		{
			IOleObject* Object() const override;

			bool OwnsFormFrame() const override
			{
				return true;
			}

			RECT Bounds() const override
			{
				return Owner->ObjectRect();
			}

			HRESULT STDMETHODCALLTYPE SaveObject() override;

			HRESULT STDMETHODCALLTYPE CanInPlaceActivate() override
			{
				return Owner && Owner->InPlace_ && !Owner->Iconic_ ? TInPlaceSite::CanInPlaceActivate() : S_FALSE;
			}

			void ActivationChanged(bool Active) override
			{
				(Active ? Owner->Activate_ : Owner->Deactivate_).Invoke();
			}

			void ObjectMoved(const RECT& Bounds) override
			{
				Owner->Move_.Invoke(TOleObjectMove{ Bounds });
			}
		};

		constexpr DWORD StorageMode = STGM_READWRITE | STGM_SHARE_EXCLUSIVE;

		struct TOlePicture
		{
			STGMEDIUM Medium{ TYMED_MFPICT };

			~TOlePicture()
			{
				if (Medium.hMetaFilePict || Medium.pUnkForRelease)
					ReleaseStgMedium(&Medium);
			}
		};

		struct TOleContent
		{
			ComPtr<ILockBytes> Bytes;
			ComPtr<IStorage> Storage;
			ComPtr<IOleObject> Object;
			ComPtr<TOleSite> Site = Make<TOleSite>();
			DWORD Connection{};
			std::wstring Link, Encoded;
			bool NeedsSave = true;

			TOleContent()
			{
				OleCheck(CreateILockBytesOnHGlobal(nullptr, TRUE, &Bytes), "Create object storage memory");
			}

			void CreateStorage()
			{
				OleCheck(StgCreateDocfileOnILockBytes(Bytes.Get(), StorageMode | STGM_CREATE, 0, &Storage), "Create object storage");
			}

			void ReadLink()
			{
				ComPtr<IOleLink> Source;
				if (FAILED(Object.As(&Source)))
					return;
				// Only file monikers can be recreated from LinkPath. Other links retain the complete storage.
				ComPtr<IMoniker> Moniker;
				DWORD Kind{};
				if (Source->GetSourceMoniker(&Moniker) != S_OK || Moniker->IsSystemMoniker(&Kind) != S_OK || Kind != MKSYS_FILEMONIKER)
					return;
				LPOLESTR SourceName{};
				OleCheck(Source->GetSourceDisplayName(&SourceName), "Read linked object path");
				std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> LinkName(SourceName, CoTaskMemFree);
				Link = LinkName.get();
			}

			void Attach(TOleContainer& C)
			{
				OleCheck(Object->SetClientSite(Site.Get()), "Assign OLE client site");
				OleCheck(OleSetContainedObject(Object.Get(), TRUE), "Set contained object");
				const auto Result = Object->Advise(Site.Get(), &Connection);
				if (Result != OLE_E_ADVISENOTSUPPORTED && Result != E_NOTIMPL)
					OleCheck(Result, "Advise object");
				ComPtr<IViewObject> View;
				if (SUCCEEDED(Object.As(&View)))
					View->SetAdvise(C.GetIconic() ? DVASPECT_ICON : DVASPECT_CONTENT, 0, Site.Get());
				Site->Owner = &C;
			}

			void SetAspect(bool Iconic, HGLOBAL ChosenIcon = nullptr)
			{
				if (Iconic)
				{
					ComPtr<IDataObject> Data;
					FORMATETC Format{ CF_METAFILEPICT, nullptr, DVASPECT_ICON, -1, TYMED_MFPICT };
					if (ChosenIcon || FAILED(Object.As(&Data)) || Data->QueryGetData(&Format) != S_OK)
					{
						ComPtr<IOleCache> Cache;
						OleCheck(Object.As(&Cache), "Query OLE icon cache");
						TOlePicture Default;
						if (!ChosenIcon)
						{
							CLSID Class{};
							OleCheck(Object->GetUserClassID(&Class), "Get OLE icon class");
							Default.Medium.hMetaFilePict = OleGetIconOfClass(Class, nullptr, TRUE);
							if (!Default.Medium.hMetaFilePict)
								throw std::runtime_error("OLE class icon is unavailable.");
							ChosenIcon = Default.Medium.hMetaFilePict;
						}
						DWORD Cookie{};
						OleCheck(Cache->Cache(&Format, ADVF_NODATA, &Cookie), "Cache OLE icon");
						STGMEDIUM Medium{ TYMED_MFPICT };
						Medium.hMetaFilePict = ChosenIcon;
						OleCheck(Cache->SetData(&Format, &Medium, FALSE), "Set OLE icon");
						NeedsSave = true;
					}
				}
				ComPtr<IViewObject> View;
				if (SUCCEEDED(Object.As(&View)))
					View->SetAdvise(Iconic ? DVASPECT_ICON : DVASPECT_CONTENT, 0, Site.Get());
			}

			void Save()
			{
				ComPtr<IPersistStorage> Persist;
				OleCheck(Object.As(&Persist), "Query persistent storage");
				if (!NeedsSave && !Site->StorageDirty && Persist->IsDirty() == S_FALSE)
					return;
				OleCheck(OleSave(Persist.Get(), Storage.Get(), TRUE), "Save OLE object");
				OleCheck(Persist->SaveCompleted(nullptr), "Complete OLE save");
				Encoded.clear();
				NeedsSave = false;
				Site->StorageDirty = false;
			}

			~TOleContent()
			{
				Site->Owner = nullptr;
				if (Object)
				{
					ComPtr<IViewObject> View;
					if (SUCCEEDED(Object.As(&View)))
						View->SetAdvise(DVASPECT_CONTENT, 0, nullptr);
					if (Connection)
						Object->Unadvise(Connection);
					Object->Close(OLECLOSE_NOSAVE);
					Object->SetClientSite(nullptr);
				}
				Site->Frame->Detach();
			}
		};

		HRESULT TOleSite::SaveObject()
		{
			return OleCallback(
				[&]
				{
					if (!Owner)
						return OLE_E_NOTRUNNING;
					Owner->Content_->Save();
					return S_OK;
				});
		}

		IOleObject* TOleSite::Object() const
		{
			return Owner->Content_->Object.Get();
		}

		struct TOleStorageCodec
		{
			TSystemLibrary Library{ L"crypt32.dll" };
			decltype(&::CryptBinaryToStringW) Encode = Library.Get<decltype(Encode)>("CryptBinaryToStringW");
			decltype(&::CryptStringToBinaryW) Decode = Library.Get<decltype(Decode)>("CryptStringToBinaryW");
		};

		inline const TOleStorageCodec& OleStorageCodec()
		{
			static const TOleStorageCodec Api;
			return Api;
		}

		static std::wstring Encode(std::span<const BYTE> Bytes)
		{
			DWORD Count = 0;
			const auto Size = static_cast<DWORD>(Bytes.size());
			constexpr DWORD Flags = CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF;
			if (!Detail::OleStorageCodec().Encode(Bytes.data(), Size, Flags, nullptr, &Count))
				throw std::system_error(GetLastError(), std::system_category(), "Encode OLE storage");
			std::wstring Value(Count, L'\0');
			if (!Detail::OleStorageCodec().Encode(Bytes.data(), Size, Flags, Value.data(), &Count))
				throw std::system_error(GetLastError(), std::system_category(), "Encode OLE storage");
			Value.resize(Count);
			return Value;
		}

		static std::unique_ptr<TOleContent> FromData(TOleContainer& C, std::wstring_view Value)
		{
			auto Next = std::make_unique<TOleContent>();
			DWORD Size = 0;
			if (Value.size() > MAXDWORD ||
				!Detail::OleStorageCodec().Decode(
					Value.data(), static_cast<DWORD>(Value.size()), CRYPT_STRING_BASE64, nullptr, &Size, nullptr, nullptr))
				throw std::invalid_argument("Invalid OLE storage Base64.");
			std::vector<BYTE> Data(Size);
			if (!Detail::OleStorageCodec().Decode(
					Value.data(), static_cast<DWORD>(Value.size()), CRYPT_STRING_BASE64, Data.data(), &Size, nullptr, nullptr) ||
				Encode(Data) != Value)
				throw std::invalid_argument("Invalid OLE storage Base64.");
			ULONG Written = 0;
			OleCheck(Next->Bytes->WriteAt({}, Data.data(), Size, &Written), "Restore OLE storage bytes");
			if (Written != Size)
				throw std::runtime_error("Incomplete OLE storage write.");
			OleCheck(StgOpenStorageOnILockBytes(Next->Bytes.Get(), nullptr, StorageMode, nullptr, 0, &Next->Storage), "Open embedded OLE storage");
			OleCheck(OleLoad(Next->Storage.Get(), IID_IOleObject, Next->Site.Get(), reinterpret_cast<void**>(Next->Object.GetAddressOf())),
				"Load embedded OLE object");
			Next->Attach(C);
			Next->Encoded = Value;
			Next->NeedsSave = false;
			return Next;
		}
	} // namespace Detail

	using Detail::ComPtr;
	using Detail::OleCheck;
	using Detail::TOleContent;

	TOleContainer::TOleContainer(TConstructionKey Key)
		: TCustomControl(Key)
		, Activate_(*this)
		, Deactivate_(*this)
		, Move_(*this)
	{
		SetGeometry(TChildGeometry{ { 0, 0 }, 121, 121 });
	}

	TOleContainer::~TOleContainer() noexcept = default;

	void TOleContainer::Replace(std::unique_ptr<TOleContent> Next)
	{
		Replace(std::move(Next), Iconic_, nullptr);
	}

	void TOleContainer::Replace(std::unique_ptr<TOleContent> Next, bool AsIcon, HGLOBAL Picture)
	{
		if (Next && (AsIcon || Iconic_))
			Next->SetAspect(AsIcon, Picture);
		Iconic_ = AsIcon;
		Content_ = std::move(Next);
		RefreshExtent();
		Invalidate();
	}

	void TOleContainer::CreateObject(REFCLSID Class)
	{
		CheckMutable();
		auto Next = std::make_unique<TOleContent>();
		Next->CreateStorage();
		OleCheck(OleCreate(Class, IID_IOleObject, OLERENDER_DRAW, nullptr, Next->Site.Get(), Next->Storage.Get(),
					 reinterpret_cast<void**>(Next->Object.GetAddressOf())),
			"Create OLE object");
		Next->Attach(*this);
		Next->Site->Changed = true;
		Replace(std::move(Next));
	}

	void TOleContainer::CreateObject(std::wstring_view Name)
	{
		CLSID Class{};
		const std::wstring Text(Name);
		if (Text.starts_with(L"{"))
			OleCheck(CLSIDFromString(Text.c_str(), &Class), "Parse OLE class ID");
		else
			OleCheck(CLSIDFromProgID(Text.c_str(), &Class), "Resolve OLE program ID");
		CreateObject(Class);
	}

	static std::unique_ptr<TOleContent> FileObject(TOleContainer& C, const std::filesystem::path& Path, bool Link)
	{
		auto Next = std::make_unique<TOleContent>();
		Next->CreateStorage();
		auto** Out = reinterpret_cast<void**>(Next->Object.GetAddressOf());
		if (Link)
		{
			OleCheck(OleCreateLinkToFile(Path.c_str(), IID_IOleObject, OLERENDER_DRAW, nullptr, Next->Site.Get(), Next->Storage.Get(), Out),
				"Create linked OLE object");
			Next->Link = Path.native();
		}
		else
			OleCheck(OleCreateFromFile(CLSID_NULL, Path.c_str(), IID_IOleObject, OLERENDER_DRAW, nullptr, Next->Site.Get(), Next->Storage.Get(), Out),
				"Embed file as OLE object");
		Next->Attach(C);
		return Next;
	}

	void TOleContainer::CreateLinkToFile(const std::filesystem::path& Path)
	{
		CheckMutable();
		auto Next = FileObject(*this, Path, true);
		Next->Site->Changed = true;
		Replace(std::move(Next));
	}

	void TOleContainer::CreateObjectFromFile(const std::filesystem::path& Path)
	{
		CheckMutable();
		auto Next = FileObject(*this, Path, false);
		Next->Site->Changed = true;
		Replace(std::move(Next));
	}

	static const Detail::TSystemLibrary& OleDialogs()
	{
		static const Detail::TSystemLibrary Library{ L"oledlg.dll" };
		return Library;
	}

	bool TOleContainer::InsertObjectDialog(HWND Owner)
	{
		CheckMutable();
		std::array<wchar_t, MAX_PATH> File{};
		OLEUIINSERTOBJECTW Dialog{};
		Dialog.cbStruct = sizeof(Dialog);
		Dialog.dwFlags = IOF_SELECTCREATENEW;
		Dialog.hWndOwner = Owner ? Owner : GetAncestor(GetHandle(), GA_ROOT);
		Dialog.lpszFile = File.data();
		Dialog.cchFile = static_cast<UINT>(File.size());
		static const auto Insert = OleDialogs().Get<decltype(&::OleUIInsertObjectW)>("OleUIInsertObjectW");
		const auto Result = Insert(&Dialog);
		Detail::TOlePicture Picture;
		Picture.Medium.hMetaFilePict = Dialog.hMetaPict;
		if (Result == OLEUI_CANCEL)
			return false;
		if (Result != OLEUI_OK)
			throw std::system_error(Result, std::system_category(), "Insert Object dialog");
		if (Dialog.dwFlags & IOF_SELECTCREATENEW)
			CreateObject(Dialog.clsid);
		else if (Dialog.dwFlags & IOF_CHECKLINK)
			CreateLinkToFile(File.data());
		else
			CreateObjectFromFile(File.data());
		const bool AsIcon = (Dialog.dwFlags & IOF_CHECKDISPLAYASICON) != 0;
		Content_->SetAspect(AsIcon, Picture.Medium.hMetaFilePict);
		Iconic_ = AsIcon;
		RefreshExtent();
		Invalidate();
		return true;
	}

	void TOleContainer::DoVerb(LONG Verb)
	{
		CheckMutable();
		if (!Content_ || !GetHandle() || GetMode() != TCreationMode::Runtime)
			throw std::logic_error("An OLE verb requires a hosted runtime object.");
		const RECT R = ObjectRect();
		auto Object = Content_->Object;
		auto Site = Content_->Site;
		OleCheck(Object->DoVerb(Verb, nullptr, Site.Get(), 0, GetHandle(), &R), "Run OLE verb");
	}

	std::vector<TOleVerb> TOleContainer::GetVerbs() const
	{
		GetContext().CheckThread();
		std::vector<TOleVerb> Values;
		if (!Content_)
			return Values;
		ComPtr<IEnumOLEVERB> Enum;
		const auto Result = Content_->Object->EnumVerbs(&Enum);
		if (Result == OLEOBJ_E_NOVERBS)
			return Values;
		OleCheck(Result, "Enumerate OLE verbs");
		OLEVERB Verb{};
		HRESULT Read;
		while ((Read = Enum->Next(1, &Verb, nullptr)) == S_OK)
		{
			std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> VerbName(Verb.lpszVerbName, CoTaskMemFree);
			Values.push_back({ Verb.lVerb, VerbName ? VerbName.get() : L"", Verb.fuFlags, Verb.grfAttribs });
		}
		OleCheck(Read, "Read OLE verb");
		return Values;
	}

	void TOleContainer::Close()
	{
		CheckMutable();
		if (Content_)
			OleCheck(Content_->Object->Close(OLECLOSE_SAVEIFDIRTY), "Close OLE object");
	}

	void TOleContainer::DestroyObject()
	{
		CheckMutable();
		Replace({});
	}

	void TOleContainer::CopyToClipboard() const
	{
		GetContext().CheckThread();
		if (!Content_)
			throw std::logic_error("OLE container is empty.");
		ComPtr<IDataObject> Data;
		const auto Result = Content_->Object->GetClipboardData(0, &Data);
		if (Result == E_NOTIMPL || Result == OLE_E_NOTRUNNING)
			OleCheck(Content_->Object.As(&Data), "Query clipboard data");
		else
			OleCheck(Result, "Get OLE clipboard data");
		OleCheck(OleSetClipboard(Data.Get()), "Copy OLE object");
		OleCheck(OleFlushClipboard(), "Flush OLE clipboard");
	}

	namespace Detail
	{
		static CLIPFORMAT OleFormat(const wchar_t* Name)
		{
			const auto Value = RegisterClipboardFormatW(Name);
			if (!Value)
				throw std::system_error(GetLastError(), std::system_category(), "Register OLE format");
			return static_cast<CLIPFORMAT>(Value);
		}

		struct TOlePaste
		{
			ComPtr<IDataObject> Data;
			bool Link = false;

			bool ReadClipboard()
			{
				if (ClipboardOleData(&Data) != S_OK)
					return false;
				if (OleQueryCreateFromData(Data.Get()) == S_OK)
					return true;
				Link = OleQueryLinkFromData(Data.Get()) == S_OK;
				return Link;
			}

			bool ReadIcon(TOlePicture& Picture) const
			{
				FORMATETC Format{ OleFormat(L"Object Descriptor"), nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
				STGMEDIUM Medium{};
				if (Data->GetData(&Format, &Medium) != S_OK)
					return false;
				bool AsIcon = false;
				if (Medium.tymed == TYMED_HGLOBAL && GlobalSize(Medium.hGlobal) >= sizeof(OBJECTDESCRIPTOR))
				{
					if (const auto* Descriptor = static_cast<const OBJECTDESCRIPTOR*>(GlobalLock(Medium.hGlobal)))
					{
						AsIcon = Descriptor->dwDrawAspect == DVASPECT_ICON;
						GlobalUnlock(Medium.hGlobal);
					}
				}
				ReleaseStgMedium(&Medium);
				if (AsIcon)
				{
					Format = { CF_METAFILEPICT, nullptr, DVASPECT_ICON, -1, TYMED_MFPICT };
					STGMEDIUM Icon{};
					if (Data->GetData(&Format, &Icon) == S_OK)
					{
						if (Icon.tymed == TYMED_MFPICT)
							Picture.Medium = Icon;
						else
							ReleaseStgMedium(&Icon);
					}
				}
				return AsIcon;
			}

			std::unique_ptr<TOleContent> Create(TOleContainer& C) const
			{
				auto Next = std::make_unique<TOleContent>();
				Next->CreateStorage();
				auto** Out = reinterpret_cast<void**>(Next->Object.GetAddressOf());
				if (Link)
					OleCheck(OleCreateLinkFromData(Data.Get(), IID_IOleObject, OLERENDER_DRAW, nullptr, Next->Site.Get(), Next->Storage.Get(), Out),
						"Paste OLE link");
				else
					OleCheck(OleCreateFromData(Data.Get(), IID_IOleObject, OLERENDER_DRAW, nullptr, Next->Site.Get(), Next->Storage.Get(), Out),
						"Paste OLE object");
				Next->ReadLink();
				Next->Attach(C);
				Next->Site->Changed = true;
				return Next;
			}
		};
	} // namespace Detail

	bool TOleContainer::GetCanPaste() const
	{
		TDispatchScope Scope(GetContext());
		return Detail::TOlePaste{}.ReadClipboard();
	}

	bool TOleContainer::Paste()
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		Detail::TOlePaste Transfer;
		if (!Transfer.ReadClipboard())
			return false;
		Detail::TOlePicture Picture;
		const bool AsIcon = Transfer.ReadIcon(Picture);
		Replace(Transfer.Create(*this), AsIcon, Picture.Medium.hMetaFilePict);
		return true;
	}

	bool TOleContainer::PasteSpecialDialog(HWND Owner)
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		if (!Detail::TOlePaste{}.ReadClipboard())
			return false;
		const auto Embedded = Detail::OleFormat(L"Embedded Object");
		const auto Link = Detail::OleFormat(L"Link Source");
		UINT LinkType = Link;
		OLEUIPASTEENTRYW Entries[]{ { { Embedded, nullptr, DVASPECT_CONTENT, -1, TYMED_ISTORAGE }, L"%s", L"%s",
										OLEUIPASTE_PASTE | OLEUIPASTE_ENABLEICON },
			{ { Link, nullptr, DVASPECT_CONTENT, -1, TYMED_ISTREAM }, L"%s", L"%s", OLEUIPASTE_LINKTYPE1 | OLEUIPASTE_ENABLEICON } };
		OLEUIPASTESPECIALW Dialog{};
		Dialog.cbStruct = sizeof(Dialog);
		Dialog.hWndOwner = Owner ? Owner : GetAncestor(GetHandle(), GA_ROOT);
		Dialog.arrPasteEntries = Entries;
		Dialog.cPasteEntries = static_cast<int>(std::size(Entries));
		Dialog.arrLinkTypes = &LinkType;
		Dialog.cLinkTypes = 1;
		static const auto Show = OleDialogs().Get<decltype(&::OleUIPasteSpecialW)>("OleUIPasteSpecialW");
		const auto Result = Show(&Dialog);
		Detail::TOlePicture Picture;
		Picture.Medium.hMetaFilePict = Dialog.hMetaPict;
		if (Result == OLEUI_CANCEL || Result == OLEUI_PSERR_CLIPBOARDCHANGED)
			return false;
		if (Result != OLEUI_OK)
			throw std::system_error(Result, std::system_category(), "Paste Special dialog");
		Detail::TOlePaste Transfer;
		Transfer.Data.Attach(Dialog.lpSrcDataObj);
		Transfer.Link = Dialog.fLink != FALSE;
		Replace(Transfer.Create(*this), (Dialog.dwFlags & PSF_CHECKDISPLAYASICON) != 0, Picture.Medium.hMetaFilePict);
		return true;
	}

	void TOleContainer::SaveToFile(const std::filesystem::path& Path) const
	{
		GetContext().CheckThread();
		if (!Content_)
			throw std::logic_error("OLE container is empty.");
		Content_->Save();
		ComPtr<IStorage> Target;
		OleCheck(StgCreateDocfile(Path.c_str(), Detail::StorageMode | STGM_CREATE, 0, &Target), "Create OLE file");
		OleCheck(Content_->Storage->CopyTo(0, nullptr, nullptr, Target.Get()), "Copy compound storage");
		OleCheck(Target->Commit(STGC_DEFAULT), "Commit OLE file");
	}

	void TOleContainer::LoadFromFile(const std::filesystem::path& Path)
	{
		CheckMutable();
		auto Next = std::make_unique<TOleContent>();
		Next->CreateStorage();
		ComPtr<IStorage> Source;
		OleCheck(StgOpenStorage(Path.c_str(), nullptr, STGM_READ | STGM_SHARE_DENY_WRITE, nullptr, 0, &Source), "Open OLE file");
		OleCheck(Source->CopyTo(0, nullptr, nullptr, Next->Storage.Get()), "Read compound storage");
		OleCheck(
			OleLoad(Next->Storage.Get(), IID_IOleObject, Next->Site.Get(), reinterpret_cast<void**>(Next->Object.GetAddressOf())), "Load OLE object");
		Next->ReadLink();
		Next->Attach(*this);
		Replace(std::move(Next));
	}

	TOleState TOleContainer::GetState() const
	{
		GetContext().CheckThread();
		if (!Content_)
			return TOleState::Empty;
		const auto ActivationState = Content_->Site->State;
		if (ActivationState <= TOleState::Running)
			return OleIsRunning(Content_->Object.Get()) ? TOleState::Running : TOleState::Loaded;
		return ActivationState;
	}

	bool TOleContainer::GetModified() const
	{
		GetContext().CheckThread();
		return Content_ && Content_->Site->Changed;
	}

	void TOleContainer::SetModified(bool Value)
	{
		CheckMutable();
		if (Content_)
			Content_->Site->Changed = Value;
	}

	TOleAutoActivate TOleContainer::GetAutoActivate() const
	{
		GetContext().CheckThread();
		return Activation_;
	}

	void TOleContainer::SetAutoActivate(TOleAutoActivate V)
	{
		CheckMutable();
		if (V < TOleAutoActivate::Manual || V > TOleAutoActivate::DoubleClick)
			throw std::invalid_argument("Invalid OLE activation mode.");
		Activation_ = V;
	}

	bool TOleContainer::GetAllowInPlace() const
	{
		GetContext().CheckThread();
		return InPlace_;
	}

	void TOleContainer::SetAllowInPlace(bool V)
	{
		CheckMutable();
		if (!V && GetState() >= TOleState::InPlaceActive)
			Close();
		InPlace_ = V;
	}

	bool TOleContainer::GetIconic() const
	{
		GetContext().CheckThread();
		return Iconic_;
	}

	void TOleContainer::SetIconic(bool V)
	{
		CheckMutable();
		if (V && GetState() >= TOleState::InPlaceActive)
			Close();
		if (Content_)
			Content_->SetAspect(V);
		Iconic_ = V;
		RefreshExtent();
		Invalidate();
	}

	TOleSizeMode TOleContainer::GetSizeMode() const
	{
		GetContext().CheckThread();
		return Size_;
	}

	void TOleContainer::SetSizeMode(TOleSizeMode V)
	{
		CheckMutable();
		if (V < TOleSizeMode::Clip || V > TOleSizeMode::AutoSize)
			throw std::invalid_argument("Invalid OLE size mode.");
		Size_ = V;
		RefreshExtent();
		Invalidate();
	}

	TBorderStyle TOleContainer::GetBorderStyle() const
	{
		GetContext().CheckThread();
		return Border_;
	}

	void TOleContainer::SetBorderStyle(TBorderStyle V)
	{
		CheckMutable();
		if (V != TBorderStyle::None && V != TBorderStyle::Single)
			throw std::invalid_argument("Invalid OLE border style.");
		Border_ = V;
		RefreshExtent();
		Invalidate();
	}

	std::wstring TOleContainer::GetObjectData() const
	{
		GetContext().CheckThread();
		if (!Content_ || !Content_->Link.empty())
			return {};
		Content_->Save();
		if (Content_->Encoded.empty())
		{
			STATSTG Info{};
			OleCheck(Content_->Bytes->Stat(&Info, STATFLAG_NONAME), "Measure OLE storage");
			if (Info.cbSize.HighPart)
				throw std::length_error("OLE storage exceeds the inline data limit.");
			std::vector<BYTE> Data(Info.cbSize.LowPart);
			ULONG Read{};
			OleCheck(Content_->Bytes->ReadAt({}, Data.data(), Info.cbSize.LowPart, &Read), "Read OLE storage bytes");
			if (Read != Data.size())
				throw std::runtime_error("Incomplete OLE storage read.");
			Content_->Encoded = Detail::Encode(Data);
		}
		return Content_->Encoded;
	}

	void TOleContainer::SetObjectData(std::wstring_view V)
	{
		CheckMutable();
		if (!V.empty())
			Replace(Detail::FromData(*this, V));
		else if (Content_ && Content_->Link.empty())
			DestroyObject();
	}

	std::wstring TOleContainer::GetLinkPath() const
	{
		GetContext().CheckThread();
		return Content_ ? Content_->Link : L"";
	}

	void TOleContainer::SetLinkPath(std::wstring_view V)
	{
		CheckMutable();
		if (!V.empty())
			Replace(FileObject(*this, V, true));
		else if (Content_ && !Content_->Link.empty())
			DestroyObject();
	}

	TEvent<>& TOleContainer::GetOnActivate()
	{
		return Activate_;
	}

	TEvent<>& TOleContainer::GetOnDeactivate()
	{
		return Deactivate_;
	}

	TEvent<const TOleObjectMove&>& TOleContainer::GetOnObjectMove()
	{
		return Move_;
	}

	RECT TOleContainer::ObjectRect() const
	{
		RECT R{};
		GetClientRect(GetHandle(), &R);
		if (Border_ == TBorderStyle::Single)
			InflateRect(&R, -1, -1);
		SIZEL Extent{};
		if (!Content_ || Size_ == TOleSizeMode::Stretch || FAILED(Content_->Object->GetExtent(Iconic_ ? DVASPECT_ICON : DVASPECT_CONTENT, &Extent)) ||
			Extent.cx <= 0 || Extent.cy <= 0)
			return R;
		const int Dpi = GetDpiForWindow(GetHandle());
		LONG W = MulDiv(Extent.cx, Dpi, 2540), H = MulDiv(Extent.cy, Dpi, 2540);
		if (Size_ == TOleSizeMode::Scale && W > 0 && H > 0)
		{
			const double Scale = std::min(double(R.right - R.left) / W, double(R.bottom - R.top) / H);
			W = static_cast<LONG>(W * Scale);
			H = static_cast<LONG>(H * Scale);
		}
		if (Size_ == TOleSizeMode::Center || Size_ == TOleSizeMode::Scale)
		{
			R.left += (R.right - R.left - W) / 2;
			R.top += (R.bottom - R.top - H) / 2;
		}
		R.right = R.left + W;
		R.bottom = R.top + H;
		return R;
	}

	void TOleContainer::RefreshExtent()
	{
		if (Size_ != TOleSizeMode::AutoSize || !Content_)
			return;
		auto Geometry = GetGeometry();
		auto* Child = std::get_if<TChildGeometry>(&Geometry);
		SIZEL Extent{};
		if (!Child || FAILED(Content_->Object->GetExtent(Iconic_ ? DVASPECT_ICON : DVASPECT_CONTENT, &Extent)))
			return;
		const int Border = Border_ == TBorderStyle::Single ? 2 : 0;
		Child->Width = MulDiv(Extent.cx, 96, 2540) + Border;
		Child->Height = MulDiv(Extent.cy, 96, 2540) + Border;
		SetGeometry(Geometry);
	}

	void TOleContainer::Paint(HDC Dc, const RECT&)
	{
		RECT R{};
		GetClientRect(GetHandle(), &R);
		if (Border_ == TBorderStyle::Single)
			FrameRect(Dc, &R, ::Dcl::SystemColorBrush(COLOR_WINDOWFRAME));
		if (Content_ && GetState() < TOleState::InPlaceActive)
		{
			const auto Bounds = ObjectRect();
			OleDraw(Content_->Object.Get(), Iconic_ ? DVASPECT_ICON : DVASPECT_CONTENT, Dc, &Bounds);
		}
	}

	bool TOleContainer::Input(const TCustomInput& I)
	{
		if (Content_ && I.Kind == TCustomInputKind::PointerDown && I.Button == TPointerButton::Left && I.DoubleClick &&
			Activation_ == TOleAutoActivate::DoubleClick)
		{
			DoVerb(OLEIVERB_PRIMARY);
			return true;
		}
		return false;
	}

	bool TOleContainer::NativeMessage(UINT M, WPARAM, LPARAM, LRESULT&)
	{
		if (GetMode() != TCreationMode::Runtime)
			return false;
		if (M == WM_SETFOCUS && Content_ && Activation_ == TOleAutoActivate::GetFocus && GetState() < TOleState::InPlaceActive)
			DoVerb(OLEIVERB_PRIMARY);
		if (M == WM_SIZE)
		{
			if (GetState() >= TOleState::InPlaceActive)
			{
				ComPtr<IOleInPlaceObject> Object;
				OleCheck(Content_->Object.As(&Object), "Query in-place object");
				const auto Pos = ObjectRect();
				RECT Clip{};
				GetClientRect(GetHandle(), &Clip);
				OleCheck(Object->SetObjectRects(&Pos, &Clip), "Resize in-place object");
			}
		}
		return false;
	}

	void TOleContainer::ReleaseInteraction()
	{
		if (Content_ && Content_->Site->Frame->InPlaceObject)
		{
			auto Object = Content_->Site->Frame->InPlaceObject;
			OleCheck(Object->InPlaceDeactivate(), "Release in-place window");
		}
		TCustomControl::ReleaseInteraction();
	}

	DCL_BEGIN_COLD_CODE
#include "ole_metadata.inc"
	DCL_END_COLD_CODE
} // namespace Dcl
