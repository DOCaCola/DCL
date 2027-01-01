namespace OleFixture
{
	using Microsoft::WRL::ClassicCom;
	using Microsoft::WRL::ComPtr;
	using Microsoft::WRL::RuntimeClass;
	using Microsoft::WRL::RuntimeClassFlags;
	const CLSID Class{ 0x73bac89b, 0x7da8, 0x46f6, { 0xac, 0x56, 0x54, 0x6b, 0x8f, 0x9e, 0x19, 0xc1 } };
	int Live = 0;

	template<class... Interfaces>
	struct TDataObject : RuntimeClass<RuntimeClassFlags<ClassicCom>, Interfaces..., IDataObject>
	{
		HRESULT STDMETHODCALLTYPE GetData(FORMATETC* F, STGMEDIUM* Out) override
		{
			if (QueryGetData(F) != S_OK)
				return DV_E_FORMATETC;
			auto Memory = GlobalAlloc(GHND, sizeof(BITMAPINFOHEADER) + 4);
			if (!Memory)
				return E_OUTOFMEMORY;
			auto* D = static_cast<BITMAPINFOHEADER*>(GlobalLock(Memory));
			*D = { sizeof(*D), 1, 1, 1, 32, BI_RGB, 4 };
			GlobalUnlock(Memory);
			*Out = { TYMED_HGLOBAL };
			Out->hGlobal = Memory;
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE GetDataHere(FORMATETC*, STGMEDIUM*) override
		{
			return DV_E_FORMATETC;
		}

		HRESULT STDMETHODCALLTYPE QueryGetData(FORMATETC* F) override
		{
			return F->cfFormat == CF_DIB && F->dwAspect == DVASPECT_CONTENT && (F->tymed & TYMED_HGLOBAL) ? S_OK : DV_E_FORMATETC;
		}

		HRESULT STDMETHODCALLTYPE EnumFormatEtc(DWORD Direction, IEnumFORMATETC** Out) override
		{
			const FORMATETC Format{ CF_DIB, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
			return Direction == DATADIR_GET ? SHCreateStdEnumFmtEtc(1, &Format, Out) : E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE GetCanonicalFormatEtc(FORMATETC*, FORMATETC* Result) override
		{
			Result->ptd = nullptr;
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE SetData(FORMATETC*, STGMEDIUM*, BOOL) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE DAdvise(FORMATETC*, DWORD, IAdviseSink*, DWORD*) override
		{
			return OLE_E_ADVISENOTSUPPORTED;
		}

		HRESULT STDMETHODCALLTYPE DUnadvise(DWORD) override
		{
			return OLE_E_NOCONNECTION;
		}

		HRESULT STDMETHODCALLTYPE EnumDAdvise(IEnumSTATDATA**) override
		{
			return OLE_E_ADVISENOTSUPPORTED;
		}
	};

	struct TObject final : TDataObject<IOleObject, IPersistStorage, IPersistFile, IOleInPlaceObject, IOleCache>
	{
		ComPtr<IOleAdviseHolder> ObjectAdvice;
		ComPtr<IDataAdviseHolder> DataAdvice;
		ComPtr<IOleClientSite> Site;
		bool Active = false;
		ComPtr<IOleInPlaceFrame> MenuFrame;
		HMENU Shared = nullptr;
		HOLEMENU Descriptor = nullptr;
		DWORD Value = 10;
		inline static bool LargeStream = false;

		TObject()
		{
			++Live;
		}

		~TObject()
		{
			--Live;
		}

		HRESULT STDMETHODCALLTYPE GetClassID(CLSID* Out) override
		{
			*Out = Class;
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE IsDirty() override
		{
			return S_FALSE;
		}

		HRESULT STDMETHODCALLTYPE InitNew(IStorage*) override
		{
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE Load(IStorage* Storage) override
		{
			ComPtr<IStream> Stream;
			HRESULT H = Storage->OpenStream(L"Value", nullptr, STGM_READ | STGM_SHARE_EXCLUSIVE, 0, &Stream);
			return FAILED(H) ? H : Stream->Read(&Value, sizeof(Value), nullptr);
		}

		HRESULT STDMETHODCALLTYPE Load(LPCOLESTR Path, DWORD) override
		{
			ComPtr<IStorage> Storage;
			const auto H = StgOpenStorage(Path, nullptr, STGM_READ | STGM_SHARE_DENY_WRITE, nullptr, 0, &Storage);
			return FAILED(H) ? H : Load(Storage.Get());
		}

		HRESULT STDMETHODCALLTYPE Save(LPCOLESTR, BOOL) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE SaveCompleted(LPCOLESTR) override
		{
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE GetCurFile(LPOLESTR*) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE Save(IStorage* Storage, BOOL) override
		{
			ComPtr<IStream> Stream;
			HRESULT H = Storage->CreateStream(L"Value", STGM_CREATE | STGM_WRITE | STGM_SHARE_EXCLUSIVE, 0, 0, &Stream);
			if (SUCCEEDED(H) && LargeStream)
			{
				ULARGE_INTEGER Extent{};
				Extent.QuadPart = 800 * 1024;
				H = Stream->SetSize(Extent);
			}
			return FAILED(H) ? H : Stream->Write(&Value, sizeof(Value), nullptr);
		}

		HRESULT STDMETHODCALLTYPE SaveCompleted(IStorage*) override
		{
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE HandsOffStorage() override
		{
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE SetClientSite(IOleClientSite* V) override
		{
			Site = V;
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE GetClientSite(IOleClientSite** V) override
		{
			return Site.CopyTo(V);
		}

		HRESULT STDMETHODCALLTYPE SetHostNames(LPCOLESTR, LPCOLESTR) override
		{
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE Close(DWORD) override
		{
			return InPlaceDeactivate();
		}

		HRESULT STDMETHODCALLTYPE SetMoniker(DWORD, IMoniker*) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE GetMoniker(DWORD, DWORD, IMoniker**) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE InitFromData(IDataObject*, BOOL, DWORD) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE GetClipboardData(DWORD, IDataObject**) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE DoVerb(LONG Verb, MSG*, IOleClientSite* S, LONG, HWND Window, LPCRECT) override
		{
			if (Verb == 1)
			{
				++Value;
				return S_OK;
			}
			if (Verb == 2)
				return Value == 11 ? S_OK : E_FAIL;
			ComPtr<IOleInPlaceSite> Host;
			HRESULT H = S->QueryInterface(IID_PPV_ARGS(&Host));
			if (FAILED(H) || Host->CanInPlaceActivate() != S_OK)
				return E_FAIL;
			H = Host->OnInPlaceActivate();
			if (FAILED(H))
				return H;
			Active = true;
			ComPtr<IOleInPlaceFrame> Frame;
			ComPtr<IOleInPlaceUIWindow> Doc;
			RECT R{}, Clip{};
			OLEINPLACEFRAMEINFO Info{ sizeof(Info) };
			H = Host->GetWindowContext(&Frame, &Doc, &R, &Clip, &Info);
			if (FAILED(H) || Info.hwndFrame != GetAncestor(Window, GA_ROOT))
				return E_FAIL;
			BORDERWIDTHS Border{ 0, 8, 0, 0 };
			H = Frame->SetBorderSpace(&Border);
			if (FAILED(H))
				return H;
			Shared = CreateMenu();
			MenuFrame = Frame;
			OLEMENUGROUPWIDTHS Groups{};
			H = Frame->InsertMenus(Shared, &Groups);
			if (FAILED(H))
				return H;
			for (int Group = 0; Group < 6; Group += 2)
			{
				if (Groups.width[Group] != 1 || Groups.width[Group + 1] != 0)
					return E_FAIL;
				if (!InsertMenuW(Shared, Group + 1, MF_BYPOSITION | MF_POPUP, reinterpret_cast<UINT_PTR>(CreatePopupMenu()), L"Server"))
					return E_FAIL;
				Groups.width[Group + 1] = 1;
			}
			Descriptor = OleCreateMenuDescriptor(Shared, &Groups);
			if (!Descriptor)
				return E_OUTOFMEMORY;
			H = Frame->SetMenu(Shared, Descriptor, Window);
			return FAILED(H) ? H : Host->OnUIActivate();
		}

		HRESULT STDMETHODCALLTYPE EnumVerbs(IEnumOLEVERB**) override
		{
			return OLEOBJ_E_NOVERBS;
		}

		HRESULT STDMETHODCALLTYPE Update() override
		{
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE IsUpToDate() override
		{
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE GetUserClassID(CLSID* V) override
		{
			return GetClassID(V);
		}

		HRESULT STDMETHODCALLTYPE GetUserType(DWORD, LPOLESTR*) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE SetExtent(DWORD, SIZEL*) override
		{
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE GetExtent(DWORD, SIZEL* V) override
		{
			*V = { 2540, 2540 };
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE Advise(IAdviseSink* Sink, DWORD* Connection) override
		{
			const auto H = ObjectAdvice ? S_OK : CreateOleAdviseHolder(&ObjectAdvice);
			return FAILED(H) ? H : ObjectAdvice->Advise(Sink, Connection);
		}

		HRESULT STDMETHODCALLTYPE Unadvise(DWORD Connection) override
		{
			return ObjectAdvice->Unadvise(Connection);
		}

		HRESULT STDMETHODCALLTYPE EnumAdvise(IEnumSTATDATA** Out) override
		{
			return ObjectAdvice ? ObjectAdvice->EnumAdvise(Out) : OLE_E_ADVISENOTSUPPORTED;
		}

		HRESULT STDMETHODCALLTYPE DAdvise(FORMATETC* Format, DWORD Flags, IAdviseSink* Sink, DWORD* Connection) override
		{
			const auto H = DataAdvice ? S_OK : CreateDataAdviseHolder(&DataAdvice);
			return FAILED(H) ? H : DataAdvice->Advise(this, Format, Flags, Sink, Connection);
		}

		HRESULT STDMETHODCALLTYPE DUnadvise(DWORD Connection) override
		{
			return DataAdvice->Unadvise(Connection);
		}

		HRESULT STDMETHODCALLTYPE GetMiscStatus(DWORD, DWORD* V) override
		{
			*V = 0;
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE SetColorScheme(LOGPALETTE*) override
		{
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE Cache(FORMATETC*, DWORD, DWORD* Cookie) override
		{
			*Cookie = 1;
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE Uncache(DWORD) override
		{
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE EnumCache(IEnumSTATDATA**) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE InitCache(IDataObject*) override
		{
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE SetData(FORMATETC* Format, STGMEDIUM* Medium, BOOL Release) override
		{
			return Format->dwAspect == DVASPECT_ICON && Medium->tymed == TYMED_MFPICT && Medium->hMetaFilePict && !Release ? S_OK : E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE GetWindow(HWND* W) override
		{
			*W = nullptr;
			return E_FAIL;
		}

		HRESULT STDMETHODCALLTYPE ContextSensitiveHelp(BOOL) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE InPlaceDeactivate() override
		{
			if (!std::exchange(Active, false))
				return S_OK;
			ComPtr<IOleInPlaceSite> Host;
			if (MenuFrame)
			{
				MenuFrame->SetMenu(nullptr, nullptr, nullptr);
				MenuFrame->RemoveMenus(Shared);
				if (Descriptor)
					OleDestroyMenuDescriptor(Descriptor);
				if (Shared)
					DestroyMenu(Shared);
				MenuFrame.Reset();
			}
			HRESULT H = Site.As(&Host);
			return FAILED(H) ? H : Host->OnInPlaceDeactivate();
		}

		HRESULT STDMETHODCALLTYPE UIDeactivate() override
		{
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE SetObjectRects(LPCRECT, LPCRECT) override
		{
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE ReactivateAndUndo() override
		{
			return E_NOTIMPL;
		}
	};

	struct TPasteData final : TDataObject<>
	{
		const CLIPFORMAT Embedded = static_cast<CLIPFORMAT>(RegisterClipboardFormatW(L"Embedded Object"));
		const CLIPFORMAT Link = static_cast<CLIPFORMAT>(RegisterClipboardFormatW(L"Link Source"));
		const CLIPFORMAT Descriptor = static_cast<CLIPFORMAT>(RegisterClipboardFormatW(L"Object Descriptor"));
		std::filesystem::path Path;
		bool Embed = false, Fail = false, Iconic = false;

		HRESULT STDMETHODCALLTYPE GetData(FORMATETC* F, STGMEDIUM* Out) override
		{
			if (QueryGetData(F) != S_OK)
				return DV_E_FORMATETC;
			if (F->cfFormat == CF_METAFILEPICT)
			{
				wchar_t Label[] = L"Test", File[] = L"";
				*Out = { TYMED_MFPICT };
				Out->hMetaFilePict = OleMetafilePictFromIconAndLabel(LoadIconW(nullptr, IDI_APPLICATION), Label, File, 0);
				return Out->hMetaFilePict ? S_OK : E_OUTOFMEMORY;
			}
			if (F->cfFormat == Descriptor)
			{
				auto Memory = GlobalAlloc(GHND, sizeof(OBJECTDESCRIPTOR));
				if (!Memory)
					return E_OUTOFMEMORY;
				auto* D = static_cast<OBJECTDESCRIPTOR*>(GlobalLock(Memory));
				D->cbSize = sizeof(*D);
				D->clsid = Class;
				D->dwDrawAspect = Iconic ? DVASPECT_ICON : DVASPECT_CONTENT;
				GlobalUnlock(Memory);
				*Out = { TYMED_HGLOBAL };
				Out->hGlobal = Memory;
				return S_OK;
			}
			if (F->cfFormat != Link)
				return DV_E_FORMATETC;
			ComPtr<IMoniker> Source;
			ComPtr<IStream> Stream;
			HRESULT H = CreateFileMoniker(Path.c_str(), &Source);
			if (SUCCEEDED(H))
				H = CreateStreamOnHGlobal(nullptr, TRUE, &Stream);
			if (SUCCEEDED(H))
				H = OleSaveToStream(Source.Get(), Stream.Get());
			if (SUCCEEDED(H))
				H = WriteClassStm(Stream.Get(), Class);
			if (SUCCEEDED(H))
			{
				*Out = { TYMED_ISTREAM };
				Out->pstm = Stream.Detach();
			}
			return H;
		}

		HRESULT STDMETHODCALLTYPE GetDataHere(FORMATETC* F, STGMEDIUM* Out) override
		{
			if (!Embed || F->cfFormat != Embedded || Out->tymed != TYMED_ISTORAGE)
				return DV_E_FORMATETC;
			if (Fail)
				return STG_E_WRITEFAULT;
			auto Object = Microsoft::WRL::Make<TObject>();
			Object->Value = 11;
			return OleSave(Object.Get(), Out->pstg, FALSE);
		}

		HRESULT STDMETHODCALLTYPE QueryGetData(FORMATETC* F) override
		{
			if (Iconic && F->dwAspect == DVASPECT_ICON && F->cfFormat == CF_METAFILEPICT && (F->tymed & TYMED_MFPICT))
				return S_OK;
			if (F->dwAspect != DVASPECT_CONTENT)
				return DV_E_DVASPECT;
			if (Embed && F->cfFormat == Embedded && (F->tymed & TYMED_ISTORAGE))
				return S_OK;
			if (!Path.empty() && F->cfFormat == Link && (F->tymed & TYMED_ISTREAM))
				return S_OK;
			return Embed && F->cfFormat == Descriptor && (F->tymed & TYMED_HGLOBAL) ? S_OK : DV_E_FORMATETC;
		}

		HRESULT STDMETHODCALLTYPE EnumFormatEtc(DWORD Direction, IEnumFORMATETC** Out) override
		{
			if (Direction != DATADIR_GET)
				return E_NOTIMPL;
			FORMATETC Formats[4]{};
			UINT Count = 0;
			if (Embed)
			{
				Formats[Count++] = { Embedded, nullptr, DVASPECT_CONTENT, -1, TYMED_ISTORAGE };
				Formats[Count++] = { Descriptor, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
				if (Iconic)
					Formats[Count++] = { CF_METAFILEPICT, nullptr, DVASPECT_ICON, -1, TYMED_MFPICT };
			}
			if (!Path.empty())
				Formats[Count++] = { Link, nullptr, DVASPECT_CONTENT, -1, TYMED_ISTREAM };
			return SHCreateStdEnumFmtEtc(Count, Formats, Out);
		}
	};

	struct TFactory final : RuntimeClass<RuntimeClassFlags<ClassicCom>, IClassFactory>
	{
		HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* Outer, REFIID I, void** Out) override
		{
			if (Outer)
				return CLASS_E_NOAGGREGATION;
			return Microsoft::WRL::Make<TObject>()->QueryInterface(I, Out);
		}

		HRESULT STDMETHODCALLTYPE LockServer(BOOL) override
		{
			return S_OK;
		}
	};
} // namespace OleFixture

void OleContainerScenario()
{
	auto& Clipboard = *TTestClipboardScope::Current;
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	Root.Name = "OleForm";
	auto Factory = Microsoft::WRL::Make<OleFixture::TFactory>();
	DWORD Cookie{};
	const auto H = CoRegisterClassObject(OleFixture::Class, Factory.Get(), CLSCTX_LOCAL_SERVER, REGCLS_MULTIPLEUSE, &Cookie);
	if (FAILED(H))
		throw std::system_error(H, std::system_category(), "Register test OLE class");

	struct TRegistration
	{
		DWORD Cookie;

		~TRegistration()
		{
			CoRevokeClassObject(Cookie);
		}
	} Registration{ Cookie };

	auto& C = Root.Create<TOleContainer>();
	C.Name = "Embedded";
	C.Parent = &Root;
	C.AutoActivate = TOleAutoActivate::Manual;
	C.Align = TAlign::Client;
	auto& Menu = Root.Create<TMainMenu>();
	Menu.Name = "FormMenu";
	for (int Group : { 0, 2, 4 })
	{
		auto& Heading = Menu.AddItem(TMenuItemKind::Submenu);
		Heading.Name = "Group" + std::to_string(Group);
		Heading.Caption = L"Group " + std::to_wstring(Group);
		Heading.GroupIndex = Group;
	}
	Root.SetMainMenu(TComponentRef<TMainMenu>(Menu));
	Root.Realize();
	C.CreateObject(OleFixture::Class);
	const auto Original = C.GetObjectData();
	CHECK(!C.CanPaste && !C.Paste());
	auto Data = Microsoft::WRL::Make<OleFixture::TPasteData>();
	Clipboard.OleData = Data.Get();
	CHECK(!C.CanPaste && !C.Paste() && C.GetObjectData() == Original);
	Data->Embed = true;
	Data->Fail = true;
	CHECK(C.CanPaste &&
		Throws<std::system_error>(
			[&]
			{
				C.Paste();
			}));
	CHECK(C.GetObjectData() == Original && !C.Iconic);
	C.DoVerb(1);
	C.DoVerb(2);
	Data->Fail = false;
	Data->Iconic = true;
	CHECK(C.Paste() && C.Iconic);
	Data->Iconic = false;
	CHECK(C.Paste() && !C.Iconic && C.GetLinkPath().empty());
	C.DoVerb(2);
	CHECK(C.GetVerbs().empty() && C.Modified);
	const auto AuthoredTop = C.GetNativeBounds()->Top;
	C.DoVerb(OLEIVERB_INPLACEACTIVATE);
	CHECK(C.State == TOleState::UIActive);
	CHECK(C.GetNativeBounds()->Top == AuthoredTop + 8);
	auto Merged = GetMenu(Root.GetHandle());
	CHECK(Merged != Menu.GetHandle() && GetMenuItemCount(Merged) == 6);
	Data->Fail = true;
	CHECK(Throws<std::system_error>(
		[&]
		{
			C.Paste();
		}));
	CHECK(C.State == TOleState::UIActive && GetMenu(Root.GetHandle()) == Merged);
	Data->Fail = false;
	for (int I = 0; I < 3; ++I)
		CHECK(GetSubMenu(Merged, I * 2) == GetSubMenu(Menu.GetHandle(), I));
	Menu.GetItem(1).Caption = L"Updated group";
	wchar_t Caption[32]{};
	CHECK(GetMenuStringW(Merged, 2, Caption, 32, MF_BYPOSITION) && std::wstring_view(Caption) == L"Updated group");
	C.Close();
	CHECK(GetMenu(Root.GetHandle()) == Menu.GetHandle() && GetMenuItemCount(Menu.GetHandle()) == 3);
	CHECK(C.GetNativeBounds()->Top == AuthoredTop);
	OleFixture::TObject::LargeStream = true;
	const auto Text = WriteForm(CaptureForm(Root).GetDocument(), GetBuiltinFormComponents()->GetCatalog());
	OleFixture::TObject::LargeStream = false;
	CHECK(Text.size() > 1024 * 1024);
	CHECK(Text.find("ObjectData") != Text.npos);
	{
		auto Loaded = LoadForm(Root.GetContext(), Text);
		auto& Embedded = dynamic_cast<TOleContainer&>(*Loaded.GetRoot().FindComponent("Embedded"));
		dynamic_cast<TForm&>(Loaded.GetRoot()).Realize();
		Embedded.DoVerb(2);
		CHECK(Embedded.AutoActivate == TOleAutoActivate::Manual && !Embedded.GetObjectData().empty());
	}
	Data->Path = std::filesystem::temp_directory_path() / (L"DclOleLink-" + std::to_wstring(GetCurrentProcessId()) + L".ole");

	struct TSourceFile
	{
		std::filesystem::path Path;

		~TSourceFile()
		{
			std::error_code Error;
			std::filesystem::remove(Path, Error);
			CHECK(!Error);
		}
	} SourceFile{ Data->Path };

	C.SaveToFile(Data->Path);
	CHECK(C.CanPaste && C.Paste() && C.GetLinkPath().empty());
	Data->Embed = false;
	CHECK(C.CanPaste && C.Paste());
	CHECK(std::filesystem::equivalent(C.GetLinkPath(), Data->Path) && C.GetObjectData().empty());
	Clipboard.OleData = nullptr;
	CHECK(Data.Reset() == 0);
	C.DestroyObject();
	CHECK(C.State == TOleState::Empty && OleFixture::Live == 0);
}
