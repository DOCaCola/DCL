void BalloonHintRuntime()
{
	using Access = Detail::TBalloonHintTestAccess;
	TUiContext Ui;
	TApplication App(Ui);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& Panel = Form->Create<TPanel>();
	Panel.Parent = Form.get();
	auto& Button = Form->Create<TButton>();
	Button.Parent = &Panel;
	auto& Shape = Form->Create<TShape>();
	Shape.Parent = &Panel;
	auto Hint = MakeComponent<TBalloonHint>(TConstructionContext(Ui));
	auto Images = MakeComponent<TImageList>(TConstructionContext(Ui));
	RealizeHost(*Form, TDesktopPolicy::Hidden);
	const auto Require = [&](bool Value)
	{
		CHECK(Value);
		if (!Value)
			throw TScenarioFailure{};
	};
	Require(Hint->Delay == 500 && Hint->HideAfter == -1 && Hint->Style == TBalloonHintStyle::Balloon && !Hint->Images);
	Hint->ShowHint(Button, L"Hidden form", L"");
	Require(!Access::Registration(*Hint));

	struct THiddenOwner
	{
		explicit THiddenOwner(HWND Root)
		{
			Access::SetHiddenOwner(Root);
		}

		~THiddenOwner()
		{
			Access::SetHiddenOwner(nullptr);
		}
	} Hidden(Form->GetHandle());

	Hint->ShowHint(Button, L"Earlier", L"button");
	const auto Old = Access::Registration(*Hint);
	const HWND Receiver = Access::Receiver(*Hint);
	Require(Old && Receiver && !Access::Popup(*Hint));
	const auto Deliver = [&](UINT_PTR Id)
	{
		SendMessageW(Receiver, WM_TIMER, Id, 0);
		Require(!App.GetLastException());
	};
	const auto Queued = [&]
	{
		MSG M{};
		Require(PeekMessageW(&M, Receiver, WM_TIMER, WM_TIMER, PM_REMOVE) != FALSE);
		Require(M.wParam == Access::Registration(*Hint));
		DispatchMessageW(&M);
		Require(!App.GetLastException());
	};
	Hint->Delay = 0;
	Hint->HideAfter = 25000;
	Hint->ShowHint(Shape, L"Shape", L"Description");
	const auto Current = Access::Registration(*Hint);
	Require(Current && Current != Old);
	Deliver(Old);
	Require(!Access::Popup(*Hint) && Access::Registration(*Hint) == Current);
	Queued();
	const auto Popup = Access::Popup(*Hint);
	Require(Popup && !IsWindowVisible(Popup) && GetWindow(Popup, GW_OWNER) == Form->GetHandle());
	wchar_t PopupClass[64]{};
	Require(GetClassNameW(Popup, PopupClass, 64) && std::wstring_view(PopupClass) == TOOLTIPS_CLASSW);
	Require((GetWindowLongPtrW(Popup, GWL_STYLE) & TTS_BALLOON) != 0);
	const auto Ex = GetWindowLongPtrW(Popup, GWL_EXSTYLE);
	Require((Ex & (WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW)) == (WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW) && !(Ex & (WS_EX_TOPMOST | WS_EX_APPWINDOW)));
	Require(SendMessageW(Popup, WM_MOUSEACTIVATE, 0, 0) == MA_NOACTIVATE && SendMessageW(Popup, WM_NCHITTEST, 0, 0) == HTTRANSPARENT);
	const auto CheckPaint = [&](HWND W)
	{
		RECT R{};
		MONITORINFO Monitor{ sizeof(Monitor) };
		Require(GetWindowRect(W, &R) && GetMonitorInfoW(MonitorFromWindow(W, MONITOR_DEFAULTTONEAREST), &Monitor));
		Require(R.right > R.left && R.bottom > R.top && R.left >= Monitor.rcWork.left && R.right <= Monitor.rcWork.right &&
			R.top >= Monitor.rcWork.top && R.bottom <= Monitor.rcWork.bottom);
		TPaintedMemoryDc Drawn(R.right - R.left, R.bottom - R.top), Blank(R.right - R.left, R.bottom - R.top);
		Drawn.Fill(RGB(222, 11, 177));
		Blank.Fill(RGB(222, 11, 177));
		SendMessageW(W, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Drawn.Get()), PRF_CLIENT);
		Require(!Drawn.Equals(Blank));
	};
	CheckPaint(Popup);
	const auto OldExpiry = Access::Registration(*Hint);
	Require(OldExpiry && OldExpiry != Current);
	Hint->HideAfter = 0;
	Hint->Style = TBalloonHintStyle::Standard;
	const TPixelBounds Bounds{ INT_MAX - 4, INT_MAX - 4, 4, 4 };
	Hint->ShowHint(*Form, Bounds, L"", L"Edge");
	Require(!IsWindow(Popup));
	Deliver(OldExpiry);
	Require(!Access::Popup(*Hint));
	Queued();
	Require(Access::Popup(*Hint) && Access::Registration(*Hint));
	CheckPaint(Access::Popup(*Hint));
	Queued();
	Require(!Access::Popup(*Hint) && !Access::Registration(*Hint));
	Hint->ShowHint(Shape, L"Dismiss", L"Body");
	Queued();
	const auto Dismiss = Access::Popup(*Hint);
	const auto DismissExpiry = Access::Registration(*Hint);
	CHECK(Dismiss && DismissExpiry);
	SendMessageW(Dismiss, WM_CLOSE, 0, 0);
	CHECK(!Access::Popup(*Hint) && !Access::Registration(*Hint));
	MSG Stale{};
	CHECK(PeekMessageW(&Stale, Receiver, WM_TIMER, WM_TIMER, PM_REMOVE) && Stale.wParam == DismissExpiry);
	DispatchMessageW(&Stale);
	CHECK(!Access::Popup(*Hint) && !Access::Registration(*Hint));
	const std::wstring LongHeading(160, L'W');
	Hint->HideAfter = -1;
	Hint->ShowHint(Shape, LongHeading, L"Body");
	Queued();
	wchar_t Body[256]{};
	TOOLINFOW Tool{ sizeof(Tool) };
	Tool.hwnd = Form->GetHandle();
	Tool.uId = 1;
	Tool.lpszText = Body;
	SendMessageW(Access::Popup(*Hint), TTM_GETTEXTW, std::size(Body), reinterpret_cast<LPARAM>(&Tool));
	CHECK(Body == LongHeading + L"\r\nBody");
	Hint->HideHint();
	Hint->Delay = UINT32_MAX;
	Hint->HideAfter = INT_MAX;
	Hint->ShowHint(Shape, L"Maximum", L"");
	Require(Hint->Delay == UINT32_MAX && Hint->HideAfter == INT_MAX && Access::Registration(*Hint));
	Deliver(Access::Registration(*Hint));
	Require(Access::Popup(*Hint) && Access::Registration(*Hint));
	Deliver(Access::Registration(*Hint));
	Require(!Access::Popup(*Hint));
	Hint->Delay = USER_TIMER_MINIMUM;
	Hint->HideAfter = USER_TIMER_MINIMUM;
	Hint->ShowHint(Shape, L"Timed", L"");
	const auto FirstTick = NextTimerMessage(Receiver);
	Require(FirstTick.wParam == Access::Registration(*Hint));
	DispatchMessageW(&FirstTick);
	Require(Access::Popup(*Hint) && Access::Registration(*Hint) != FirstTick.wParam);
	const auto ExpiryTick = NextTimerMessage(Receiver);
	Require(ExpiryTick.wParam == Access::Registration(*Hint));
	DispatchMessageW(&ExpiryTick);
	Require(!Access::Popup(*Hint) && !Access::Registration(*Hint));
	Hint->HideAfter = -1;
	Hint->Delay = 40000;
	Hint->ShowHint(Shape, L"Held", L"");
	Deliver(Access::Registration(*Hint));
	Require(Access::Popup(*Hint) && !Access::Registration(*Hint));
	Panel.Visible = false;
	Require(!Access::Popup(*Hint));
	Panel.Visible = true;
	Hint->ShowHint(Shape, L"Detach", L"");
	const auto Detached = Access::Registration(*Hint);
	Require(Detached != 0);
	Shape.Parent = nullptr;
	Shape.Parent = &Panel;
	Deliver(Detached);
	Require(!Access::Popup(*Hint) && !Access::Registration(*Hint));
	Hint->ShowHint(Button, L"Delete", L"");
	const auto Deleted = Access::Registration(*Hint);
	Require(Deleted != 0);
	Form->Extract(Button).reset();
	Deliver(Deleted);
	Require(!Access::Popup(*Hint));
	Hint->ShowHint(Shape, L"Explicit hide", L"");
	Hint->HideHint();
	Require(!Access::Registration(*Hint));
	Hint->ShowHint(Shape, L"", L"");
	Require(!Access::Registration(*Hint));
	Require(Throws<std::out_of_range>(
		[&]
		{
			Hint->ShowHint(Shape, L"", L"", 0);
		}));
	Require(Throws<std::invalid_argument>(
		[&]
		{
			Hint->ShowHint(*Form, { INT_MAX, 0, 1, 0 }, L"", L"invalid");
		}));
	Images->SetImages(ImageFixture::Collection());
	Hint->Images = TComponentRef<TImageList>(*Images);
	Hint->ShowHint(Shape, L"", L"", 2);
	const auto Pending = Access::Registration(*Hint);
	Require(Pending != 0);
	const auto Assets = Images->GetImages();
	const TImageListEditRequest Move{ Hint->Images,
		{ { 16, 16 }, { 16, 16 }, TImageColorDepth::Color32, TImageCollection(std::array{ Assets.GetAsset(2) }),
			{ std::nullopt, std::nullopt, 0 } } };
	auto Edit = PrepareImageListEdit(std::span(&Move, 1));
	Edit.Apply();
	Require(Access::Registration(*Hint) == Pending);
	Deliver(Pending);
	Require(Access::Popup(*Hint) != nullptr);
	CheckPaint(Access::Popup(*Hint));
	Images->Remove(0);
	Require(!Access::Popup(*Hint));
	Images->SetImages(Assets);
	Hint->ShowHint(Shape, L"Text remains", L"", 0);
	Deliver(Access::Registration(*Hint));
	Images.reset();
	Require(!Hint->Images && Access::Popup(*Hint));
	Form.reset();
	Require(!Access::Popup(*Hint) && !Access::Receiver(*Hint));
	Hint.reset();
	auto Fresh = MakeComponent<TBalloonHint>(TConstructionContext(Ui));
	Require(Fresh->Delay == 500 && !Access::Receiver(*Fresh));
}

void BalloonHintDocument()
{
	TUiContext Ui;
	const auto Components = GetBuiltinFormComponents();
	const auto& Catalog = Components->GetCatalog();
	auto D = ImageFixture::Document();
	auto& Data = D.GetData();
	const std::string Id = "00000000000000000000000000000006";
	Data.Nodes.front().Components.push_back(Id);
	Data.Nodes.front().Properties.emplace_back("Visible", false);
	auto& Node = Data.Nodes.emplace_back();
	Node.Id = Id;
	Node.Class = "TBalloonHint";
	Node.Name = "HelpHint";
	const auto Defaults = ReadForm(WriteForm(D, Catalog), Catalog);
	CHECK(Defaults.GetData().Nodes.back().Properties.size() == 4 && Defaults.GetData().Nodes.back().Events.empty());
	for (const auto& [Key, Value] : std::array<std::pair<const char*, std::int64_t>, 7>{ { { "Delay", -1 }, { "Delay", INT64_C(4294967296) },
			 { "HideAfter", -2 }, { "HideAfter", INT64_C(2147483648) }, { "Style", -1 }, { "Style", 2 }, { "Style", INT64_MAX } } })
	{
		auto Bad = D;
		Bad.GetData().Nodes.back().Properties.emplace_back(Key, Value);
		CHECK(Throws<TFormError>(
			[&]
			{
				(void)NormalizeForm(Bad, Catalog);
			}));
	}
	auto Bad = D;
	Bad.GetData().Nodes.back().Properties.emplace_back("Images", TDocumentReference(Data.Root));
	CHECK(Throws<TFormError>(
		[&]
		{
			(void)NormalizeForm(Bad, Catalog);
		}));
	Node.Properties.emplace_back("Delay", std::int64_t{ UINT32_MAX });
	Node.Properties.emplace_back("HideAfter", std::int64_t{ 0 });
	Node.Properties.emplace_back("Style", std::int64_t{ 0 });
	Node.Properties.emplace_back("Images", TDocumentReference(ImageFixture::Images));
	const auto Bytes = WriteForm(D, Catalog);
	TFormLoadOptions Options;
	Options.Components = Components;
	for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
	{
		Options.Mode = Mode;
		auto Loaded = LoadForm(Ui, Bytes, Options);
		auto Hint = Loaded.GetReference<TBalloonHint>(Id);
		CHECK(Hint && Hint.Get()->Delay == UINT32_MAX && Hint.Get()->HideAfter == 0 && Hint.Get()->Style == TBalloonHintStyle::Standard &&
			Hint.Get()->Images.Get() == Loaded.GetReference<TImageList>(ImageFixture::Images).Get());
		Loaded.GetRoot().Realize();
		Hint.Get()->ShowHint(Loaded.GetRoot(), { 0, 0, 10, 10 }, L"Hidden", L"", 0);
		CHECK(!Detail::TBalloonHintTestAccess::Receiver(*Hint.Get()) && WriteForm(Loaded.GetSource(), Catalog) == Bytes);
		if (Mode.GetCreationMode() == TCreationMode::Runtime)
			CHECK(WriteForm(CaptureForm(Loaded).GetDocument(), Catalog) == Bytes);
	}
}
