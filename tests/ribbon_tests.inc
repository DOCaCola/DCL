void RibbonOverflow()
{
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	const auto Resize = [&](int Width)
	{
		Form.SetGeometry(TFormGeometry{ { 0, 0 }, { Width, 320 } });
	};
	Resize(640);
	auto& Manager = Form.Create<TActionManager>();
	auto& Bar = Manager.AddActionBar();
	auto& Action = Manager.Add();
	int Count = 0;
	Action.GetOnExecute().BindRuntime(Form,
		[&](TComponent&)
		{
			++Count;
		});
	auto& Command = Bar.AddItem();
	Command.Action = TComponentRef<TAction>(Action);
	Command.KeyTip = L"G";
	auto& Ribbon = Form.Create<TRibbon>();
	Ribbon.Parent = &Form;
	auto& Page = Ribbon.AddPage(L"Home");
	Page.KeyTip = L"H";
	auto& Second = Ribbon.AddPage(L"Edit");
	Second.KeyTip = L"E";
	auto& SecondGroup = Second.AddGroup(L"Second");
	auto& First = Page.AddGroup(L"First");
	First.KeyTip = L"F";
	auto& Group = Page.AddGroup(L"Tools");
	Group.KeyTip = L"T";
	Group.ActionBar = TComponentRef<TActionBarItem>(Bar);
	auto& Zoom = Form.Create<TRibbonComboBox>();
	Zoom.Parent = &Group;
	Zoom.SetStyle(TComboBoxStyle::DropDown);
	auto& Editor = Bar.AddItem();
	Editor.KeyTip = L"Z";
	Editor.Control = TComponentRef<TWinControl>(Zoom);
	auto& Other = Form.Create<TButton>();
	Other.Parent = &Form;
	Other.SetAlign(TAlign::Bottom);
	Form.Show();
	auto W = Form.GetHandle();
	SetFocus(Other.GetHandle());
	const auto Keys = [&](std::wstring_view Input)
	{
		NativeSendMessage(W, WM_KEYDOWN, VK_F10, 0);
		for (auto Key : Input)
			NativeSendMessage(W, WM_CHAR, Key, 0);
	};
	const auto Escape = [&]
	{
		CHECK(PostMessageW(GetFocus(), WM_KEYDOWN, VK_ESCAPE, 0));
		Lease.App().ProcessMessages();
	};
	const auto Original = Group.GetGeometry();
	const auto FullHeight = Ribbon.GetNativeBounds()->Height;
	CHECK(!First.Collapsed && !Group.Collapsed);
	Resize(260);
	Lease.App().ProcessMessages();
	CHECK(!First.Collapsed && Group.Collapsed && !Group.DroppedDown);
	CHECK(!IsWindowVisible(Zoom.GetHandle()));
	auto Peer = Detail::TAccessibilityAccess::Create(Group);
	CHECK(Peer->Read(0).Expand == TAccessibleExpandState::Collapsed && Peer->Children(0).empty());
	Keys(L"htz");
	CHECK(Group.DroppedDown && IsWindowVisible(Zoom.GetHandle()));
	CHECK(GetFocus() == Zoom.GetHandle() || IsChild(Zoom.GetHandle(), GetFocus()));
	COMBOBOXINFO Info{ sizeof(Info) };
	CHECK(GetComboBoxInfo(Zoom.GetHandle(), &Info));
	NativeSendMessage(Info.hwndItem, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"draft"));
	CHECK(Peer->Read(0).Expand == TAccessibleExpandState::Expanded && !Peer->Children(0).empty());
	Escape();
	CHECK(!Group.DroppedDown && GetFocus() == Other.GetHandle());
	auto Raw = NativeAccessibleRaw(Group);
	Microsoft::WRL::ComPtr<IUnknown> Pattern;
	Microsoft::WRL::ComPtr<IExpandCollapseProvider> Provider;
	CHECK(Raw->GetPatternProvider(UIA_ExpandCollapsePatternId, &Pattern) == S_OK && Pattern && SUCCEEDED(Pattern.As(&Provider)));
	CHECK(Provider->Expand() == S_OK);
	Lease.App().ProcessMessages();
	CHECK(Group.DroppedDown);
	CHECK(Zoom.GetEditText() == L"draft");
	CHECK(Provider->Collapse() == S_OK);
	Lease.App().ProcessMessages();
	CHECK(!Group.DroppedDown);
	Keys(L"htg");
	CHECK(Count == 1 && !Group.DroppedDown);
	Ribbon.Minimized = true;
	Keys(L"h");
	CHECK(Ribbon.GetPagePopupVisible() && Group.Collapsed);
	const auto Button = Group.GetHandle();
	NativeSendMessage(Button, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(4, 4));
	NativeSendMessage(Button, WM_LBUTTONUP, 0, MAKELPARAM(4, 4));
	CHECK(Group.DroppedDown && IsWindowVisible(Zoom.GetHandle()));
	Escape();
	CHECK(!Group.DroppedDown && Ribbon.GetPagePopupVisible());
	Escape();
	CHECK(!Ribbon.GetPagePopupVisible());
	Keys(L"h");
	NativeSendMessage(Button, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(4, 4));
	NativeSendMessage(Button, WM_LBUTTONUP, 0, MAKELPARAM(4, 4));
	CHECK(Group.DroppedDown && Ribbon.GetPagePopupVisible());
	SendMessageW(GetParent(Button), WM_CLOSE, 0, 0);
	CHECK(!Group.DroppedDown && IsWindow(Button) && GetParent(Button) == Page.GetHandle() && Ribbon.GetPagePopupVisible());
	SendMessageW(GetParent(Page.GetHandle()), WM_CLOSE, 0, 0);
	CHECK(!Ribbon.GetPagePopupVisible() && IsWindow(Page.GetHandle()) && GetParent(Page.GetHandle()) == Ribbon.GetHandle());
	Ribbon.Minimized = false;

	Resize(640);
	CHECK(!First.Collapsed && !Group.Collapsed && Group.GetGeometry() == Original);
	CHECK(IsWindowVisible(Zoom.GetHandle()));
	Ribbon.Minimized = true;
	CHECK(Ribbon.GetNativeBounds()->Height < FullHeight && !IsWindowVisible(Page.GetHandle()));
	Keys(L"h");
	CHECK(Ribbon.GetPagePopupVisible() && IsWindowVisible(Zoom.GetHandle()));
	Escape();
	CHECK(!Ribbon.GetPagePopupVisible() && !IsWindowVisible(Page.GetHandle()));
	const auto Point = MAKELPARAM(10, Ribbon.GetNativeBounds()->Height - 6);
	NativeSendMessage(Ribbon.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, Point);
	NativeSendMessage(Ribbon.GetHandle(), WM_LBUTTONUP, 0, Point);
	CHECK(Ribbon.GetPagePopupVisible());
	PostMessageW(Other.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, 0);
	PostMessageW(Other.GetHandle(), WM_LBUTTONUP, 0, 0);
	Lease.App().ProcessMessages();
	CHECK(!Ribbon.GetPagePopupVisible());
	Ribbon.Minimized = false;
	CHECK(Ribbon.GetNativeBounds()->Height == FullHeight && IsWindowVisible(Zoom.GetHandle()));
	Ribbon.Minimized = true;
	CHECK(!Second.HandleAllocated());
	Keys(L"e");
	CHECK(Ribbon.GetActivePage().Get() == &Second && Ribbon.GetPagePopupVisible() && IsWindowVisible(SecondGroup.GetHandle()));
	RECT Height{};
	GetClientRect(SecondGroup.GetHandle(), &Height);
	CHECK(Height.bottom > 0);
	Resize(480);
	CHECK(!Ribbon.GetPagePopupVisible());
	auto& Document = Form.Create<TTextEdit>();
	Document.Parent = &Form;
	Document.SetAlign(TAlign::Client);
	SetFocus(Document.GetHandle());
	CHECK(GetFocus() == Document.GetHandle());
	NativeSendMessage(Ribbon.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, Point);
	NativeSendMessage(Ribbon.GetHandle(), WM_LBUTTONUP, 0, Point);
	CHECK(Ribbon.GetPagePopupVisible() && Ribbon.GetActivePage().Get() == &Page);
	Escape();
	CHECK(!Ribbon.GetPagePopupVisible());
	CHECK(GetFocus() == Document.GetHandle());
	NativeSendMessage(Ribbon.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, Point);
	NativeSendMessage(Ribbon.GetHandle(), WM_LBUTTONUP, 0, Point);
	CHECK(Ribbon.GetPagePopupVisible());
	SetFocus(Zoom.GetHandle());
	CHECK(GetFocus() == Zoom.GetHandle() || IsChild(Zoom.GetHandle(), GetFocus()));
	Escape();
	CHECK(!Ribbon.GetPagePopupVisible() && GetFocus() == Document.GetHandle());
	Ribbon.SetActivePage(TComponentRef<TTabSheet>(Second));
	Ribbon.Minimized = false;
	CHECK(IsWindowVisible(SecondGroup.GetHandle()));
}

void Ribbon()
{
	RibbonOverflow();
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	auto& Manager = Form.Create<TActionManager>();
	auto& Bar = Manager.AddActionBar();
	auto& RunAction = Manager.Add();
	int Executions = 0;
	RunAction.GetOnExecute().BindRuntime(Form,
		[&](TComponent&)
		{
			++Executions;
		});
	auto& Item = Bar.AddItem();
	Item.Action = TComponentRef<TAction>(RunAction);
	Item.KeyTip = L"GO";
	auto& Next = Bar.AddItem();
	Next.Caption = L"Other";
	auto& Ribbon = Form.Create<TRibbon>();
	Ribbon.Parent = &Form;
	auto& Home = Ribbon.AddPage(L"Home");
	auto& Edit = Ribbon.AddPage(L"Edit");
	Edit.KeyTip = L"E";
	auto& Group = Edit.AddGroup(L"Commands");
	Group.ActionBar = TComponentRef<TActionBarItem>(Bar);
	Group.KeyTip = L"C";
	auto& Zoom = Form.Create<TRibbonComboBox>();
	Zoom.Parent = &Group;
	auto& ZoomItem = Bar.AddItem();
	ZoomItem.Caption = L"Zoom";
	ZoomItem.Control = TComponentRef<TWinControl>(Zoom);
	auto& MenuItems = Manager.AddActionBar();
	auto& File = MenuItems.AddItem();
	File.Caption = L"File";
	File.KeyTip = L"F";
	auto& AppMenu = Form.Create<TRibbonApplicationMenuBar>();
	AppMenu.ActionBar = TComponentRef<TActionBarItem>(MenuItems);
	AppMenu.Parent = &Ribbon;
	auto& QuickItems = Manager.AddActionBar();
	auto& Save = QuickItems.AddItem();
	Save.Action = TComponentRef<TAction>(RunAction);
	Save.KeyTip = L"1";
	auto& Quick = Form.Create<TRibbonQuickAccessToolbar>();
	Quick.ActionBar = TComponentRef<TActionBarItem>(QuickItems);
	Quick.Parent = &Ribbon;
	auto& Plain = Form.Create<TButton>();
	Plain.Parent = &Form;
	Form.Realize();
	CHECK(Ribbon.GetActivePage().Get() == &Home);
	const auto MenuBounds = *AppMenu.GetNativeBounds();
	const auto QuickBounds = *Quick.GetNativeBounds();
	CHECK(MenuBounds.Top == QuickBounds.Top && MenuBounds.Left + MenuBounds.Width == QuickBounds.Left);
	CHECK(Home.GetNativeBounds()->Top >= QuickBounds.Top + QuickBounds.Height);
	CHECK(!Edit.HandleAllocated() && !Zoom.HandleAllocated());
	const auto W = Form.GetHandle();
	NativeSendMessage(W, WM_KEYDOWN, VK_F10, 0);
	CHECK(Ribbon.GetKeyTipsVisible());
	NativeSendMessage(W, WM_CHAR, L'e', 0);
	CHECK(Ribbon.GetActivePage().Get() == &Edit);
	const auto ZoomCell = Group.GetItemRect(ZoomItem);
	const auto ZoomBounds = *Zoom.GetNativeBounds();
	CHECK(ZoomBounds.Left > ZoomCell.left && ZoomBounds.Left + ZoomBounds.Width < ZoomCell.right);
	CHECK(ZoomBounds.Top >= ZoomCell.top && ZoomBounds.Top + ZoomBounds.Height <= ZoomCell.bottom);
	NativeSendMessage(W, WM_CHAR, L'c', 0);
	NativeSendMessage(W, WM_CHAR, L'g', 0);
	NativeSendMessage(W, WM_CHAR, L'o', 0);
	CHECK(Executions == 1 && !Ribbon.GetKeyTipsVisible());
	CHECK(TRibbonComboBox::StaticClass().FindEvent("OnDropDown") && TRibbonComboBox::StaticClass().FindEvent("OnCloseUp"));
	int Opens = 0, Closes = 0;
	Zoom.GetOnDropDown().BindRuntime(Form,
		[&](TComponent&)
		{
			++Opens;
		});
	Zoom.GetOnCloseUp().BindRuntime(Form,
		[&](TComponent&, bool Accepted)
		{
			if (!Accepted)
				++Closes;
		});
	Zoom.SetDroppedDown(true);
	Zoom.SetDroppedDown(false);
	CHECK(Opens == 1 && Closes == 1);
	auto R = Group.GetItemRect(Item);
	CHECK(R.right > R.left && R.bottom <= Group.GetItemRect(Next).top);
	Group.Rows = 1;
	CHECK(Group.GetItemRect(Next).left >= Group.GetItemRect(Item).right);
	Group.DialogAction = TComponentRef<TAction>(RunAction);
	NativeSendMessage(W, WM_SYSKEYUP, VK_MENU, 0);
	NativeSendMessage(W, WM_CHAR, L'e', 0);
	NativeSendMessage(W, WM_CHAR, L'c', 0);
	CHECK(Executions == 2);
	NativeSendMessage(W, WM_KEYDOWN, VK_F10, 0);
	NativeSendMessage(W, WM_KEYDOWN, VK_RIGHT, 0);
	NativeSendMessage(W, WM_KEYDOWN, VK_RIGHT, 0);
	NativeSendMessage(W, WM_KEYDOWN, VK_RETURN, 0);
	NativeSendMessage(W, WM_CHAR, L'g', 0);
	NativeSendMessage(W, WM_CHAR, L'o', 0);
	CHECK(Executions == 3 && !Ribbon.GetKeyTipsVisible());
	NativeSendMessage(W, WM_KEYDOWN, VK_F10, 0);
	NativeSendMessage(W, WM_CHAR, L'1', 0);
	CHECK(Executions == 4 && !Ribbon.GetKeyTipsVisible());
	Next.AddItem().Caption = L"List command";
	Item.AddItem().Caption = L"Split command";
	Form.Show(SW_SHOWNOACTIVATE);
	for (auto* Heading : { &Next, &Item })
	{
		const auto Bounds = Group.GetItemRect(*Heading);
		const auto Point = MAKELPARAM(Bounds.right - 2, (Bounds.top + Bounds.bottom) / 2);
		TActionPopupInput Input(W,
			[&]() -> TActionClients&
			{
				return *Heading;
			});
		Input.CloseFromInspection = true;
		Input.Inspect = [&](TActionClients&)
		{
			PostMessageW(Group.GetHandle(), WM_LBUTTONUP, 0, Point);
			PostMessageW(Group.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, Point);
			PostMessageW(Group.GetHandle(), WM_LBUTTONUP, 0, Point);
			PostMessageW(W, WM_CANCELMODE, 0, 0);
		};
		NativeSendMessage(Group.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, Point);
		Input.Check();
		MSG Pending{};
		CHECK(Input.Opened == 1 && Input.Destroyed == 1 && Input.PopupCreations == 1);
		CHECK(PeekMessageW(&Pending, W, WM_CANCELMODE, WM_CANCELMODE, PM_REMOVE));
		CHECK(Executions == 4);
	}
	const auto CommandBounds = Group.GetItemRect(Item);
	const auto CommandPoint = MAKELPARAM(CommandBounds.left + 2, (CommandBounds.top + CommandBounds.bottom) / 2);
	NativeSendMessage(Group.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, CommandPoint);
	NativeSendMessage(Group.GetHandle(), WM_LBUTTONUP, 0, CommandPoint);
	CHECK(Executions == 5);
	auto& Tips = Form.Create<TScreenTipsManager>();
	Tips.Footer = L"Press F1 for help.";
	auto& Tip = Tips.AddScreenTip();
	Tip.Action = TComponentRef<TAction>(RunAction);
	Tip.Header = L"Run";
	Tip.Description = L"Runs the job.";
	Ribbon.ScreenTipsManager = TComponentRef<TScreenTipsManager>(Tips);
	std::wstring Shown;
	Lease.App().GetOnShowHint().BindRuntime(Form,
		[&](TComponent&, std::wstring& Text, bool& Allow)
		{
			Shown = Text;
			Allow = false;
		});
	const auto Hover = [&](TWinControl& Target, LPARAM Point)
	{
		Shown.clear();
		Target.ShowHint = true;
		NativeSendMessage(Target.GetHandle(), WM_MOUSEMOVE, 0, Point);
		NativeSendMessage(Target.GetHandle(), WM_MOUSEHOVER, 0, Point);
		NativeSendMessage(Target.GetHandle(), WM_MOUSELEAVE, 0, 0);
	};
	const auto SaveCell = Quick.GetItemRect(Save);
	Hover(Quick, MAKELPARAM((SaveCell.left + SaveCell.right) / 2, (SaveCell.top + SaveCell.bottom) / 2));
	CHECK(Shown == L"Runs the job.\r\n\r\nPress F1 for help.");
	auto& Popup = Form.Create<TScreenTipsPopup>();
	Popup.Associate = TComponentRef<TControl>(Plain);
	Popup.ScreenTip = TComponentRef<TScreenTipItem>(Tip);
	Hover(Plain, MAKELPARAM(2, 2));
	CHECK(Shown == L"Runs the job.\r\n\r\nPress F1 for help.");
	const auto Pump = [&]
	{
		MSG Pending{};
		while (PeekMessageW(&Pending, W, 0, 0, PM_REMOVE))
			DispatchMessageW(&Pending);
	};
	const auto ClientTop = [&]
	{
		RECT Window{};
		GetWindowRect(W, &Window);
		POINT Origin{ 0, 0 };
		ClientToScreen(W, &Origin);
		return Origin.y - Window.top;
	};
	Pump();
	CHECK(Ribbon.UseCustomFrame && ClientTop() == 0);
	const auto CaptionBar = *Quick.GetNativeBounds();
	const auto OriginalMode = Lease.App().GetColorMode();
	const std::wstring OriginalTitle(Form.GetCaption());
	for (auto Mode : { TColorMode::Light, TColorMode::Dark })
	{
		Lease.App().SetColorMode(Mode);
		Pump();
		RECT Client{};
		GetClientRect(Ribbon.GetHandle(), &Client);
		TPaintedMemoryDc Empty(Client.right, Client.bottom), Titled(Client.right, Client.bottom);
		Form.Caption = L"";
		NativeSendMessage(Ribbon.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Empty.Get()), PRF_CLIENT);
		Form.Caption = L"Document title";
		NativeSendMessage(Ribbon.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Titled.Get()), PRF_CLIENT);
		bool CaptionVisible = false;
		for (int Y = CaptionBar.Top; Y < CaptionBar.Top + CaptionBar.Height && !CaptionVisible; ++Y)
			for (int X = CaptionBar.Left + CaptionBar.Width; X < Client.right; ++X)
				if (Empty.Pixel(X, Y) != Titled.Pixel(X, Y))
				{
					CaptionVisible = true;
					break;
				}
		if (Mode == TColorMode::Light)
			CHECK(CaptionVisible && Mode == TColorMode::Light);
		else
			CHECK(CaptionVisible && Mode == TColorMode::Dark);
	}
	Lease.App().SetColorMode(OriginalMode);
	Form.Caption = OriginalTitle;

	RECT FirstTab{};
	CHECK(TabCtrl_GetItemRect(Ribbon.GetHandle(), 0, &FirstTab) && FirstTab.top >= CaptionBar.Top + CaptionBar.Height);
	POINT Free{ CaptionBar.Left + CaptionBar.Width + 8, CaptionBar.Top + CaptionBar.Height / 2 };
	ClientToScreen(Ribbon.GetHandle(), &Free);
	CHECK(NativeSendMessage(Ribbon.GetHandle(), WM_NCHITTEST, 0, MAKELPARAM(Free.x, Free.y)) == HTTRANSPARENT);
	CHECK(NativeSendMessage(W, WM_NCHITTEST, 0, MAKELPARAM(Free.x, Free.y)) == HTCAPTION);
	RECT Window{};
	GetWindowRect(W, &Window);
	CHECK(NativeSendMessage(W, WM_NCHITTEST, 0, MAKELPARAM(Free.x, Window.top + 1)) == HTTOP);
	CHECK(NativeSendMessage(Quick.GetHandle(), WM_NCHITTEST, 0, MAKELPARAM(Free.x - 16, Free.y)) == HTCLIENT);
	NativeSendMessage(
		Ribbon.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM((FirstTab.left + FirstTab.right) / 2, (FirstTab.top + FirstTab.bottom) / 2));
	CHECK(Ribbon.GetActivePage().Get() == &Home);
	Form.ShowTitleBar = false;
	CHECK(ClientTop() > 0 && Quick.GetNativeBounds()->Top == 0);
	Form.ShowTitleBar = true;
	CHECK(ClientTop() == 0 && *Quick.GetNativeBounds() == CaptionBar);
	Ribbon.UseCustomFrame = false;
	Pump();
	CHECK(ClientTop() > 0 && Quick.GetNativeBounds()->Top == 0);
	auto& Menu = Form.Create<TMainMenu>();
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Form.SetMainMenu(TComponentRef<TMainMenu>(Menu));
		}));
	auto& BarMenu = Form.Create<TActionMainMenuBar>();
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			BarMenu.Parent = &Form;
		}));
}
