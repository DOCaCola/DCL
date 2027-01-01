void DragAndDrop()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& Source = Root.Create<TPanel>();
	auto& Target = Root.Create<TPanel>();
	Source.Parent = &Root;
	Target.Parent = &Root;
	Source.SetGeometry(TChildGeometry{ { 0, 0 }, 50, 50 });
	Target.SetGeometry(TChildGeometry{ { 80, 0 }, 100, 70 });
	Source.DragMode = TDragMode::Automatic;
	int Starts = 0, Drops = 0, Ends = 0;
	Source.GetOnStartDrag().BindRuntime(Root,
		[&](TComponent&, TDragObject&)
		{
			++Starts;
		});
	Target.AllowDrop = true;
	Target.GetOnDragOver().BindRuntime(Root,
		[&](TComponent&, TDragArgs& E)
		{
			E.Effect = E.Source == &Source ? TDragEffect::Move : TDragEffect::None;
		});
	Target.GetOnDragDrop().BindRuntime(Root,
		[&](TComponent&, TDragArgs& E)
		{
			CHECK(E.Source == &Source && E.ClientPosition.X >= 0 && E.Effect == TDragEffect::Move);
			++Drops;
		});
	Source.GetOnEndDrag().BindRuntime(Root,
		[&](TComponent&, TDragObject&)
		{
			++Ends;
		});
	Root.Realize();
	const auto Point = LogicalToPixels(TLogicalPoint{ 90, 10 }, *Root.GetWindowDpi());
	NativeSendMessage(Source.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(2, 3));
	CHECK(Starts == 0);
	NativeSendMessage(Source.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(Point.X, Point.Y));
	NativeSendMessage(Source.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(Point.X, Point.Y));
	CHECK(Starts == 1 && Drops == 1 && Ends == 1 && !GetCapture());
	Source.BeginDrag(true);
	Source.EndDrag(false);
	CHECK(Starts == 2 && Drops == 1 && Ends == 2);
}

void DockChildPlacement()
{
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	Form.Name = "Workspace";
	auto Add = [&]<class T>(T& Control, std::string_view Name, TWinControl& Parent) -> T&
	{
		Control.SetName(Name);
		Control.SetParent(&Parent);
		return Control;
	};
	auto& Site = Add(Form.Create<TPanel>(), "Site", Form);
	Site.DockSite = true;
	auto& Grid = Add(Form.Create<TGridPanel>(), "Grid", Form);
	Grid.SetColumnCollection(TGridTracks(std::array{ TGridTrack{}, TGridTrack{}, TGridTrack{} }));
	Grid.SetRowCollection(TGridTracks(std::array{ TGridTrack{}, TGridTrack{} }));
	auto& Fixed = Add(Form.Create<TPanel>(), "Fixed", Grid);
	Grid.SetCell(Fixed, { 1, 0, 1, 1 });
	auto& Tile = Add(Form.Create<TPanel>(), "Tile", Grid);
	const TGridCell Cell{ 1, 1, 2, 1 };
	Grid.SetCell(Tile, Cell);
	auto& Relative = Add(Form.Create<TRelativePanel>(), "Relative", Form);
	auto& Anchor = Add(Form.Create<TPanel>(), "Anchor", Relative);
	auto& Tool = Add(Form.Create<TPanel>(), "Tool", Relative);
	Relative.SetRelation(Tool, TRelativeRelation::RightOf, &Anchor);
	Relative.SetAlignWithPanel(Tool, TRelativeEdge::Top, true);
	auto& Stack = Add(Form.Create<TStackPanel>(), "Stack", Form);
	auto& Item = Add(Form.Create<TPanel>(), "Item", Stack);
	Stack.SetControlHorizontalPositioning(Item, TStackHorizontalPosition::Right);
	Stack.SetControlVerticalPositioning(Item, TStackVerticalPosition::Bottom);
	auto& Bar = Add(Form.Create<TControlBar>(), "Bar", Form);
	auto& Band = Add(Form.Create<TPanel>(), "Band", Bar);
	const TLogicalPoint Position{ 16, 8 };
	Bar.SetBandPosition(Band, Position);
	auto& Flow = Add(Form.Create<TFlowPanel>(), "Flow", Form);
	auto& First = Add(Form.Create<TPanel>(), "First", Flow);
	auto& Second = Add(Form.Create<TPanel>(), "Second", Flow);
	const auto Empty = Form.SaveDockLayout();
	const auto Authored = CaptureForm(Form);
	for (auto* C : { &Tile, &Tool, &Item, &Band, &First })
		CHECK(C->ManualDock(Site));
	CHECK(CaptureForm(Authored).GetDocument() == Authored.GetDocument());
	Form.RestoreDockLayout(Empty);
	CHECK(Grid.GetCell(Tile) == Cell);
	CHECK(Relative.GetRelation(Tool, TRelativeRelation::RightOf) == &Anchor && Relative.GetAlignWithPanel(Tool, TRelativeEdge::Top));
	CHECK(Stack.GetControlHorizontalPositioning(Item) == TStackHorizontalPosition::Right &&
		Stack.GetControlVerticalPositioning(Item) == TStackVerticalPosition::Bottom);
	CHECK(Bar.GetBandPosition(Band) == Position);
	CHECK(&Flow.GetControl(0) == &First && &Flow.GetControl(1) == &Second);
}

void DockLayout()
{
	DockChildPlacement();
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	Root.Name = "Workspace";
	auto& Site = Root.Create<TPanel>();
	Site.Name = "Side";
	Site.Parent = &Root;
	Site.DockSite = true;
	Site.UseDockManager = true;
	Site.SetGeometry(TChildGeometry{ { 0, 0 }, 300, 160 });
	{
		const auto Document = CaptureForm(Root);
		const std::array Entries{ MakeFormComponentRegistration<TForm>("Dcl::TForm", "dcl/windows.hpp"),
			MakeFormComponentRegistration<TPanel>("Dcl::TPanel", "dcl/windows.hpp") };
		auto Set = std::make_shared<TFormComponentSet>(TExactFormComponents{}, Entries);
		TFormLoadOptions Options;
		Options.Components = Set;
		TUiContext Ui;
		bool Rejected = false;
		try
		{
			(void)LoadForm(Ui, Document.GetDocument(), Options);
		}
		catch (const TFormLoadError& Error)
		{
			Rejected = true;
			CHECK(Error.GetDiagnostic().Path.ends_with("/properties/DockSite"));
		}
		CHECK(Rejected);
		Set->EnableDocking();
		auto DockDocument = Document.GetDocument();
		auto& Properties = DockDocument.GetData().Nodes.back().Properties;
		for (auto& Property : Properties)
		{
			if (Property.Name == "DragKind")
				Property.Value = static_cast<std::int64_t>(TDragKind::Dock);
			if (Property.Name == "DragMode")
				Property.Value = static_cast<std::int64_t>(TDragMode::Automatic);
		}
		auto Loaded = LoadForm(Ui, DockDocument, Options);
		auto& Form = Loaded.GetRoot();
		auto& Panel = dynamic_cast<TPanel&>(Form.GetControl(0));
		int Starts = 0;
		Panel.GetOnStartDock().BindRuntime(Form,
			[&](TComponent&, TDragObject&)
			{
				++Starts;
			});
		Form.Realize();
		NativeSendMessage(Panel.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(2, 2));
		NativeSendMessage(Panel.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(30, 30));
		NativeSendMessage(Panel.GetHandle(), WM_CANCELMODE, 0, 0);
		CHECK(Starts == 1 && GetCapture() != Panel.GetHandle());
	}
	auto& Tabs = Root.Create<TDockTabSet>();
	Tabs.Name = "Tabs";
	Tabs.Parent = &Root;
	auto& A = Root.Create<TPanel>();
	auto& B = Root.Create<TPanel>();
	A.Name = "Project";
	A.Caption = L"Project";
	B.Name = "Output";
	B.Caption = L"Output";
	A.Parent = &Root;
	B.Parent = &Root;
	A.DragKind = TDragKind::Dock;
	B.LRDockWidth = 80;
	Root.Realize();
	const auto Authored = CaptureForm(Root);
	const auto Empty = Root.SaveDockLayout();
	CHECK(A.ManualDock(Site) && B.ManualDock(Site, TAlign::Right, &A));
	const auto Dpi = *Root.GetWindowDpi();
	const auto Px = [&](int Value)
	{
		return LogicalToPixels(TLogicalSize{ Value, 0 }, Dpi).Width;
	};
	const auto ARect = *A.GetNativeBounds();
	auto BRect = *B.GetNativeBounds();
	// Each tool lies inside its pane's one-pixel border.
	const int Border = Px(1);
	CHECK(ARect.Top > 0 && ARect.Left + ARect.Width + Border + Px(4) + Border == BRect.Left);
	CHECK(BRect.Width == Px(80) - 2 * Border);

	// Dragging the sizer between the panes changes the width of the pane that opened the split.
	const int SizerX = BRect.Left - Px(2);
	const int SizerY = BRect.Top + 10;
	NativeSendMessage(Site.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(SizerX, SizerY));
	CHECK(GetCapture() == Site.GetHandle());
	NativeSendMessage(Site.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(SizerX - Px(20), SizerY));
	NativeSendMessage(Site.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(SizerX - Px(20), SizerY));
	BRect = *B.GetNativeBounds();
	CHECK(!GetCapture() && B.LRDockWidth == 100 && BRect.Width == Px(100) - 2 * Border);
	const auto Tiled = Root.SaveDockLayout();
	CHECK(Tiled.find(R"("visible": true)") != std::string::npos);
	B.SetVisible(false);
	CHECK(Root.SaveDockLayout().find(R"("visible": false)") != std::string::npos);
	B.SetVisible(true);
	try
	{
		Root.RestoreDockLayout(R"({"format":"DCL.DockLayout","version":3,"clients":[]})");
		CHECK(false);
	}
	catch (const std::invalid_argument& Error)
	{
		CHECK(std::string_view(Error.what()).find("Unsupported dock layout version") != std::string_view::npos);
	}
	CHECK(Tiled.find("\"dockSize\"") != std::string::npos);
	// The authored width returns; restoring the tiled layout below brings back the dragged width.
	B.LRDockWidth = 80;
	CHECK(A.ManualFloat({ { 64, 96 }, { 180, 120 } }));
	auto* Floating = dynamic_cast<TFloatingDockSite*>(A.GetHostDockSite());
	CHECK(Floating && Floating->GetWindowOwnerReference().Get() == &Root && Floating->GetCaption() == A.GetCaption());
	CHECK(CaptureForm(Authored).GetDocument() == Authored.GetDocument());
	NativeSendMessage(Floating->GetHandle(), WM_CLOSE, 0, 0);
	CHECK(!IsWindowVisible(Floating->GetHandle()));
	CHECK(A.ManualDock(Tabs) && B.ManualDock(Tabs));
	CHECK(Tabs.GetTabs().GetCount() == 2);
	Tabs.SetTabIndex(1);
	CHECK(!(GetWindowLongPtrW(A.GetHandle(), GWL_STYLE) & WS_VISIBLE));
	CHECK(GetWindowLongPtrW(B.GetHandle(), GWL_STYLE) & WS_VISIBLE);
	Root.RestoreDockLayout(Tiled);
	CHECK(A.GetHostDockSite() == &Site && B.LRDockWidth == 100 && Root.SaveDockLayout() == Tiled);
	Root.RestoreDockLayout(Empty);
	CHECK(!A.GetHostDockSite() && A.GetParent() == &Root && B.GetParent() == &Root);
}

void DockGuides()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	Root.Name = "Workspace";
	auto& Site = Root.Create<TPanel>();
	Site.Name = "Site";
	Site.Parent = &Root;
	Site.DockSite = true;
	Site.UseDockManager = true;
	Site.SetGeometry(TChildGeometry{ { 0, 0 }, 400, 240 });
	const auto MakeTool = [&](const char* Name, const wchar_t* Caption, int Top) -> TPanel&
	{
		auto& Tool = Root.Create<TPanel>();
		Tool.Name = Name;
		Tool.Caption = Caption;
		Tool.Parent = &Root;
		Tool.DragKind = TDragKind::Dock;
		Tool.DragMode = TDragMode::Automatic;
		Tool.SetGeometry(TChildGeometry{ { 0, Top }, 60, 20 });
		return Tool;
	};
	auto& Project = MakeTool("Project", L"Project", 250);
	auto& Output = MakeTool("Output", L"Output", 275);
	auto& Search = MakeTool("Search", L"Search", 300);
	auto& Tasks = MakeTool("Tasks", L"Tasks", 325);
	Output.LRDockWidth = 120;
	// Like the designer's tools, Notes has no authored size. Its minimum height
	// exceeds its undock height and its undock width is below the system's
	// minimum window width.
	auto& Notes = MakeTool("Notes", L"Notes", 350);
	Notes.SetGeometry(TChildGeometry{ { 0, 350 }, 0, 0 });
	Notes.MinHeight = 100;
	Notes.UndockWidth = 40;
	Notes.UndockHeight = 30;
	RECT NotesOutline{};
	Notes.GetOnEndDock().BindRuntime(Root,
		[&](TComponent&, TDragObject& E)
		{
			NotesOutline = E.DockRect;
		});
	RECT Offered{};
	TAlign OfferedSide = TAlign::None;
	Site.GetOnDockOver().BindRuntime(Root,
		[&](TComponent&, TDragOverArgs& E)
		{
			Offered = E.Drag.DockRect;
			OfferedSide = E.Drag.DockSide;
		});
	Root.Realize();
	const auto Dpi = *Root.GetWindowDpi();
	const auto Px = [&](int Value)
	{
		return LogicalToPixels(TLogicalSize{ Value, 0 }, Dpi).Width;
	};
	const auto ScreenRect = [](TWinControl& C)
	{
		RECT R{};
		GetWindowRect(C.GetHandle(), &R);
		return R;
	};
	const auto Shown = [](TWinControl& C)
	{
		return (GetWindowLongPtrW(C.GetHandle(), GWL_STYLE) & WS_VISIBLE) != 0;
	};
	const auto Press = [](TWinControl& C, POINT Screen)
	{
		ScreenToClient(C.GetHandle(), &Screen);
		NativeSendMessage(C.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(Screen.x, Screen.y));
	};
	const auto Release = [](TWinControl& Captured, POINT Screen, bool Move)
	{
		ScreenToClient(Captured.GetHandle(), &Screen);
		if (Move)
			NativeSendMessage(Captured.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(Screen.x, Screen.y));
		NativeSendMessage(Captured.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(Screen.x, Screen.y));
	};
	// Reads one pixel of the site's chrome as the site paints it.
	const auto SitePixel = [&](POINT Screen)
	{
		ScreenToClient(Site.GetHandle(), &Screen);
		RECT Client{};
		GetClientRect(Site.GetHandle(), &Client);
		const auto WindowDc = GetDC(Site.GetHandle());
		const auto Dc = CreateCompatibleDC(WindowDc);
		const auto Bitmap = CreateCompatibleBitmap(WindowDc, Client.right, Client.bottom);
		const auto Previous = SelectObject(Dc, Bitmap);
		NativeSendMessage(Site.GetHandle(), WM_ERASEBKGND, reinterpret_cast<WPARAM>(Dc), 0);
		const auto Color = GetPixel(Dc, Screen.x, Screen.y);
		SelectObject(Dc, Previous);
		DeleteObject(Bitmap);
		DeleteDC(Dc);
		ReleaseDC(Site.GetHandle(), WindowDc);
		return Color;
	};
	const auto Empty = Root.SaveDockLayout();
	CHECK(Project.ManualDock(Site));
	const auto SiteRect = ScreenRect(Site);
	const LONG MiddleY = SiteRect.top + (SiteRect.bottom - SiteRect.top) / 2;

	// The left site guide splits the whole site and offers the new pane's rectangle.
	auto Start = ScreenRect(Output);
	Press(Output, { Start.left + 2, Start.top + 2 });
	POINT DragPoint{ SiteRect.left + Px(8) + Px(16), MiddleY };
	ScreenToClient(Output.GetHandle(), &DragPoint);
	NativeSendMessage(Output.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(DragPoint.x, DragPoint.y));
	HWND Guide{};
	EnumThreadWindows(
		GetCurrentThreadId(),
		[](HWND W, LPARAM Data) -> BOOL
		{
			wchar_t Name[64]{};
			GetClassNameW(W, Name, 64);
			if (std::wstring_view(Name) != L"Dcl.Native.DockGuide")
				return TRUE;
			*reinterpret_cast<HWND*>(Data) = W;
			return FALSE;
		},
		reinterpret_cast<LPARAM>(&Guide));
	SendMessageW(Guide, WM_CLOSE, 0, 0);
	CHECK(IsWindow(Guide));
	Release(Output, { SiteRect.left + Px(8) + Px(16), MiddleY }, false);
	const auto OutputRect = ScreenRect(Output);
	CHECK(Output.GetHostDockSite() == &Site && OfferedSide == TAlign::Left);
	// A pane is its tool framed by the one-pixel border below the 22-pixel caption.
	const LONG Border = Px(1);
	const LONG Caption = Px(22);
	CHECK(OutputRect.right - OutputRect.left == Px(120) - 2 * Border && OutputRect.left == Offered.left + Border);
	CHECK(Offered.right == OutputRect.right + Border && Offered.bottom == OutputRect.bottom + Border);
	CHECK(Offered.top == OutputRect.top - Caption);

	// The center of a pane's guide adds the tool to that pane as a tab.
	auto ProjectPane = ScreenRect(Project);
	InflateRect(&ProjectPane, Border, Border);
	ProjectPane.top -= Caption - Border;
	Start = ScreenRect(Search);
	Press(Search, { Start.left + 2, Start.top + 2 });
	Release(Search, { (ProjectPane.left + ProjectPane.right) / 2, (ProjectPane.top + ProjectPane.bottom) / 2 }, true);
	CHECK(Search.GetHostDockSite() == &Site && OfferedSide == TAlign::Client && EqualRect(&Offered, &ProjectPane));
	CHECK(Shown(Search) && !Shown(Project));
	const auto SearchRect = ScreenRect(Search);
	CHECK(SearchRect.left == ProjectPane.left + Border && SearchRect.top == ProjectPane.top + Caption);
	CHECK(SearchRect.bottom == ProjectPane.bottom - Px(24));

	// The bottom tab under the pointer is highlighted. Pressing a tab shows its
	// tool; releasing without movement ends the tab drag.
	const POINT Tab{ ProjectPane.left + Px(4), ProjectPane.bottom - Px(12) };
	CHECK(SitePixel(Tab) == RGB(0xEE, 0xEE, 0xF2));
	POINT Hover = Tab;
	ScreenToClient(Site.GetHandle(), &Hover);
	NativeSendMessage(Site.GetHandle(), WM_MOUSEMOVE, 0, MAKELPARAM(Hover.x, Hover.y));
	CHECK(SitePixel(Tab) == RGB(0xC9, 0xDE, 0xF5));
	Press(Site, Tab);
	CHECK(GetCapture() == Project.GetHandle());
	Release(Project, Tab, false);
	CHECK(Shown(Project) && !Shown(Search) && !GetCapture());

	// Focus inside a tool gives its pane the active caption until the focus leaves.
	const POINT Bar{ ProjectPane.left + Px(2), ProjectPane.top + Px(2) };
	CHECK(SitePixel(Bar) == RGB(0xEE, 0xEE, 0xF2));
	NativeSendMessage(Project.GetHandle(), WM_SETFOCUS, 0, 0);
	CHECK(SitePixel(Bar) == RGB(0x00, 0x7A, 0xCC));
	NativeSendMessage(Project.GetHandle(), WM_KILLFOCUS, 0, 0);
	CHECK(SitePixel(Bar) == RGB(0xEE, 0xEE, 0xF2));

	// A client-side dock beside a tool joins that tool's pane.
	CHECK(Tasks.ManualDock(Site, TAlign::Client, &Output));
	CHECK(Shown(Tasks) && !Shown(Output));

	const auto Saved = Root.SaveDockLayout();
	CHECK(Saved.find("\"active\": true") != std::string::npos);
	Root.RestoreDockLayout(Empty);
	CHECK(!Project.GetHostDockSite() && !Tasks.GetHostDockSite() && Shown(Search));
	Root.RestoreDockLayout(Saved);
	CHECK(Root.SaveDockLayout() == Saved);
	CHECK(Shown(Project) && !Shown(Search) && Shown(Tasks) && !Shown(Output));

	// Dragging a pane caption to a point away from every guide floats the tool.
	const auto TasksRect = ScreenRect(Tasks);
	Press(Site, { TasksRect.left + Px(10), TasksRect.top - Px(10) });
	CHECK(GetCapture() == Tasks.GetHandle());
	Release(Tasks, { SiteRect.right - Px(4), SiteRect.bottom - Px(4) }, true);
	CHECK(dynamic_cast<TFloatingDockSite*>(Tasks.GetHostDockSite()) != nullptr && Shown(Output));

	// The floating window is exactly the outline shown during the drag, enlarged
	// to the system's minimum width and the tool's minimum height. It keeps the
	// pointer where the caption was grabbed: at the same fraction of the width,
	// and on the title bar at the same depth. Docking the tool again keeps the
	// floating size for its next float.
	CHECK(Notes.ManualDock(Site, TAlign::Right));
	const auto NotesRect = ScreenRect(Notes);
	const RECT NotesCaption{ NotesRect.left - Border, NotesRect.top - Caption, NotesRect.right + Border, NotesRect.top };
	const POINT Grab{ NotesCaption.left + Px(30), NotesCaption.top + Px(6) };
	Press(Site, Grab);
	const POINT Drop{ SiteRect.right - Px(4), SiteRect.bottom - Px(4) };
	Release(Notes, Drop, true);
	auto* NotesHost = dynamic_cast<TFloatingDockSite*>(Notes.GetHostDockSite());
	CHECK(NotesHost != nullptr);
	const auto NotesWindow = ScreenRect(*NotesHost);
	RECT NotesClient{};
	GetClientRect(NotesHost->GetHandle(), &NotesClient);
	CHECK(EqualRect(&NotesWindow, &NotesOutline));
	const LONG NotesWidth = NotesWindow.right - NotesWindow.left;
	CHECK(NotesWidth == GetSystemMetricsForDpi(SM_CXMINTRACK, Dpi.GetValue()));
	CHECK(NotesClient.bottom == Px(100));
	POINT ClientTop{};
	ClientToScreen(NotesHost->GetHandle(), &ClientTop);
	const LONG TitleTop = ClientTop.y - GetSystemMetricsForDpi(SM_CYSMCAPTION, Dpi.GetValue());
	const LONG CaptionWidth = NotesCaption.right - NotesCaption.left;
	CHECK(Drop.x - NotesWindow.left == MulDiv(Grab.x - NotesCaption.left, NotesWidth, CaptionWidth));
	CHECK(Drop.y == TitleTop + Px(6));
	CHECK(Notes.ManualDock(Site, TAlign::Right));
	const auto Floated = PixelsToLogical(TPixelSize{ NotesClient.right, NotesClient.bottom }, Dpi);
	CHECK(Notes.UndockWidth == Floated.Width && Notes.UndockHeight == Floated.Height);

	// Pointer moves within one pane leave the guide windows as they are;
	// entering another pane moves the cross.
	const auto Moved = ScreenRect(Notes);
	Press(Site, { Moved.left + Px(10), Moved.top - Px(10) });
	CHECK(GetCapture() == Notes.GetHandle());
	const auto MoveTo = [&](POINT Screen)
	{
		ScreenToClient(Notes.GetHandle(), &Screen);
		NativeSendMessage(Notes.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(Screen.x, Screen.y));
	};
	// Below the caption and above the cross of the middle pane, away from the site guides.
	auto Middle = ScreenRect(Project);
	MoveTo({ Middle.left + Px(6), Middle.top + Px(6) });
	const auto Drawn = Detail::TDockTestAccess::GuideUpdates(Notes);
	CHECK(Drawn > 0);
	MoveTo({ Middle.left + Px(10), Middle.top + Px(8) });
	MoveTo({ Middle.left + Px(8), Middle.top + Px(4) });
	CHECK(Detail::TDockTestAccess::GuideUpdates(Notes) == Drawn);
	const auto Left = ScreenRect(Output);
	MoveTo({ Left.right - Px(10), Left.top + Px(6) });
	CHECK(Detail::TDockTestAccess::GuideUpdates(Notes) > Drawn);
	Notes.EndDrag(false);
	CHECK(!GetCapture() && Notes.GetHostDockSite() == &Site);
}

// A press anywhere in a docked tool activates its pane and moves the focus into
// the tool. Forms move the focus only while they are visible, so the windows
// live on a desktop of their own, which never reaches the user's screen.
void DockActivationOnDesktop()
{
	TUiContext Ui;
	TApplication App{ Ui };
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	Root->SetGeometry(TFormGeometry{ { 100, 100 }, { 480, 320 } });
	auto& Site = Root->Create<TPanel>();
	Site.Parent = Root.get();
	Site.DockSite = true;
	Site.UseDockManager = true;
	Site.SetGeometry(TChildGeometry{ { 0, 0 }, 400, 240 });
	auto& Project = Root->Create<TPanel>();
	Project.Caption = L"Project";
	Project.Parent = Root.get();
	Project.DragKind = TDragKind::Dock;
	Project.SetGeometry(TChildGeometry{ { 0, 250 }, 120, 60 });
	// The search box's text is a native edit inside the control.
	auto& Field = Root->Create<TSearchBox>();
	Field.Parent = &Project;
	Field.SetGeometry(TChildGeometry{ { 4, 4 }, 80, 22 });
	auto& Outside = Root->Create<TTextEdit>();
	Outside.Parent = Root.get();
	Outside.SetGeometry(TChildGeometry{ { 410, 10 }, 60, 22 });
	Root->Show(SW_SHOWNORMAL);
	CHECK(Project.ManualDock(Site));
	const auto Dpi = *Root->GetWindowDpi();
	const auto Px = [&](int Value)
	{
		return LogicalToPixels(TLogicalSize{ Value, 0 }, Dpi).Width;
	};
	RECT ToolRect{};
	GetWindowRect(Project.GetHandle(), &ToolRect);
	const POINT Bar{ ToolRect.left + Px(2), ToolRect.top - Px(18) };
	const auto Press = [](HWND Window, POINT Screen)
	{
		POINT Point = Screen;
		ScreenToClient(Window, &Point);
		NativeSendMessage(Window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(Point.x, Point.y));
		const auto Captured = GetCapture() ? GetCapture() : Window;
		Point = Screen;
		ScreenToClient(Captured, &Point);
		NativeSendMessage(Captured, WM_LBUTTONUP, 0, MAKELPARAM(Point.x, Point.y));
	};
	// The caption color as the site paints it.
	const auto Active = [&]
	{
		POINT Point = Bar;
		ScreenToClient(Site.GetHandle(), &Point);
		RECT Client{};
		GetClientRect(Site.GetHandle(), &Client);
		const auto WindowDc = GetDC(Site.GetHandle());
		const auto Dc = CreateCompatibleDC(WindowDc);
		const auto Bitmap = CreateCompatibleBitmap(WindowDc, Client.right, Client.bottom);
		const auto Previous = SelectObject(Dc, Bitmap);
		NativeSendMessage(Site.GetHandle(), WM_ERASEBKGND, reinterpret_cast<WPARAM>(Dc), 0);
		const auto Color = GetPixel(Dc, Point.x, Point.y);
		SelectObject(Dc, Previous);
		DeleteObject(Bitmap);
		DeleteDC(Dc);
		ReleaseDC(Site.GetHandle(), WindowDc);
		CHECK(Color == RGB(0x00, 0x7A, 0xCC) || Color == RGB(0xEE, 0xEE, 0xF2));
		return Color == RGB(0x00, 0x7A, 0xCC);
	};
	CHECK(GetActiveWindow() == Root->GetHandle() && !Active());

	// A focusable control takes the focus itself.
	const auto FieldEdit = GetWindow(Field.GetHandle(), GW_CHILD);
	RECT FieldRect{};
	GetWindowRect(FieldEdit, &FieldRect);
	Press(FieldEdit, { FieldRect.left + 4, FieldRect.top + 4 });
	CHECK(GetFocus() == FieldEdit && Active());
	SetFocus(Outside.GetHandle());
	CHECK(!Active());

	// The caption and the tool's own background return the focus to the
	// control that had it last.
	Press(Site.GetHandle(), Bar);
	CHECK(GetFocus() == FieldEdit && Active() && !GetCapture());
	SetFocus(Outside.GetHandle());
	CHECK(!Active());
	Press(Project.GetHandle(), { ToolRect.right - 4, ToolRect.bottom - 4 });
	CHECK(GetFocus() == FieldEdit && Active());

	// While another window is active the pane is inactive; activating the form
	// again restores its focus.
	auto Other = MakeComponent<TForm>(TConstructionContext(Ui));
	Other->Show(SW_SHOWNORMAL);
	SetActiveWindow(Other->GetHandle());
	CHECK(GetActiveWindow() == Other->GetHandle() && !Active());
	SetActiveWindow(Root->GetHandle());
	CHECK(GetFocus() == FieldEdit && Active());
	CHECK(!App.GetLastException());
}

void DockActivation()
{
	::DclTests::OnPrivateDesktop(
		[]
		{
			DockActivationOnDesktop();
			return 0;
		});
}

void DockAutoHide()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	Root.Name = "Workspace";
	auto& Site = Root.Create<TPanel>();
	Site.Name = "Site";
	Site.Parent = &Root;
	Site.DockSite = true;
	Site.UseDockManager = true;
	Site.SetGeometry(TChildGeometry{ { 0, 0 }, 400, 240 });
	auto& Project = Root.Create<TPanel>();
	auto& Output = Root.Create<TPanel>();
	Project.Name = "Project";
	Project.Caption = L"Project";
	Output.Name = "Output";
	Output.Caption = L"Output";
	Project.Parent = &Root;
	Output.Parent = &Root;
	Output.LRDockWidth = 120;
	Root.Realize();
	const auto Dpi = *Root.GetWindowDpi();
	const auto Px = [&](int Value)
	{
		return LogicalToPixels(TLogicalSize{ Value, 0 }, Dpi).Width;
	};
	const auto ScreenRect = [](TWinControl& C)
	{
		RECT R{};
		GetWindowRect(C.GetHandle(), &R);
		return R;
	};
	const auto Shown = [](TWinControl& C)
	{
		return (GetWindowLongPtrW(C.GetHandle(), GWL_STYLE) & WS_VISIBLE) != 0;
	};
	const auto Send = [](HWND Window, UINT Message, POINT Screen)
	{
		ScreenToClient(Window, &Screen);
		NativeSendMessage(Window, Message, Message == WM_LBUTTONDOWN ? MK_LBUTTON : 0, MAKELPARAM(Screen.x, Screen.y));
	};
	const auto SlideFrame = [&]
	{
		return FindWindowExW(Site.GetHandle(), nullptr, L"Dcl.Native.DockSlide", nullptr);
	};
	const auto Empty = Root.SaveDockLayout();
	CHECK(Project.ManualDock(Site) && Output.ManualDock(Site, TAlign::Left));
	const auto Docked = ScreenRect(Output);
	const LONG Caption = Px(22);
	const LONG Top = Docked.top - Caption;

	// A caption button acts when released over it; the pin collapses the pane
	// to a tab on the nearest site edge.
	const POINT Pin{ Docked.right - Px(30), Top + Px(10) };
	Send(Site.GetHandle(), WM_LBUTTONDOWN, Pin);
	CHECK(GetCapture() == Site.GetHandle());
	Send(Site.GetHandle(), WM_LBUTTONUP, { Docked.left + Px(10), Top + Px(10) });
	CHECK(Shown(Output) && !GetCapture());
	Send(Site.GetHandle(), WM_LBUTTONDOWN, Pin);
	Send(Site.GetHandle(), WM_LBUTTONUP, Pin);
	CHECK(!Shown(Output) && ScreenRect(Project).left == Docked.left + Px(24));
	const POINT Tab{ Docked.left + Px(12), Top + Px(10) };

	// Hovering the tab slides the tool out; moving the pointer elsewhere slides it back.
	Send(Site.GetHandle(), WM_MOUSEHOVER, Tab);
	const auto Slid = ScreenRect(Output);
	CHECK(Shown(Output) && Slid.left == Docked.left + Px(24) && Slid.right - Slid.left == Px(120) - 2 * Px(1));
	CHECK(Slid.top == Top + Caption && SlideFrame() && (GetWindowLongPtrW(SlideFrame(), GWL_STYLE) & WS_VISIBLE));
	Send(Project.GetHandle(), WM_MOUSEMOVE, { Slid.right + 5, Slid.top + 5 });
	CHECK(!Shown(Output) && !SlideFrame());

	// A clicked slide stays while the pointer moves and closes on a press elsewhere.
	Send(Site.GetHandle(), WM_LBUTTONDOWN, Tab);
	Send(Project.GetHandle(), WM_MOUSEMOVE, { Slid.right + 5, Slid.top + 5 });
	CHECK(Shown(Output));
	Send(Project.GetHandle(), WM_LBUTTONDOWN, { Slid.right + 5, Slid.top + 5 });
	Send(Project.GetHandle(), WM_LBUTTONUP, { Slid.right + 5, Slid.top + 5 });
	CHECK(!Shown(Output) && !SlideFrame());

	const auto Saved = Root.SaveDockLayout();
	CHECK(Saved.find("\"autoHide\": \"left\"") != std::string::npos);
	Root.RestoreDockLayout(Empty);
	CHECK(!Output.GetHostDockSite() && Shown(Output));
	Root.RestoreDockLayout(Saved);
	CHECK(Root.SaveDockLayout() == Saved && !Shown(Output) && ScreenRect(Project).left == Docked.left + Px(24));

	// The slide caption's pin restores the pane.
	Send(Site.GetHandle(), WM_MOUSEHOVER, Tab);
	CHECK(SlideFrame() != nullptr);
	const HWND Frame = SlideFrame();
	Send(Frame, WM_LBUTTONDOWN, { Slid.right - Px(30), Slid.top - Px(10) });
	Send(Frame, WM_LBUTTONUP, { Slid.right - Px(30), Slid.top - Px(10) });
	const auto Restored = ScreenRect(Output);
	CHECK(Shown(Output) && EqualRect(&Restored, &Docked) && !SlideFrame());
}

void DockBarTransfer()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& First = Root.Create<TControlBar>();
	auto& Second = Root.Create<TControlBar>();
	First.Parent = &Root;
	Second.Parent = &Root;
	First.SetGeometry(TChildGeometry{ { 0, 0 }, 250, 52 });
	Second.SetGeometry(TChildGeometry{ { 0, 100 }, 250, 52 });
	auto& Tool = Root.Create<TPanel>();
	Tool.Parent = &First;
	Tool.SetGeometry(TChildGeometry{ { 0, 0 }, 100, 20 });
	int Starts = 0, Ends = 0, Drops = 0;
	Tool.GetOnStartDock().BindRuntime(Root,
		[&](TComponent&, TDragObject&)
		{
			++Starts;
		});
	Tool.GetOnEndDock().BindRuntime(Root,
		[&](TComponent&, TDragObject& E)
		{
			if (E.Target == &Second)
				++Ends;
		});
	Second.GetOnDockDrop().BindRuntime(Root,
		[&](TComponent&, TDragObject& E)
		{
			CHECK(E.Target == &Second && E.Position.X > 0 && E.Position.Y > 0);
			++Drops;
		});
	Root.Realize();
	const auto Grip = *Tool.GetNativeBounds();
	NativeSendMessage(First.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(Grip.Left - 2, Grip.Top + 1));
	POINT To{ 10, 10 };
	MapWindowPoints(Second.GetHandle(), First.GetHandle(), &To, 1);
	NativeSendMessage(First.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(To.x, To.y));
	CHECK(Starts == 1 && GetCapture() == Tool.GetHandle());
	To = { 10, 10 };
	MapWindowPoints(Second.GetHandle(), Tool.GetHandle(), &To, 1);
	NativeSendMessage(Tool.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(To.x, To.y));
	CHECK(Tool.GetHostDockSite() == &Second && Ends == 1 && Drops == 1);
	Second.GetOnUnDock().BindRuntime(Root,
		[&](TComponent&, TUnDockArgs& E)
		{
			E.Allow = false;
		});
	CHECK(!Tool.ManualDock(First) && Tool.GetHostDockSite() == &Second);
}
