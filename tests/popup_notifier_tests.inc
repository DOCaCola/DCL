void PopupNotifierRuntime()
{
	using Access = Detail::TPopupNotifierTestAccess;
	TUiContext Ui;
	TApplication App(Ui);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& N = Form->Create<TPopupNotifier>();

	const auto Require = [](bool Condition)
	{
		CHECK(Condition);
		if (!Condition)
			throw TScenarioFailure{};
	};
	Require(!N.Visible && N.Title.empty() && N.Text.empty() && !N.Icon.GetCount());
	Require(N.Color == TColorValue{ TSystemColor::InfoBackground } && N.TitleFont == TFontValue{ TSystemMessageFont{} } && N.TextFont == N.TitleFont);
	N.Show();
	Require(N.Visible && !Access::Popup(N));
	RealizeHost(*Form, TDesktopPolicy::Hidden);
	const HWND Focus = GetFocus();
	const auto Owner = Form->GetHandle();
	Require(Owner && !IsWindowVisible(Owner) && !Access::Popup(N));
	N.Title = L"Notification";
	N.Text = L"One line";
	Access::HiddenOwner(N, Owner);
	const auto Popup = Access::Popup(N);
	Require(Popup && GetWindow(Popup, GW_OWNER) == Owner && !IsWindowVisible(Popup));
	const auto Ex = GetWindowLongPtrW(Popup, GWL_EXSTYLE);
	Require((Ex & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) == (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE) &&
		!(Ex & (WS_EX_TOPMOST | WS_EX_APPWINDOW | WS_EX_TRANSPARENT)));
	const auto Button = GetDlgItem(Popup, 1);
	Require(Button && GetParent(Button) == Popup);
	wchar_t Caption[32]{};
	GetWindowTextW(Button, Caption, 32);
	Require(std::wstring_view(Caption) == L"Close");
	Require(SendMessageW(Popup, WM_MOUSEACTIVATE, 0, 0) == MA_NOACTIVATE && SendMessageW(Button, WM_MOUSEACTIVATE, 0, 0) == MA_NOACTIVATE);
	RECT B{}, Area{};
	MONITORINFO Info{ sizeof(Info) };
	Require(GetWindowRect(Popup, &Area) && GetMonitorInfoW(MonitorFromWindow(Owner, MONITOR_DEFAULTTONEAREST), &Info));
	Require(Area.right == Info.rcWork.right && Area.bottom == Info.rcWork.bottom && GetWindowRect(Button, &B));
	POINT Hit{ (B.left + B.right) / 2, (B.top + B.bottom) / 2 };
	MapWindowPoints(nullptr, Popup, &Hit, 1);
	Require(ChildWindowFromPointEx(Popup, Hit, CWP_ALL) == Button);
	N.ShowAtPos({ Info.rcWork.left, Info.rcWork.top });
	Require(Access::Popup(N) == Popup && GetWindowRect(Popup, &Area));
	Require(Area.left == Info.rcWork.left && Area.top == Info.rcWork.top);
	auto Assets = ImageFixture::Collection();
	Require(Throws<std::invalid_argument>(
		[&]
		{
			N.SetIcon(Assets);
		}));
	N.Icon = TImageCollection(std::array{ Assets.GetAsset(0) });
	N.Color = TRgbColor{ 120, 180, 225 };
	N.TitleFont = TExplicitFont{ L"Segoe UI", 768, 550, false, false, false };
	N.TextFont = TExplicitFont{ L"Segoe UI", 640, 400, false, false, false };
	N.Text = L"Wrap these words over several lines when the monitor work area is narrow. Repeat these words to "
			 L"exercise clipping and wrapping.";
	Require(Access::Popup(N) == Popup && GetWindowRect(Popup, &Area));
	TPaintedMemoryDc Drawn(Area.right - Area.left, Area.bottom - Area.top), Blank(Area.right - Area.left, Area.bottom - Area.top);
	Drawn.Fill(RGB(222, 11, 177));
	Blank.Fill(RGB(222, 11, 177));
	SendMessageW(Popup, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Drawn.Get()), PRF_CLIENT);
	Require(!Drawn.Equals(Blank));
	for (const int Scale : { 1, 2 })
	{
		const auto W = RECT{ -320 * Scale, -100 * Scale, -120 * Scale, 240 * Scale };
		const TDpi Dpi(96 * Scale);
		const auto L = Access::Measure(N, W, Dpi, TPixelPoint{ INT_MAX, INT_MAX });
		Require(L.Window.right == W.right && L.Window.bottom == W.bottom && L.Window.left >= W.left && L.Window.top >= W.top);
		Require(L.Close.right - L.Close.left == 60 * Scale && L.Close.bottom - L.Close.top == 24 * Scale);
		Require(L.Title.right <= L.Close.left && L.Icon.right <= L.Text.left && L.Title.bottom <= L.Text.top);
		Require(L.Text.bottom - L.Text.top > 24 * Scale && L.Text.right <= L.Window.right - L.Window.left);
		const RECT Tiny{ 0, 0, 27 * Scale, 17 * Scale };
		const auto Clipped = Access::Measure(N, Tiny, Dpi, TPixelPoint{ -200, -200 });
		Require(
			EqualRect(&Clipped.Window, &Tiny) && Clipped.Close.left >= 0 && Clipped.Close.right <= Tiny.right && Clipped.Close.bottom <= Tiny.bottom);
	}
	SendMessageW(Popup, WM_CLOSE, 0, 0);
	Require(!N.Visible && !Access::Popup(N));
	N.Show();
	Require(N.Visible && Access::Popup(N));
	unsigned Closed = 0;
	N.GetOnClose().BindRuntime(*Form,
		[&](TComponent& Sender)
		{
			Require(&Sender == &N && !N.Visible && !Access::Popup(N));
			++Closed;
			N.Show();
		});
	N.Hide();
	Require(!N.Visible && !Access::Popup(N) && Closed == 0);
	N.Show();
	Access::HiddenOwner(N, nullptr);
	Require(N.Visible && !Access::Popup(N) && Closed == 0);
	Access::HiddenOwner(N, Owner);
	Require(Access::Popup(N));
	SendMessageW(Owner, WM_SHOWWINDOW, FALSE, 0);
	Require(N.Visible && !Access::Popup(N) && Closed == 0);
	N.Show();
	auto Detached = Form->Extract(N);
	Require(N.Visible && !Access::Popup(N));
	Form->Adopt(std::move(Detached));
	const auto Before = Access::Popup(N);
	Require(Before);
	const auto CloseButton = GetDlgItem(Before, 1);
	{
		TAccessibilityEventClient Client(CloseButton, false, nullptr, {}, {}, TAccessibilityEventClient::TFocusPolicy::Preserve);
		Require(SUCCEEDED(Client.Code));
		Client.InvokeRoot();
		Require(SUCCEEDED(Client.Code));
		Client.Wait(
			[&](const auto&)
			{
				return Closed == 1;
			});
	}
	const auto Reopened = Access::Popup(N);
	Require(Reopened && N.Visible && Closed == 1);
	SendMessageW(Reopened, WM_COMMAND, MAKEWPARAM(1, BN_CLICKED), reinterpret_cast<LPARAM>(CloseButton));
	Require(Closed == 1 && Access::Popup(N) == Reopened && GetFocus() == Focus);
	N.GetOnClose().BindRuntime(*Form,
		[&](TComponent&)
		{
			++Closed;
			Form.reset();
		});
	SendMessageW(GetDlgItem(Reopened, 1), BM_CLICK, 0, 0);
	Require(!Form && Closed == 2 && !IsWindow(Reopened) && !App.GetLastException());
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	Root->Visible = false;
	auto& Remaining = Root->Create<TPopupNotifier>();
	Remaining.Show();
	auto& Events = Root->Create<TApplicationEvents>();
	HWND During = nullptr;
	Events.GetOnIdle().BindRuntime(Events,
		[&](TComponent&, bool&)
		{
			Access::HiddenOwner(Remaining, Root->GetHandle());
			During = Access::Popup(Remaining);
			PostQuitMessage(12);
		});
	Require(App.Run(*Root) == 12 && During && !IsWindow(During) && !Access::Popup(Remaining) && Remaining.Visible);
}

void PopupNotifierDocument()
{
	using Access = Detail::TPopupNotifierTestAccess;
	TUiContext Ui;
	const auto Components = GetBuiltinFormComponents();
	const auto& Catalog = Components->GetCatalog();
	TFormDocument D;
	auto& Data = D.GetData();
	TFormNode Root, Notifier;
	Root.Id = "00000000000000000000000000000001";
	Root.Class = "TForm";
	Root.Name = "StatusForm";
	Root.HasParent = true;
	Root.Properties.emplace_back("Visible", false);
	Notifier.Id = "00000000000000000000000000000002";
	Notifier.Class = "TPopupNotifier";
	Notifier.Name = "Status";
	Data.Root = Root.Id;
	Root.Components.push_back(Notifier.Id);
	Data.ZOrder.emplace_back(Root.Id);
	Data.Nodes = { Root, Notifier };
	const auto Defaults = ReadForm(WriteForm(D, Catalog), Catalog);
	CHECK(Defaults.GetData().Nodes.back().Properties.size() == 7 && Defaults.GetData().Nodes.back().Events.empty());
	for (const auto Field : { "Title", "Text" })
	{
		auto Bad = D;
		Bad.GetData().Nodes.back().Properties.emplace_back(Field, std::string(1, char{}));
		CHECK(Throws<TFormError>(
			[&]
			{
				(void)NormalizeForm(Bad, Catalog);
			}));
	}
	auto Bad = D;
	Bad.GetData().Nodes.back().Properties.emplace_back("Icon", ImageFixture::Collection());
	CHECK(Throws<TFormError>(
		[&]
		{
			(void)NormalizeForm(Bad, Catalog);
		}));
	const TImageCollection Icon(std::array{ ImageFixture::VariantCollection().GetAsset(0) });
	const TFontValue Font = TExplicitFont{ L"Segoe UI", 704, 550, false, true, false };
	auto& P = Data.Nodes.back().Properties;
	P.emplace_back("Title", std::string("Heading"));
	P.emplace_back("Text", std::string("Message"));
	P.emplace_back("Icon", Icon);
	P.emplace_back("Color", TColorValue{ TSystemColor::ControlFace });
	P.emplace_back("TitleFont", Font);
	P.emplace_back("TextFont", TFontValue{ TParentFont{} });
	P.emplace_back("Visible", true);
	const auto Bytes = WriteForm(D, Catalog);
	for (auto Mode : { TConstructionMode::Design(), TConstructionMode::Runtime() })
	{
		TFormLoadOptions Options;
		Options.Components = Components;
		Options.Mode = Mode;
		auto Loaded = LoadForm(Ui, Bytes, Options);
		auto N = Loaded.GetReference<TPopupNotifier>(Notifier.Id);
		CHECK(N && N.Get()->Visible && N.Get()->Title == L"Heading" && N.Get()->Text == L"Message" && N.Get()->Icon == Icon);
		CHECK(N.Get()->Color == TColorValue{ TSystemColor::ControlFace } && N.Get()->TitleFont == Font &&
			N.Get()->TextFont == TFontValue{ TParentFont{} });
		CHECK(!Access::Popup(*N.Get()));
		Loaded.GetRoot().Realize();
		CHECK(!Access::Popup(*N.Get()));
		Access::HiddenOwner(*N.Get(), Loaded.GetRoot().GetHandle());
		CHECK(bool(Access::Popup(*N.Get())) == (Mode.GetCreationMode() == TCreationMode::Runtime));
		CHECK(WriteForm(Loaded.GetSource(), Catalog) == Bytes);
		if (Mode.GetCreationMode() == TCreationMode::Runtime)
			CHECK(WriteForm(CaptureForm(Loaded).GetDocument(), Catalog) == Bytes);
	}
}
