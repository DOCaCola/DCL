void FormLifecycle(TUiContext& Ui)
{
	auto Owner = MakeComponent<TForm>(TConstructionContext(Ui));
	Owner->Show();
	std::string Events;
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	const auto Bind = [&](TEvent<>& Event, char Token)
	{
		Event.BindRuntime(*Form,
			[&, Token](TComponent& Sender)
			{
				CHECK(&Sender == Form.get() && Sender.IsApplicationReady() && IsWindow(Form->GetHandle()));
				Events += Token;
				if (Token == 'S' || Token == 'H')
					CHECK(Form->GetVisible() == (Token == 'S'));
			});
	};
	Bind(Form->GetOnShow(), 'S');
	Bind(Form->GetOnShown(), 'F');
	Bind(Form->GetOnActivate(), 'A');
	Bind(Form->GetOnDeactivate(), 'D');
	Bind(Form->GetOnHide(), 'H');
	Bind(Form->GetOnClose(), 'C');
	Form->Show(SW_HIDE);
	CHECK(Events.empty());
	Form->Show(SW_SHOWNOACTIVATE);
	CHECK(Events == "SF");
	Form->Show(SW_SHOWNOACTIVATE);
	CHECK(Events == "SF");
	Form->Visible = false;
	Form->Visible = false;
	CHECK(Events == "SFH");
	Events.clear();
	Form->Show();
	Form->Show();
	CHECK(Events == "SA");
	Form->RecreateHandle();
	CHECK(Events == "SA" && IsWindowVisible(Form->GetHandle()));
	SetActiveWindow(Owner->GetHandle());
	CHECK(GetActiveWindow() == Owner->GetHandle() && Events == "SAD");
	SetActiveWindow(Form->GetHandle());
	CHECK(Events == "SADA");
	Form->GetOnCloseQuery().BindRuntime(*Form,
		[](TComponent&, bool& Allow)
		{
			Allow = false;
		});
	Form->Close();
	CHECK(Form->HandleAllocated() && Events == "SADA");
	Form->GetOnCloseQuery().Clear();
	Form->Close();
	CHECK(!Form->HandleAllocated() && Events == "SADACDH");
	Events.clear();
	CHECK(Ui.GetDispatcher().Queue(
		[&]
		{
			Form->FinishModal(TModalResult::Accepted);
		}));
	CHECK(Form->ShowModal(*Owner) == TModalResult::Accepted);
	CHECK(!Form->HandleAllocated() && Events == "SACDH");
	CHECK(GetActiveWindow() == Owner->GetHandle());
	Events.clear();
	Form->Show(SW_HIDE);
	Form->Visible = true;
	CHECK(Events == "SA");
	Form->Visible = false;
	CHECK(Events == "SADH");
	Events.clear();
	Form->GetOnShow().BindRuntime(*Form,
		[&](TComponent& Sender)
		{
			Events += 'S';
			static_cast<TForm&>(Sender).Close();
		});
	Form->Show(SW_SHOWNOACTIVATE);
	CHECK(!Form->HandleAllocated() && Events == "SCH");
	Events.clear();
	Form->Show(SW_HIDE);
	Form->Visible = true;
	CHECK(!Form->HandleAllocated() && !Form->Visible && Events == "SCH");
}

void FormActiveControl(TUiContext& Ui)
{
	auto Other = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& Foreign = Other->Create<TButton>();
	Foreign.Parent = Other.get();
	Other->Show();
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& First = Form->Create<TButton>();
	First.Parent = Form.get();
	auto& Panel = Form->Create<TPanel>();
	Panel.Parent = Form.get();
	auto& Second = Form->Create<TTextEdit>();
	Second.Parent = &Panel;
	Second.TabStop = false;
	const TComponentRef<TWinControl> Target(Second);
	Form->ActiveControl = Target;
	CHECK(Form->GetActiveControl().Get() == &Second);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Form->ActiveControl = TComponentRef<TWinControl>(Foreign);
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Form->ActiveControl = TComponentRef<TWinControl>(Panel);
		}));
	Form->Show(SW_SHOWNOACTIVATE);
	CHECK(GetFocus() == Foreign.GetHandle());
	SetActiveWindow(Form->GetHandle());
	CHECK(GetFocus() == Second.GetHandle() && Form->GetActiveControl().Get() == &Second);
	SetFocus(First.GetHandle());
	CHECK(Form->GetActiveControl().Get() == &First && Form->GetConfiguredActiveControl().Get() == &Second);
	SetActiveWindow(Other->GetHandle());
	CHECK(!Form->GetActiveControl() && Other->GetActiveControl().Get() == &Foreign);
	SetActiveWindow(Form->GetHandle());
	CHECK(GetFocus() == First.GetHandle());
	Form->ActiveControl = Target;
	CHECK(GetFocus() == Second.GetHandle() && Form->GetActiveControl().Get() == &Second);
	Form->ActiveControl = TComponentRef<TWinControl>(First);
	Panel.Enabled = false;
	CHECK(Throws<std::invalid_argument>(
			  [&]
			  {
				  Form->ActiveControl = Target;
			  }) &&
		GetFocus() == First.GetHandle());
	for (const bool Hidden : { true, false })
	{
		auto F = MakeComponent<TForm>(TConstructionContext(Ui));
		auto& Fallback = F->Create<TButton>();
		Fallback.Parent = F.get();
		auto& Group = F->Create<TPanel>();
		Group.Parent = F.get();
		auto& Edit = F->Create<TTextEdit>();
		Edit.Parent = &Group;
		F->ActiveControl = TComponentRef<TWinControl>(Edit);
		if (Hidden)
			Group.Visible = false;
		else
			Group.Enabled = false;
		F->Show();
		CHECK(GetFocus() == Fallback.GetHandle() && F->GetActiveControl().Get() == &Fallback);
		Group.Visible = true;
		Group.Enabled = true;
		SetActiveWindow(Other->GetHandle());
		SetActiveWindow(F->GetHandle());
		CHECK(GetFocus() == Fallback.GetHandle());
	}
}

int FormWindowTypes()
{
	TUiContext Ui;
	TApplication App(Ui);
	FormLifecycle(Ui);
	FormActiveControl(Ui);
	{
		auto Other = MakeComponent<TForm>(TConstructionContext(Ui));
		Other->Show();
		auto Live = MakeComponent<TForm>(TConstructionContext(Ui));
		Live->Show();
		CHECK(GetActiveWindow() == Live->GetHandle());
		Live->SetWindowState(TWindowState::Minimized);
		CHECK(IsIconic(Live->GetHandle()) && GetActiveWindow() == Other->GetHandle());

		auto InitiallyMinimized = MakeComponent<TForm>(TConstructionContext(Ui));
		InitiallyMinimized->SetWindowState(TWindowState::Minimized);
		InitiallyMinimized->Show();
		CHECK(IsIconic(InitiallyMinimized->GetHandle()) && GetActiveWindow() == Other->GetHandle());
	}
	auto Frame = MakeComponent<TForm>(TConstructionContext(Ui));
	Frame->FormStyle = TFormStyle::MDIForm;
	auto& Band = Frame->Create<TPanel>();
	Band.SetGeometry(TChildGeometry{ { 0, 0 }, 200, 40 });
	Band.Align = TAlign::Top;
	Band.Parent = Frame.get();
	auto& Menu = Frame->Create<TMainMenu>();
	auto& File = Menu.AddItem(TMenuItemKind::Submenu);
	File.Caption = L"Frame file";
	File.GroupIndex = 1;
	File.AddItem(TMenuItemKind::Command).Caption = L"Open";
	auto& Windows = Menu.AddItem(TMenuItemKind::Submenu);
	Windows.Caption = L"&Window";
	Windows.GroupIndex = 5;
	auto& Cascade = Windows.AddItem(TMenuItemKind::Command);
	Cascade.Caption = L"Cascade";
	Cascade.GetOnClick().BindRuntime(*Frame,
		[&](TComponent&)
		{
			Frame->Cascade();
		});
	Frame->SetMainMenu(TComponentRef<TMainMenu>(Menu));
	Frame->SetWindowMenu(TComponentRef<TMenuItem>(Windows));
	Frame->Show();
	HWND Client = FindWindowExW(Frame->GetHandle(), nullptr, L"MDICLIENT", nullptr);
	CHECK(Client);
	RECT BandRect{}, ClientRect{};
	GetWindowRect(Band.GetHandle(), &BandRect);
	GetWindowRect(Client, &ClientRect);
	CHECK(ClientRect.top == BandRect.bottom);
	auto& A = Frame->Create<TForm>();
	A.Caption = L"First document";
	A.FormStyle = TFormStyle::MDIChild;
	auto& ChildMenu = A.Create<TMainMenu>();
	auto& FileB = ChildMenu.AddItem(TMenuItemKind::Submenu);
	FileB.Caption = L"Document file";
	FileB.GroupIndex = 1;
	int Invoked = 0;
	auto& Item = FileB.AddItem(TMenuItemKind::Command);
	Item.Caption = L"Save";
	Item.GetOnClick().BindRuntime(A,
		[&](TComponent&)
		{
			++Invoked;
		});
	A.SetMainMenu(TComponentRef<TMainMenu>(ChildMenu));
	A.Show();
	CHECK(GetMenuItemCount(GetMenu(Frame->GetHandle())) == 2);
	wchar_t Heading[64]{};
	GetMenuStringW(GetMenu(Frame->GetHandle()), 0, Heading, 64, MF_BYPOSITION);
	CHECK(std::wstring_view(Heading) == L"Document file");
	NativeSendMessage(Frame->GetHandle(), WM_MENUCOMMAND, 0, reinterpret_cast<LPARAM>(GetSubMenu(GetMenu(Frame->GetHandle()), 0)));
	CHECK(Invoked == 1);
	A.WindowState = TWindowState::Maximized;
	CHECK(IsZoomed(A.GetHandle()));
	const auto Merged = GetMenu(Frame->GetHandle());
	const auto WindowMenu = GetSubMenu(Merged, 2);
	CHECK(WindowMenu && GetMenuItemCount(WindowMenu) >= 1);
	NativeSendMessage(Frame->GetHandle(), WM_MENUCOMMAND, 0, reinterpret_cast<LPARAM>(WindowMenu));
	CHECK(!IsZoomed(A.GetHandle()));
	auto& B = Frame->Create<TForm>();
	B.Caption = L"Second document";
	B.FormStyle = TFormStyle::MDIChild;
	B.Show();
	CHECK(Frame->MDIChildCount == 2 && Frame->ActiveMDIChild.Get() == &B);
	CHECK(GetParent(B.GetHandle()) == Client && (GetWindowLongPtrW(B.GetHandle(), GWL_EXSTYLE) & WS_EX_MDICHILD));
	Frame->Previous();
	CHECK(Frame->ActiveMDIChild.Get() == &A);
	Frame->Next();
	CHECK(Frame->ActiveMDIChild.Get() == &B);
	Frame->RecreateHandle();
	Frame->Show();
	CHECK(Frame->MDIChildCount == 2 && Frame->ActiveMDIChild.Get() == &B);
	Frame->Cascade();
	Frame->TileMode = TTileMode::Vertical;
	Frame->Tile();
	Frame->ArrangeIcons();
	App.ColorMode = TColorMode::Dark;
	if (App.IsDarkModeEnabled())
	{
		CHECK(!IsZoomed(A.GetHandle()) && !IsIconic(A.GetHandle()));
		RECT Bounds{};
		GetWindowRect(A.GetHandle(), &Bounds);
		TPaintedMemoryDc Image(Bounds.right - Bounds.left, Bounds.bottom - Bounds.top);
		CHECK(PrintWindow(A.GetHandle(), Image.Get(), 0));
		TITLEBARINFOEX Title{ sizeof(Title) };
		NativeSendMessage(A.GetHandle(), WM_GETTITLEBARINFOEX, 0, reinterpret_cast<LPARAM>(&Title));
		CHECK(Image.Pixel((Title.rcTitleBar.left + Title.rcTitleBar.right) / 2 - Bounds.left, Title.rcTitleBar.top - Bounds.top + 2) ==
			SystemColor(COLOR_BTNFACE));
	}
	B.WindowState = TWindowState::Maximized;
	CHECK(IsZoomed(B.GetHandle()));
	if (App.IsDarkModeEnabled())
	{
		const HWND W = Frame->GetHandle();
		RECT Bounds{};
		GetWindowRect(W, &Bounds);
		TPaintedMemoryDc Image(Bounds.right - Bounds.left, Bounds.bottom - Bounds.top);
		CHECK(PrintWindow(W, Image.Get(), 0));
		const auto M = GetMenu(W);
		const auto Count = GetMenuItemCount(M);
		CHECK(Count >= 6);
		RECT TextItem{};
		CHECK(GetMenuItemRect(W, M, 1, &TextItem));
		CHECK(HiliteMenuItem(W, M, 1, MF_BYPOSITION | MF_HILITE));
		CHECK(PrintWindow(W, Image.Get(), 0));
		CHECK(Image.Pixel(TextItem.left - Bounds.left + 1, TextItem.top - Bounds.top + 1) == RGB(69, 69, 69));
		CHECK(HiliteMenuItem(W, M, 1, MF_BYPOSITION | MF_UNHILITE));
		for (int Position : { 0, Count - 3, Count - 2, Count - 1 })
		{
			RECT Button{};
			CHECK(GetMenuItemRect(W, M, Position, &Button));
			const auto Fill = Image.Pixel(Button.left - Bounds.left + 1, Button.top - Bounds.top + 1);
			CHECK(Fill == SystemColor(COLOR_BTNFACE));
		}
	}
	bool Permit = false;
	B.GetOnCloseQuery().BindRuntime(B,
		[&](TComponent&, bool& Allow)
		{
			Allow = Permit;
		});
	NativeSendMessage(B.GetHandle(), WM_CLOSE, 0, 0);
	CHECK(B.HandleAllocated());
	Permit = true;
	B.Close();
	CHECK(Frame->MDIChildCount == 1 && Frame->ActiveMDIChild.Get() == &A);
	App.ColorMode = TColorMode::Light;
	A.Close();
	CHECK(Frame->MDIChildCount == 0);
	Frame->Close();
	auto ActionFrame = MakeComponent<TForm>(TConstructionContext(Ui));
	ActionFrame->FormStyle = TFormStyle::MDIForm;
	auto& Manager = ActionFrame->Create<TActionManager>();
	auto& Source = Manager.AddActionBar();
	auto& Bar = ActionFrame->Create<TActionMainMenuBar>();
	Bar.SetActionBar(TComponentRef<TActionBarItem>(Source));
	Bar.Align = TAlign::Top;
	Bar.Parent = ActionFrame.get();
	auto& HeadingA = Source.AddItem();
	HeadingA.Caption = L"Frame";
	HeadingA.GroupIndex = 1;
	auto& List = Source.AddItem();
	List.Caption = L"Windows";
	List.GroupIndex = 5;
	Bar.WindowMenu = TComponentRef<TActionClientItem>(List);
	ActionFrame->Show();
	auto& Document = ActionFrame->Create<TForm>();
	Document.FormStyle = TFormStyle::MDIChild;
	auto& ManagerB = Document.Create<TActionManager>();
	auto& DocSource = ManagerB.AddActionBar();
	auto& DocBar = Document.Create<TActionMainMenuBar>();
	DocBar.SetActionBar(TComponentRef<TActionBarItem>(DocSource));
	DocBar.Parent = &Document;
	auto& HeadingB = DocSource.AddItem();
	HeadingB.Caption = L"Document";
	HeadingB.GroupIndex = 1;
	DocBar.SetVisible(false);

	Document.Show();
	CHECK(Bar.GetItemRect(HeadingB).right > 0);
	DocBar.SetVisible(true);
	CHECK(DocBar.GetVisible() && !IsWindowVisible(DocBar.GetHandle()));
	Document.WindowState = TWindowState::Maximized;
	CHECK(Bar.GetItemRect(HeadingA).right == 0 && Bar.GetItemRect(HeadingB).right > 0 && Bar.GetItemRect(List).right > 0);
	RECT BarBounds{};
	GetClientRect(Bar.GetHandle(), &BarBounds);
	const int Btn = GetSystemMetricsForDpi(SM_CXMENUSIZE, GetDpiForWindow(Bar.GetHandle()));
	const auto RestorePoint = MAKELPARAM(BarBounds.right - Btn - Btn / 2, BarBounds.bottom / 2);
	for (const auto Mode : { TColorMode::Light, TColorMode::Dark })
	{
		App.ColorMode = Mode;
		TPaintedMemoryDc Image(BarBounds.right, BarBounds.bottom);
		const auto Face = [&]
		{
			NativeSendMessage(Bar.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Get()), PRF_CLIENT);
			return Image.Pixel(BarBounds.right - 2 * Btn + 2, 2);
		};
		const auto Normal = Face();
		NativeSendMessage(Bar.GetHandle(), WM_MOUSEMOVE, 0, RestorePoint);
		CHECK(Face() != Normal);
		NativeSendMessage(Bar.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, RestorePoint);
		CHECK(Face() != Normal);
		const auto Outside = MAKELPARAM(-1, -1);
		NativeSendMessage(Bar.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, Outside);
		CHECK(Face() == Normal);
		NativeSendMessage(Bar.GetHandle(), WM_LBUTTONUP, 0, Outside);
		CHECK(IsZoomed(Document.GetHandle()));
	}
	NativeSendMessage(Bar.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, RestorePoint);
	NativeSendMessage(Bar.GetHandle(), WM_LBUTTONUP, 0, RestorePoint);
	CHECK(!IsZoomed(Document.GetHandle()) && !IsWindowVisible(DocBar.GetHandle()));
	auto& Mismatch = ActionFrame->Create<TForm>();
	Mismatch.FormStyle = TFormStyle::MDIChild;
	Mismatch.SetMainMenu(TComponentRef<TMainMenu>(Mismatch.Create<TMainMenu>()));
	CHECK(Throws<std::invalid_argument>(
			  [&]
			  {
				  Mismatch.Show();
			  }) &&
		!Mismatch.HandleAllocated());
	ActionFrame->Close();
	// A window manager can bypass tracking limits. Its actual client still owns the layout.
	{
		auto Shell = MakeComponent<TForm>(TConstructionContext(Ui));
		Shell->SetMinWidth(480);
		Shell->SetMinHeight(320);
		auto& Top = Shell->Create<TPanel>();
		Top.Parent = Shell.get();
		Top.Align = TAlign::Top;
		Top.SetGeometry(TChildGeometry{ { 0, 0 }, 180, 32 });
		auto& Footer = Shell->Create<TStatusBar>();
		Footer.Parent = Shell.get();
		Footer.Align = TAlign::Bottom;
		auto& Body = Shell->Create<TPanel>();
		Body.Parent = Shell.get();
		Body.Align = TAlign::Client;
		Shell->Show(SW_SHOWNOACTIVATE);
		const auto Window = Shell->GetHandle();
		const auto Dpi = GetDpiForWindow(Window);
		MINMAXINFO Tracking{};
		NativeSendMessage(Window, WM_GETMINMAXINFO, 0, reinterpret_cast<LPARAM>(&Tracking));
		CHECK(Tracking.ptMinTrackSize.x == MulDiv(480, Dpi, 96) && Tracking.ptMinTrackSize.y == MulDiv(320, Dpi, 96));
		for (const int Delta : { 0, -14, 10 })
		{
			const auto W = Tracking.ptMinTrackSize.x + Delta;
			const auto H = Tracking.ptMinTrackSize.y + Delta;
			CHECK(SetWindowPos(Window, nullptr, 0, 0, W, H, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOSENDCHANGING));
			RECT Actual{}, ActualClient{};
			CHECK(GetWindowRect(Window, &Actual) && Actual.right - Actual.left == W && Actual.bottom - Actual.top == H);
			CHECK(GetClientRect(Window, &ActualClient));
			CHECK(Shell->GetLayoutStatus() == TLayoutStatus::Ready);
			const auto Area = Body.GetNativeBounds().value();
			const auto FooterBounds = Footer.GetNativeBounds().value();
			CHECK(Top.GetNativeBounds()->Width == ActualClient.right && Area.Width == ActualClient.right && FooterBounds.Width == ActualClient.right);
			CHECK(FooterBounds.Top + FooterBounds.Height == ActualClient.bottom && Area.Top + Area.Height == FooterBounds.Top &&
				Area.Top == Top.GetNativeBounds()->Height);
		}
	}
	// A centered editor must still open when its preferred minimum is larger than the monitor.
	{
		auto Editor = MakeComponent<TForm>(TConstructionContext(Ui));
		Editor->SetPlacement(TFormPlacement::CenterScreen);
		Editor->SetMinHeight(32000);
		auto& Pane = Editor->Create<TPanel>();
		Pane.Parent = Editor.get();
		Pane.Align = TAlign::Client;
		Editor->Show(SW_SHOWNOACTIVATE);
		MONITORINFO Monitor{ sizeof(Monitor) };
		CHECK(GetMonitorInfoW(MonitorFromWindow(Editor->GetHandle(), MONITOR_DEFAULTTONEAREST), &Monitor));
		RECT Bounds{};
		CHECK(GetWindowRect(Editor->GetHandle(), &Bounds));
		CHECK(Bounds.top == Monitor.rcWork.top && Bounds.bottom == Monitor.rcWork.bottom && Editor->GetMinHeight() == 32000);
		RECT EditorClient{};
		CHECK(GetClientRect(Editor->GetHandle(), &EditorClient));
		CHECK(Editor->GetLayoutStatus() == TLayoutStatus::Ready && Pane.GetNativeBounds()->Height == EditorClient.bottom);
		MINMAXINFO Tracking{};
		NativeSendMessage(Editor->GetHandle(), WM_GETMINMAXINFO, 0, reinterpret_cast<LPARAM>(&Tracking));
		CHECK(Tracking.ptMinTrackSize.y == Monitor.rcWork.bottom - Monitor.rcWork.top);
	}
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	Form->SetBorderStyle(TFormBorderStyle::Single);
	Form->SetPlacement(TFormPlacement::CenterScreen);
	Form->BorderIcons = TBorderIcons::SystemMenu | TBorderIcons::Help;
	Form->ShowInTaskbar = false;
	Form->AlphaBlend = true;
	Form->AlphaBlendValue = 175;
	Form->Show();
	auto Window = Form->GetHandle();
	CHECK(GetWindow(Window, GW_OWNER) && !(GetWindowLongPtrW(Window, GWL_STYLE) & WS_THICKFRAME));
	CHECK(GetWindowLongPtrW(Window, GWL_EXSTYLE) & WS_EX_CONTEXTHELP);
	BYTE Opacity{};
	DWORD Flags{};
	COLORREF Color{};
	CHECK(GetLayeredWindowAttributes(Window, &Color, &Opacity, &Flags) && (Flags & LWA_ALPHA) && Opacity == 175);
	const auto OwnerWindow = GetWindow(Window, GW_OWNER);
	unsigned Queries = 0;
	Form->GetOnCloseQuery().BindRuntime(*Form,
		[&](TComponent&, bool& Allow)
		{
			++Queries;
			Allow = false;
		});
	SendMessageW(OwnerWindow, WM_CLOSE, 0, 0);
	CHECK(Queries == 1 && Form->GetHandle() == Window && IsWindowVisible(Window) && GetWindow(Window, GW_OWNER) == OwnerWindow);
	Form->GetOnCloseQuery().Clear();
	Form->FormStyle = TFormStyle::StayOnTop;
	CHECK(GetWindowLongPtrW(Window, GWL_EXSTYLE) & WS_EX_TOPMOST);
	Form->SetBorderStyle(TFormBorderStyle::SizeToolWindow);
	CHECK((GetWindowLongPtrW(Window, GWL_STYLE) & WS_THICKFRAME) && (GetWindowLongPtrW(Window, GWL_EXSTYLE) & WS_EX_TOOLWINDOW));
	Form->SetBorderStyle(TFormBorderStyle::None);
	CHECK(!(GetWindowLongPtrW(Window, GWL_STYLE) & WS_CAPTION));
	SendMessageW(OwnerWindow, WM_CLOSE, 0, 0);
	CHECK(!Form->HandleAllocated() && !IsWindow(OwnerWindow));
	CHECK(!App.GetLastException());
	return 0;
}
