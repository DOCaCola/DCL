struct TTaskbarShell final : Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>, ITaskbarList3>
{
	inline static thread_local TTaskbarShell* Instance = nullptr;
	unsigned Connections = 0, States = 0, Overlays = 0;
	HWND Window = nullptr;
	TBPFLAG State{};
	ULONGLONG Completed = 0, Maximum = 0;
	bool Icon = false;
	std::wstring Hint;

	TTaskbarShell()
	{
		Instance = this;
		Detail::TTaskbarTestAccess::SetFactory(
			[](ITaskbarList3** Result)
			{
				*Result = Instance;
				Instance->AddRef();
				return S_OK;
			});
	}

	~TTaskbarShell()
	{
		Detail::TTaskbarTestAccess::SetFactory(nullptr);
		Instance = nullptr;
	}

	HRESULT STDMETHODCALLTYPE HrInit() override
	{
		++Connections;
		return S_OK;
	}

	HRESULT STDMETHODCALLTYPE SetProgressValue(HWND W, ULONGLONG Value, ULONGLONG Total) override
	{
		Window = W;
		Completed = Value;
		Maximum = Total;
		State = TBPF_NORMAL;
		return S_OK;
	}

	HRESULT STDMETHODCALLTYPE SetProgressState(HWND W, TBPFLAG Flag) override
	{
		++States;
		Window = W;
		State = Flag;
		return S_OK;
	}

	HRESULT STDMETHODCALLTYPE SetOverlayIcon(HWND W, HICON Image, LPCWSTR Description) override
	{
		++Overlays;
		Window = W;
		Icon = Image && TrayIconAlive(Image);
		Hint = Description ? Description : L"";
		return S_OK;
	}

	HRESULT STDMETHODCALLTYPE AddTab(HWND) override
	{
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE DeleteTab(HWND) override
	{
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE ActivateTab(HWND) override
	{
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE SetActiveAlt(HWND) override
	{
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE MarkFullscreenWindow(HWND, BOOL) override
	{
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE RegisterTab(HWND, HWND) override
	{
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE UnregisterTab(HWND) override
	{
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE SetTabOrder(HWND, HWND) override
	{
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE SetTabActive(HWND, HWND, DWORD) override
	{
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE ThumbBarAddButtons(HWND, UINT, LPTHUMBBUTTON) override
	{
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE ThumbBarUpdateButtons(HWND, UINT, LPTHUMBBUTTON) override
	{
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE ThumbBarSetImageList(HWND, HIMAGELIST) override
	{
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE SetThumbnailTooltip(HWND, LPCWSTR) override
	{
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE SetThumbnailClip(HWND, RECT*) override
	{
		return E_NOTIMPL;
	}
};

int TaskbarButton()
{
	using P = TTaskbarProgressState;
	auto Shell = Microsoft::WRL::Make<TTaskbarShell>();
	TUiContext Ui;
	TApplication App(Ui);
	const auto Message = RegisterWindowMessageW(L"TaskbarButtonCreated");
	CHECK(Message);
	const TImageCollection Asset(std::array{ ImageFixture::VariantCollection().GetAsset(0) });
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& Bar = Form->Create<TTaskbar>();
	CHECK(Bar.ProgressState == P::None && !Bar.ProgressValue && !Bar.ProgressMaxValue && !Bar.OverlayIcon.GetCount() && Bar.OverlayHint.empty());
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Form->Create<TTaskbar>();
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Bar.Create<TTaskbar>();
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Bar.ProgressState = static_cast<P>(23);
		}));
	Bar.ProgressMaxValue = INT64_MAX;
	Bar.ProgressValue = INT64_MAX - 1;
	Bar.ProgressState = P::Paused;
	Bar.OverlayHint = L"Waiting";
	Bar.OverlayIcon = Asset;
	Form->Realize();
	CheckShellMessageFilter(Form->GetHandle(), Message);
	CHECK(!Shell->Connections);
	const auto Created = [&]
	{
		SendMessageW(Form->GetHandle(), Message, 0, 0);
		CHECK(Shell->Window == Form->GetHandle() && !App.GetLastException());
	};
	Created();
	CHECK(Shell->Connections == 1 && Shell->State == TBPF_PAUSED && Shell->Completed == INT64_MAX - 1 && Shell->Maximum == INT64_MAX);
	CHECK(Shell->Icon && Shell->Hint == L"Waiting");
	Bar.ProgressMaxValue = 50;
	CHECK(Bar.ProgressValue == 50 && Shell->Completed == 50 && Shell->Maximum == 50);
	Bar.ProgressValue = -1;
	CHECK(!Shell->Completed && !Bar.ProgressValue);
	Bar.ProgressValue = 51;
	CHECK(Shell->Completed == 50 && Bar.ProgressValue == 50);
	Bar.ProgressState = P::Normal;
	CHECK(Shell->State == TBPF_NORMAL);
	Bar.ProgressState = P::Indeterminate;
	Bar.ProgressValue = 33;
	CHECK(Shell->State == TBPF_INDETERMINATE);
	Bar.ProgressState = P::None;
	CHECK(Shell->State == TBPF_NOPROGRESS);
	Bar.ProgressState = P::Error;
	Bar.OverlayHint = L"Failed";
	CHECK(Shell->State == TBPF_ERROR && Shell->Hint == L"Failed");
	const auto Before = Shell->Overlays;
	Created();
	CHECK(Shell->Connections == 2 && Shell->Overlays == Before + 1 && Shell->Icon && Shell->State == TBPF_ERROR && Shell->Completed == 33);
	Form->RecreateHandle();
	CheckShellMessageFilter(Form->GetHandle(), Message);
	const auto States = Shell->States;
	Bar.ProgressValue = 16;
	CHECK(Shell->States == States && Shell->Connections == 2);
	Created();
	CHECK(Shell->Connections == 3 && Shell->Completed == 16 && Shell->Icon && Shell->Hint == L"Failed");
	Bar.OverlayIcon = TImageCollection{};
	CHECK(!Shell->Icon && Shell->Hint.empty());
	Bar.OverlayIcon = Asset;
	auto Pending = Form->Extract(Bar);
	CHECK(!Shell->Icon && Shell->State == TBPF_NOPROGRESS);
	Form->Adopt(std::move(Pending));
	CHECK(Shell->Connections == 4 && Shell->Icon && Shell->Completed == 16);
	Form->ShowInTaskbar = false;
	Form->RecreateHandle();
	CheckShellMessageFilter(Form->GetHandle(), Message);
	const auto Hidden = Shell->States;
	Bar.ProgressValue = 12;
	CHECK(Shell->States == Hidden);
	Form->ShowInTaskbar = true;
	Created();
	CHECK(Shell->Connections == 5 && Shell->Completed == 12 && Shell->Icon);
	Form->Erase(Bar);
	CHECK(!Shell->Icon && Shell->State == TBPF_NOPROGRESS);

	TFormLoadOptions Options;
	Options.Components = GetBuiltinFormComponents();
	const auto& Catalog = Options.Components->GetCatalog();
	TFormDocument D;
	TFormNode Root, Node;
	Root.Id = "00000000000000000000000000000001";
	Root.Class = "TForm";
	Root.HasParent = true;
	Root.Name = "TaskbarForm";
	Root.Properties.emplace_back("Visible", false);
	Node.Id = "00000000000000000000000000000002";
	Node.Class = "TTaskbar";
	Node.Name = "Status";
	Node.Properties.emplace_back("ProgressValue", std::int64_t{ 21 });
	Node.Properties.emplace_back("ProgressMaxValue", std::int64_t{ 40 });
	Node.Properties.emplace_back("ProgressState", std::int64_t{ 4 });
	Node.Properties.emplace_back("OverlayHint", "Waiting");
	Node.Properties.emplace_back("OverlayIcon", Asset);
	Root.Components.push_back(Node.Id);
	D.GetData().Root = Root.Id;
	D.GetData().ZOrder.emplace_back(Root.Id);
	D.GetData().Nodes = { Root, Node };
	const auto Bytes = WriteForm(D, Catalog);
	for (auto Mode : { TConstructionMode::Design(), TConstructionMode::Runtime() })
	{
		Options.Mode = Mode;
		auto Loaded = LoadForm(Ui, Bytes, Options);
		auto* Status = Loaded.GetReference<TTaskbar>(Node.Id).Get();
		CHECK(Status && Status->ProgressState == P::Paused && Status->ProgressValue == 21 && Status->ProgressMaxValue == 40 &&
			Status->OverlayIcon == Asset && Status->OverlayHint == L"Waiting");
		Loaded.GetRoot().Realize();
		SendMessageW(Loaded.GetRoot().GetHandle(), Message, 0, 0);
		if (Mode.GetCreationMode() == TCreationMode::Design)
			CHECK(Shell->Connections == 5);
		else
		{
			CHECK(Shell->Connections == 6 && Shell->Icon && Shell->Hint == L"Waiting" && Shell->State == TBPF_PAUSED && Shell->Completed == 21);
			CHECK(WriteForm(CaptureForm(Loaded).GetDocument(), Catalog) == Bytes);
		}
	}
	CHECK(!App.GetLastException());
	return 0;
}
