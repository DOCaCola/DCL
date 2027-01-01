void LayoutSpacing()
{
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& Host = Root.Create<TPanel>();
	Host.Parent = &Root;
	Host.BevelOuter = TPanelBevel::None;
	Host.SetGeometry(TChildGeometry{ { 0, 0 }, 300, 180 });
	Host.SetPadding({ 7, 11, 13, 17 });
	auto& Edge = Root.Create<TPanel>();
	Edge.Parent = &Host;
	Edge.SetGeometry(TChildGeometry{ { 0, 0 }, 50, 30 });
	Edge.BevelOuter = TPanelBevel::Raised;
	Edge.Align = TAlign::Right;
	Edge.SetMargins({ 2, 5, 4, 9 });
	auto& Fill = Root.Create<TPanel>();
	Fill.Parent = &Host;
	Fill.Align = TAlign::Client;
	Fill.MinWidth = 35;
	Fill.AlignWithMargins = true;
	auto& Free = Root.Create<TButton>();
	Free.Parent = &Host;
	Free.SetGeometry(TChildGeometry{ { 1, 2 }, 45, 24 });
	Free.AlignWithMargins = true;
	Root.Realize();
	const auto Dpi = *Host.GetWindowDpi();
	const auto Px = [&](int Value)
	{
		return LogicalToPixels(TLogicalSize{ Value, 0 }, Dpi).Width;
	};
	RECT Client{};
	CHECK(GetClientRect(Host.GetHandle(), &Client) && !IsWindowVisible(Root.GetHandle()));
	const auto Before = *Edge.GetNativeBounds();
	CHECK(Before.Left == Client.right - Px(13) - Px(50) && Before.Top == Px(11));
	Edge.AlignWithMargins = true;
	const auto Bounds = *Edge.GetNativeBounds();
	CHECK(Bounds.Left == Before.Left - Px(4) && Bounds.Top == Px(11) + Px(5));
	CHECK(Bounds.Width == Px(50) && Bounds.Height == Client.bottom - Px(11) - Px(17) - Px(5) - Px(9));
	const auto Content = *Fill.GetNativeBounds();
	CHECK(Content.Left == Px(7) + Px(3) && Content.Left + Content.Width == Bounds.Left - Px(2) - Px(3));
	// The right-aligned panel cannot shrink below its two raised bevel edges.
	CHECK(Host.GetMinimumClientPixelSize()->Width == Px(7) + Px(13) + Px(2) + 2 * Px(1) + Px(4) + Px(35) + 2 * Px(3));
	CHECK(Free.GetNativeBounds()->Left == Px(1) && Free.GetNativeBounds()->Top == Px(2));
	CHECK(Throws<std::out_of_range>(
		[&]
		{
			Host.SetPadding({ -1, 0, 0, 0 });
		}));
}

void CheckPanePixels(HWND Window, const RECT* Area = nullptr, std::source_location Site = std::source_location::current())
{
	RECT R{};
	CHECK(GetClientRect(Window, &R));
	if (Area)
		R = *Area;
	const int Width = R.right - R.left, Height = R.bottom - R.top;
	::DclTests::TImageBitmap Before(Width, Height), After(Width, Height);
	const auto Read = [&](::DclTests::TImageBitmap& Bitmap)
	{
		const auto Dc = GetDCEx(Window, nullptr, DCX_CACHE);
		CHECK(Dc && BitBlt(Bitmap.Dc, 0, 0, Width, Height, Dc, R.left, R.top, SRCCOPY));
		ReleaseDC(Window, Dc);
		CHECK(GdiFlush());
	};
	Read(Before);
	CHECK(RedrawWindow(Window, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW | RDW_ALLCHILDREN));
	Read(After);
	::DclTests::Check(std::equal(Before.Pixels, Before.Pixels + Width * Height, After.Pixels), "pane pixels match a fresh redraw", Site.line());
}

void CheckScrollBoxPageBackground()
{
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	Form.SetGeometry(TFormGeometry{ { 100, 100 }, { 340, 215 } });
	auto& Pages = Form.Create<TPageControl>();
	Pages.Parent = &Form;
	Pages.Align = TAlign::Client;
	auto& Page = Pages.AddPage(L"Test");
	auto& Panel = Form.Create<TPanel>();
	Panel.Parent = &Page;
	Panel.BevelOuter = TPanelBevel::None;
	Panel.Align = TAlign::Client;
	auto& Split = Form.Create<TSplitContainer>();
	Split.Parent = &Panel;
	Split.SetGeometry(TChildGeometry{ { 8, 122 }, 230, 44 });
	auto& Box = Form.Create<TScrollBox>();
	Box.Parent = &Panel;
	Box.SetGeometry(TChildGeometry{ { 8, 8 }, 230, 110 });
	auto& Far = Form.Create<TButton>();
	Far.Parent = &Box;
	Far.SetGeometry(TChildGeometry{ { 310, 195 }, 65, 22 });
	auto& App = Lease.App();
	const auto Original = App.GetColorMode();
	Form.Show(SW_SHOWNOACTIVATE);
	const auto Window = Box.GetHandle();
	const auto Sample = [&](HWND Surface, bool Parent)
	{
		RECT Area{};
		CHECK(GetClientRect(Surface, &Area));
		TPaintedMemoryDc Dc(Area.right, Area.bottom);
		Dc.Fill(RGB(255, 0, 255));
		if (Parent)
		{
			CHECK(SUCCEEDED(DrawThemeParentBackground(Surface, Dc.Get(), &Area)));
		}
		else
			NativeSendMessage(Surface, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Dc.Get()), PRF_CLIENT);
		return Dc.Pixel(Area.right / 2, Area.bottom / 2);
	};
	for (auto Mode : { TColorMode::Light, TColorMode::Dark })
	{
		App.SetColorMode(Mode);
		App.ProcessMessages();
		const auto Background = Sample(Window, true);
		CHECK(Background != RGB(255, 0, 255) && Sample(Window, false) == Background);
		if (Mode == TColorMode::Light)
			CHECK(Sample(Split.GetHandle(), true) == Sample(Split.GetHandle(), false));
		Box.SetScrollOffset({ 21, 17 });
		CHECK(Box.GetScrollOffset().Y == 17 && Sample(Window, false) == Background);
		CheckPanePixels(Window);
		Box.SetBackgroundColor(TRgbColor{ 25, 75, 95 });
		CHECK(Sample(Window, false) == RGB(25, 75, 95));
		Box.SetBackgroundColor(TParentColor{});
		Box.SetScrollOffset({});
	}
	App.SetColorMode(Original);
}

void CheckPageKeyboardCues()
{
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	Form.SetGeometry(TFormGeometry{ { 90, 90 }, { 360, 185 } });
	auto& Pages = Form.Create<TPageControl>();
	Pages.Parent = &Form;
	Pages.Align = TAlign::Client;
	auto& Page = Pages.AddPage(L"Choices");
	auto& Box = Form.Create<TScrollBox>();
	Box.Parent = &Page;
	Box.BorderStyle = TBorderStyle::None;
	Box.Align = TAlign::Client;
	auto& Panel = Form.Create<TPanel>();
	Panel.BevelOuter = TPanelBevel::None;
	Panel.Parent = &Box;
	Panel.SetGeometry(TChildGeometry{ {}, 480, 250 });
	auto& Label = Form.Create<TLabel>();
	Label.Caption = L"Wall";
	Label.Parent = &Panel;
	Label.SetGeometry(TChildGeometry{ { 8, 8 }, 120, 25 });
	auto& Option = Form.Create<TCheckBox>();
	Option.Caption = L"&Show colors";
	Option.Parent = &Panel;
	Option.SetGeometry(TChildGeometry{ { 8, 45 }, 145, 22 });
	auto& App = Lease.App();
	const auto Original = App.GetColorMode();
	Form.Show(SW_SHOWNOACTIVATE);
	for (const auto Mode : { TColorMode::Light, TColorMode::Dark })
	{
		App.SetColorMode(Mode);
		App.ProcessMessages();
		const auto Window = Form.GetHandle();
		NativeSendMessage(Window, WM_CHANGEUISTATE, MAKEWPARAM(UIS_SET, UISF_HIDEACCEL), 0);
		CHECK(RedrawWindow(Window, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW | RDW_ALLCHILDREN));
		for (const auto Action : { UIS_CLEAR, UIS_SET })
		{
			NativeSendMessage(Window, WM_CHANGEUISTATE, MAKEWPARAM(Action, UISF_HIDEACCEL), 0);
			App.ProcessMessages();
			CheckPanePixels(Label.GetHandle());
			CheckPanePixels(Option.GetHandle());
		}
	}
	App.SetColorMode(Original);
}

void CheckScrollBoxPixels()
{
	CheckPageKeyboardCues();
	CheckScrollBoxPageBackground();
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	Form.SetGeometry(TFormGeometry{ { 100, 100 }, { 350, 157 } });
	auto& Box = Form.Create<TScrollBox>();
	Box.Parent = &Form;
	Box.Align = TAlign::Client;
	for (int I = 0; I < 8; ++I)
	{
		auto& Step = Form.Create<TCheckBox>();
		Step.Parent = &Box;
		Step.Caption = L"Review checklist step " + std::to_wstring(I);
		Step.SetGeometry(TChildGeometry{ { 12, 10 + I * 34 }, 380, 24 });
	}
	Form.Show(SW_SHOWNOACTIVATE);
	const HWND Window = Box.GetHandle();
	CHECK(RedrawWindow(Window, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW | RDW_ALLCHILDREN));
	auto& App = Lease.App();
	const auto Original = App.GetColorMode();
	for (auto Mode : { TColorMode::Light, TColorMode::Dark })
	{
		App.SetColorMode(Mode);
		App.ProcessMessages();
		RECT Bounds{};
		GetWindowRect(Window, &Bounds);
		const auto BorderPixel = [&]
		{
			const auto Dc = GetWindowDC(Window);
			const auto Pixel = GetPixel(Dc, 0, (Bounds.bottom - Bounds.top) / 2);
			ReleaseDC(Window, Dc);
			return Pixel;
		};
		CHECK(RedrawWindow(Form.GetHandle(), nullptr, nullptr, RDW_INVALIDATE | RDW_FRAME | RDW_UPDATENOW | RDW_ALLCHILDREN));
		const auto Idle = BorderPixel();
		CHECK(Idle != CLR_INVALID);
		unsigned Paints = 0;
		CHECK(SetWindowSubclass(Window, CountFramePaint, 1, reinterpret_cast<DWORD_PTR>(&Paints)));
		// No frame paint, including an intermediate native edge, on a client/border crossing.
		for (const auto Message : { WM_MOUSEMOVE, WM_MOUSELEAVE, WM_NCMOUSEMOVE, WM_NCMOUSELEAVE })
		{
			if (Message == WM_NCMOUSEMOVE)
				NativeSendMessage(Window, Message, HTBORDER, MAKELPARAM(Bounds.left, Bounds.top + 9));
			else
				NativeSendMessage(Window, Message, 0, Message == WM_MOUSEMOVE ? MAKELPARAM(4, 4) : 0);
			UpdateWindow(Window);
			CHECK(BorderPixel() == Idle);
		}
		CHECK(Paints == 0);
		CHECK(RemoveWindowSubclass(Window, CountFramePaint, 1));
		if (Mode == TColorMode::Dark)
		{
			for (const auto Border : { TBorderStyle::None, TBorderStyle::Single })
			{
				Box.BorderStyle = Border;
				App.ProcessMessages();
				CHECK(RedrawWindow(Window, nullptr, nullptr, RDW_INVALIDATE | RDW_FRAME | RDW_UPDATENOW));
				SCROLLBARINFO H{ sizeof(H) }, V{ sizeof(V) };
				CHECK(GetScrollBarInfo(Window, OBJID_HSCROLL, &H) && GetScrollBarInfo(Window, OBJID_VSCROLL, &V));
				CHECK(GetWindowRect(Window, &Bounds));
				const auto X = (V.rcScrollBar.left + V.rcScrollBar.right) / 2 - Bounds.left;
				const auto Y = (H.rcScrollBar.top + H.rcScrollBar.bottom) / 2 - Bounds.top;
				// Sample the exposed track below the thumb and the corner from the same nonclient paint.
				TPaintedMemoryDc Frame(Bounds.right - Bounds.left, Bounds.bottom - Bounds.top);
				const auto Empty = RGB(255, 0, 255);
				Frame.Fill(Empty);
				NativeSendMessage(Window, WM_PRINT, reinterpret_cast<WPARAM>(Frame.Get()), PRF_NONCLIENT);
				const int ThumbBottom = V.rcScrollBar.top + V.xyThumbBottom;
				const int ArrowTop = V.rcScrollBar.bottom - V.dxyLineButton;
				CHECK(ThumbBottom < ArrowTop);
				const auto Track = Frame.Pixel(X, (ThumbBottom + ArrowTop) / 2 - Bounds.top);
				CHECK(Track != Empty && Frame.Pixel(X, Y) == Track);
			}
		}
	}
	App.SetColorMode(Original);
	// Compare the pixels delivered by the scroll itself, before the next queued paint.
	SCROLLINFO Thumb{ sizeof(Thumb), SIF_POS };
	for (const int Position : { 15, 30, 0 })
	{
		Thumb.nPos = Position;
		SetScrollInfo(Window, SB_VERT, &Thumb, FALSE);
		NativeSendMessage(Window, WM_VSCROLL, MAKEWPARAM(SB_THUMBTRACK, Position), 0);
		CHECK(Box.GetScrollOffset().Y == Position);
		CheckPanePixels(Window);
	}
	for (const auto Command : { SB_LINEDOWN, SB_LINEDOWN, SB_LINEUP, SB_PAGEDOWN, SB_PAGEUP })
	{
		const auto Before = Box.GetScrollOffset();
		NativeSendMessage(Window, WM_VSCROLL, Command, 0);
		CHECK(Box.GetScrollOffset() != Before);
		CheckPanePixels(Window);
	}
	Box.SetScrollOffset({ 27, 21 });
	CHECK(Box.GetScrollOffset().X == 27 && Box.GetScrollOffset().Y == 21);
	CheckPanePixels(Window);
	for (int I = 0; I < 3; ++I)
		NativeSendMessage(Window, WM_HSCROLL, SB_LINELEFT, 0);
	CheckPanePixels(Window);
}

void PumpSplitterPaint()
{
	MSG Paint{};
	while (PeekMessageW(&Paint, nullptr, WM_PAINT, WM_PAINT, PM_REMOVE))
		DispatchMessageW(&Paint);
}

void CheckLiveSplitterPaint(TAlign Align)
{
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	auto& Edge = Form.Create<TPanel>();
	Edge.Align = Align;
	Edge.SetGeometry(TChildGeometry{ { 0, 0 }, 80, 80 });
	Edge.Parent = &Form;
	auto& Client = Form.Create<TPanel>();
	Client.Align = TAlign::Client;
	Client.Parent = &Form;
	auto& Text = Client.Create<TLabel>();
	Text.WordWrap = true;
	Text.Caption = L"Chapter one. The long chapter text wraps inside the reader pane as its width changes during the drag. Chapter two follows.";
	Text.Align = TAlign::Client;
	Text.Parent = &Client;
	auto& Stationary = Edge.Create<TButton>();
	Stationary.Parent = &Edge;
	Stationary.SetGeometry(TChildGeometry{ { 4, 4 }, 24, 24 });
	auto& Split = Form.Create<TSplitter>();
	Split.Align = Align;
	Split.LayoutOrder = 1;
	Split.Parent = &Form;
	Split.SetPanes(TComponentRef<TControl>(Edge), TComponentRef<TControl>(Client));
	Split.ResizeStyle = TResizeStyle::Update;
	Form.Show(SW_SHOWNOACTIVATE);

	unsigned Moved = 0;
	Split.GetOnMoved().BindRuntime(Form,
		[&](TComponent&)
		{
			++Moved;
		});
	const auto Handle = Split.GetHandle();
	NativeSendMessage(Handle, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(2, 2));
	const auto Initial = *Edge.GetNativeBounds();
	const auto PointAt = [&](int Travel)
	{
		Travel = NativeLength(Split, Travel);
		const auto Bounds = *Edge.GetNativeBounds();
		return Align == TAlign::Left ? MAKELPARAM(2 + Travel - (Bounds.Width - Initial.Width), 2)
									 : MAKELPARAM(2, 2 + Travel - (Bounds.Height - Initial.Height));
	};
	{
		PumpSplitterPaint();
		for (int Travel : { 12, 4, 24 })
		{
			RECT Before{}, After{}, Damage{};
			CHECK(GetWindowRect(Handle, &Before));
			{
				::DclTests::TWindowPaintScope Trace;
				NativeSendMessage(Handle, WM_MOUSEMOVE, MK_LBUTTON, PointAt(Travel));
				CHECK(Trace.Read(Stationary.GetHandle()).Paint == 0);
			}
			CHECK(GetWindowRect(Handle, &After));
			UnionRect(&Damage, &Before, &After);
			MapWindowPoints(nullptr, Form.GetHandle(), reinterpret_cast<POINT*>(&Damage), 2);
			CheckPanePixels(Form.GetHandle(), &Damage);
		}
	}
	const auto Final = *Edge.GetNativeBounds();
	CHECK(Moved > 1 && (Align == TAlign::Left ? Final.Width - Initial.Width : Final.Height - Initial.Height) == NativeLength(Split, 24));
	PumpSplitterPaint();
	CheckPanePixels(Text.GetHandle());
	NativeSendMessage(Handle, WM_KEYDOWN, VK_ESCAPE, 0);
	CHECK(!Split.GetIsResizing() && *Edge.GetNativeBounds() == Initial);
	CheckPanePixels(Text.GetHandle());
	NativeSendMessage(Handle, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(2, 2));
	NativeSendMessage(Handle, WM_MOUSEMOVE, MK_LBUTTON, PointAt(24));
	NativeSendMessage(Handle, WM_LBUTTONUP, 0, PointAt(24));
	CHECK(*Edge.GetNativeBounds() == Final);
	CheckPanePixels(Text.GetHandle());
}

void CheckSplitterDragDamage(TResizeStyle Style)
{
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	auto& Edge = Form.Create<TPanel>();
	Edge.Align = TAlign::Left;
	Edge.SetGeometry(TChildGeometry{ { 0, 0 }, 70, 80 });
	Edge.Parent = &Form;
	auto& Client = Form.Create<TPanel>();
	Client.Align = TAlign::Client;
	Client.Parent = &Form;
	auto& Text = Client.Create<TLabel>();
	Text.Caption = L"Reader pane";
	Text.BackgroundColor = TRgbColor{ 69, 97, 113 };
	Text.Align = TAlign::Client;
	Text.Parent = &Client;
	auto& Split = Form.Create<TSplitter>();
	Split.Parent = &Form;
	Split.LayoutOrder = 1;
	Split.SetPanes(TComponentRef<TControl>(Edge), TComponentRef<TControl>(Client));
	Split.ResizeStyle = Style;
	Form.Show(SW_SHOWNOACTIVATE);
	CHECK(RedrawWindow(Form.GetHandle(), nullptr, nullptr, RDW_UPDATENOW | RDW_ALLCHILDREN));
	const HWND Window = Split.GetHandle();
	const auto CheckReader = [&](int X)
	{
		const HWND Label = Text.GetHandle();
		CHECK(!GetUpdateRect(Label, nullptr, FALSE));
		const HDC Dc = GetDC(Label);
		const auto Pixel = GetPixel(Dc, X, 32);
		ReleaseDC(Label, Dc);
		CHECK(Pixel == RGB(69, 97, 113));
	};
	for (const bool Cancel : { true, false })
	{
		NativeSendMessage(Window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(2, 8));
		NativeSendMessage(Window, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(22, 8));
		if (Style != TResizeStyle::None)
		{
			const auto Feedback = Detail::TLayoutTestAccess::Observe(Split);
			CHECK(Feedback.Ghost && IsWindowVisible(Feedback.Ghost) && Feedback.GhostPaints > 0);
			NativeSendMessage(Window, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(48, 8));
			CheckReader(20 - Split.GetNativeBounds()->Width);
		}
		NativeSendMessage(Window, Cancel ? WM_KEYDOWN : WM_LBUTTONUP, Cancel ? VK_ESCAPE : 0, Cancel ? 0 : MAKELPARAM(48, 8));
		CheckReader(Cancel ? 46 - Split.GetNativeBounds()->Width : 0);
		CHECK(!Split.GetIsResizing() && !Lease.App().GetLastException());
	}
}

void CheckSplitContainer()
{
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	Form.Name = "ContainerForm";
	const std::string_view Incomplete = R"({"version":10,"root":{"class":"TForm","name":"Host","components":[
		{"class":"TSplitContainer","name":"Split","parent":"Host","components":[{"class":"TPanel","name":"Panel1","parent":"Split"}]}]}})";
	try
	{
		(void)LoadForm(Lease.Ui(), Incomplete);
		CHECK(false);
	}
	catch (const TFormError& Error)
	{
		const auto& D = Error.GetDiagnostic();
		CHECK(D.Code == TFormErrorCode::InvalidOwnership && D.ComponentClass == "TSplitContainer" && D.Path == "/root/components/0/components");
	}

	auto& Split = Form.Create<TSplitContainer>();
	Split.Name = "Split";
	Split.Parent = &Form;
	auto& Child = Split.Panel2.Create<TButton>();
	Child.Name = "Action";
	Child.SetParent(&Split.Panel2);
	Child.Align = TAlign::Client;
	Split.SetGeometry(TChildGeometry{ { 0, 0 }, 200, 120 });
	Split.FixedPanel = TFixedPanel::Panel2;
	Split.SplitterDistance = 80;
	Split.SplitterWidth = 6;
	Split.Panel1MinSize = 30;
	Split.Panel2MinSize = 40;
	const auto& Catalog = GetBuiltinFormComponents()->GetCatalog();
	const auto Saved = WriteForm(CaptureForm(Form).GetDocument(), Catalog);
	auto Loaded = LoadForm(Lease.Ui(), Saved);
	auto& Copy = dynamic_cast<TSplitContainer&>(*Loaded.GetRoot().FindComponent("Split"));
	CHECK(Copy.GetComponentCount() == 2 && Copy.Panel2.FindComponent("Action") && Copy.SplitterDistance == 80 &&
		Copy.FixedPanel == TFixedPanel::Panel2);
	CHECK(WriteForm(CaptureForm(Loaded).GetDocument(), Catalog) == Saved);
	Form.Show();
	SetActiveWindow(Form.GetHandle());
	const auto Px = [&](int Unit)
	{
		return NativeLength(Split, Unit);
	};
	CHECK(Split.Panel1.GetNativeBounds()->Width == Px(80) && Split.Panel2.GetNativeBounds()->Left == Px(86));
	const auto Right = Split.Panel2.GetNativeBounds()->Width;
	Split.SetGeometry(TChildGeometry{ { 0, 0 }, 260, 120 });
	CHECK(Split.Panel2.GetNativeBounds()->Width == Right && Split.SplitterDistance == 140);
	const auto Resized = WriteForm(CaptureForm(Form).GetDocument(), Catalog);
	auto ResizedCopy = LoadForm(Lease.Ui(), Resized);
	CHECK(dynamic_cast<TSplitContainer&>(*ResizedCopy.GetRoot().FindComponent("Split")).GetSplitterDistance() == 140);
	Split.Panel2Collapsed = true;
	const auto Collapsed = WriteForm(CaptureForm(Form).GetDocument(), Catalog);
	CHECK(Collapsed.find("Panel1Collapsed") == std::string::npos && Collapsed.find("Panel2Collapsed") != std::string::npos);
	auto LoadedCollapsed = LoadForm(Lease.Ui(), Collapsed);
	auto& Restored = dynamic_cast<TSplitContainer&>(*LoadedCollapsed.GetRoot().FindComponent("Split"));
	CHECK(Restored.Panel2Collapsed && !Restored.Panel1Collapsed && Restored.SplitterDistance == 140 && Restored.Panel2.Visible);
	CHECK(WriteForm(CaptureForm(LoadedCollapsed).GetDocument(), Catalog) == Collapsed);
	auto Conflict = Collapsed;
	Conflict.insert(Conflict.find("\"Panel2Collapsed\""), "\"Panel1Collapsed\":true,");
	try
	{
		(void)LoadForm(Lease.Ui(), Conflict);
		CHECK(false);
	}
	catch (const TFormError& Error)
	{
		CHECK(Error.GetDiagnostic().ComponentClass == "TSplitContainer" && Error.GetDiagnostic().Path.ends_with("/Panel2Collapsed"));
	}
	Split.Panel2Collapsed = false;
	Split.Orientation = TSplitOrientation::Horizontal;
	Split.SplitterDistance = 50;
	CHECK(Split.Panel2.GetNativeBounds()->Top == Px(56));
	unsigned Moving = 0;
	bool Reject = true;
	int Moved = -1;
	Split.GetOnSplitterMoving().BindRuntime(Form,
		[&](TComponent&, TSplitterMovingArgs& Args)
		{
			++Moving;
			Args.Cancel = Reject;
		});
	unsigned Commits = 0;
	Split.GetOnSplitterMoved().BindRuntime(Form,
		[&](TComponent&, int Distance)
		{
			++Commits;
			Moved = Distance;
		});
	const auto Drag = [&](int End)
	{
		const bool Vertical = Split.Orientation == TSplitOrientation::Vertical;
		const auto Point = [&](int Distance)
		{
			return Vertical ? MAKELPARAM(Px(Distance + 1), 4) : MAKELPARAM(4, Px(Distance + 1));
		};
		const int Start = Split.SplitterDistance;
		const auto First = Split.Panel1.GetNativeBounds(), Second = Split.Panel2.GetNativeBounds();
		const auto Count = Moving, Before = Commits;
		NativeSendMessage(Split.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, Point(Start));
		for (int I = 1; I <= 4; ++I)
		{
			const int Distance = Start + (End - Start) * I / 4;
			NativeSendMessage(Split.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, Point(Distance));
			CHECK(Split.SplitterDistance == Start && Split.Panel1.GetNativeBounds() == First && Split.Panel2.GetNativeBounds() == Second);
			CHECK(Commits == Before);
			if (!Split.IsSplitterFixed && !Reject)
			{
				const auto Proposed = std::min(Distance, Vertical ? 214 : 74);
				const auto Position = Point(Proposed);
				const auto Guide = ChildWindowFromPointEx(
					Split.GetHandle(), { static_cast<short>(LOWORD(Position)), static_cast<short>(HIWORD(Position)) }, CWP_SKIPINVISIBLE);
				CHECK(Guide && Guide != Split.GetHandle() && Guide != Split.Panel1.GetHandle() && Guide != Split.Panel2.GetHandle());
				CheckPanePixels(Split.GetHandle());
			}
		}
		NativeSendMessage(Split.GetHandle(), WM_LBUTTONUP, 0, Point(End));
		CHECK(Commits == Before + (!Reject && !Split.IsSplitterFixed));
		if (!Reject && !Split.IsSplitterFixed)
		{
			CHECK(Moving > Count + 1);
			CheckPanePixels(Split.GetHandle());
		}
	};
	PumpSplitterPaint();
	Drag(65);
	CHECK(Split.SplitterDistance == 50 && Moved == -1);
	Reject = false;
	Drag(110);
	CHECK(Split.SplitterDistance == 74 && Moved == 74);
	for (const auto Orientation : { TSplitOrientation::Vertical, TSplitOrientation::Horizontal })
	{
		Split.Orientation = Orientation;
		Split.SplitterDistance = 50;
		PumpSplitterPaint();
		Drag(64);
		const auto Before = Commits;
		const bool Vertical = Orientation == TSplitOrientation::Vertical;
		const WPARAM Key = Vertical ? VK_LEFT : VK_UP;
		for (int I = 0; I < 3; ++I)
		{
			NativeSendMessage(Split.GetHandle(), WM_KEYDOWN, Key, 0);
			CHECK(Split.SplitterDistance == 64 && Commits == Before);
			CheckPanePixels(Split.GetHandle());
		}
		NativeSendMessage(Split.GetHandle(), WM_KEYUP, Key, 0);
		CHECK(Split.SplitterDistance == 61 && Commits == Before + 1);
		NativeSendMessage(Split.GetHandle(), WM_KEYDOWN, Key, 0);
		NativeSendMessage(Split.GetHandle(), WM_KEYDOWN, VK_ESCAPE, 0);
		NativeSendMessage(Split.GetHandle(), WM_KEYUP, Key, 0);
		CHECK(Split.SplitterDistance == 61 && Commits == Before + 1);
		const auto Point = [&](int Pos)
		{
			return Vertical ? MAKELPARAM(Px(Pos), 4) : MAKELPARAM(4, Px(Pos));
		};
		NativeSendMessage(Split.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, Point(62));
		NativeSendMessage(Split.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, Point(56));
		CHECK(GetFocus() == Split.GetHandle());
		NativeSendMessage(GetFocus(), WM_KEYDOWN, VK_ESCAPE, 0);
		CHECK(!GetCapture());
		CHECK(Split.SplitterDistance == 61 && Commits == Before + 1);
		CheckPanePixels(Split.GetHandle());
	}
	Split.SplitterDistance = 74;
	const auto CursorAt = [&](HWND Hit, POINT Client)
	{
		const auto Position = GetMessagePos();
		RECT Outer{};
		GetWindowRect(Form.GetHandle(), &Outer);
		ClientToScreen(Split.GetHandle(), &Client);
		CHECK(SetWindowPos(Form.GetHandle(), nullptr, Outer.left + static_cast<short>(LOWORD(Position)) - Client.x,
			Outer.top + static_cast<short>(HIWORD(Position)) - Client.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE));
		const auto Previous = SetCursor(LoadCursorW(nullptr, IDC_ARROW));
		NativeSendMessage(Split.GetHandle(), WM_SETCURSOR, reinterpret_cast<WPARAM>(Hit), MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
		return SetCursor(Previous);
	};
	const auto Cursor = LoadCursorW(nullptr, IDC_SIZENS);
	const POINT Grip{ 4, Px(Split.SplitterDistance + 1) };
	CHECK(CursorAt(Split.GetHandle(), Grip) == Cursor);
	CHECK(CursorAt(Split.Panel1.GetHandle(), { 4, 4 }) != Cursor);
	CHECK(CursorAt(Child.GetHandle(), { 4, Grip.y + Px(12) }) != Cursor);
	CHECK(CursorAt(Split.GetHandle(), { 4, 4 }) != Cursor);
	Split.IsSplitterFixed = true;
	CHECK(CursorAt(Split.GetHandle(), Grip) != Cursor);
	Drag(40);
	CHECK(Split.SplitterDistance == 74 && !Lease.App().GetLastException());
	Split.IsSplitterFixed = false;
	auto& First = Split.Panel1.Create<TButton>();
	First.Name = "First";
	First.SetParent(&Split.Panel1);
	First.Align = TAlign::Client;
	const auto Original = Child.GetHandle();
	const auto FullClient = [&](TPanel& Panel)
	{
		RECT Client{};
		CHECK(GetClientRect(Split.GetHandle(), &Client));
		const TPixelBounds Bounds{ 0, 0, Client.right, Client.bottom };
		CHECK(Panel.GetNativeBounds() == Bounds && IsWindowVisible(Panel.GetHandle()));
	};
	const auto Before = Commits;
	NativeSendMessage(Split.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(Grip.x, Grip.y));
	NativeSendMessage(Split.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(4, Px(54)));
	CHECK(GetCapture() == Split.GetHandle());
	Split.Panel1Collapsed = true;
	CHECK(GetCapture() != Split.GetHandle() && !IsWindowVisible(First.GetHandle()) && GetFocus() == Original);
	NativeSendMessage(Split.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(4, Px(54)));
	CHECK(CursorAt(Split.GetHandle(), Grip) != Cursor && Split.SplitterDistance == 74 && Commits == Before);
	FullClient(Split.Panel2);
	CHECK(ChildWindowFromPointEx(Split.GetHandle(), { 4, Px(54) }, CWP_SKIPINVISIBLE) == Split.Panel2.GetHandle());
	Split.Panel2Collapsed = true;
	CHECK(!Split.Panel1Collapsed && Split.Panel2Collapsed && GetFocus() == First.GetHandle());
	CHECK(!IsWindowVisible(Original) && Child.GetParent() == &Split.Panel2 && Split.Panel2.Visible);
	Split.Panel1Collapsed = false;
	CHECK(Split.Panel2Collapsed);
	Split.SetGeometry(TChildGeometry{ { 0, 0 }, 260, 200 });
	FullClient(Split.Panel1);
	CHECK(Split.SplitterDistance == 74);
	Split.Panel2Collapsed = false;
	CHECK(
		IsWindowVisible(Original) && Child.GetHandle() == Original && Split.SplitterDistance == 74 && Split.Panel2.GetNativeBounds()->Top == Px(80));
	Split.Orientation = TSplitOrientation::Vertical;
	Split.Panel1Collapsed = true;
	Split.SetGeometry(TChildGeometry{ { 0, 0 }, 100, 120 });
	FullClient(Split.Panel2);
	CHECK(GetFocus() == Original && Split.SplitterDistance == 74);
	Split.Panel1Collapsed = false;
	CHECK(Split.SplitterDistance == 54 && Split.Panel1.GetNativeBounds()->Width == Px(54) && Commits == Before);
	CHECK(!Lease.App().GetLastException());
}

void SplitterResizeStyles()
{
	::DclTests::OnPrivateDesktop(
		[]
		{
			CheckSplitContainer();
			CheckLiveSplitterPaint(TAlign::Left);
			CheckLiveSplitterPaint(TAlign::Top);
			for (const auto Style : { TResizeStyle::Line, TResizeStyle::Pattern, TResizeStyle::None })
				CheckSplitterDragDamage(Style);
			return 0;
		});
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	Form.Name = "SplitForm";
	auto& Edge = Form.Create<TPanel>();
	Edge.Name = "Edge";
	Edge.Parent = &Form;
	Edge.Align = TAlign::Left;
	Edge.MinWidth = 80;
	Edge.SetGeometry(TChildGeometry{ { 0, 0 }, 150, 100 });
	auto& Client = Form.Create<TPanel>();
	Client.Name = "ClientPanel";
	Client.Parent = &Form;
	Client.Align = TAlign::Client;
	Client.MinWidth = 70;
	auto& Split = Form.Create<TSplitter>();
	Split.Name = "Split";
	Split.Parent = &Form;
	Split.LayoutOrder = 1;
	Split.SetPanes(TComponentRef<TControl>(Edge), TComponentRef<TControl>(Client));
	const auto Save = [&]
	{
		return WriteForm(CaptureForm(Form).GetDocument(), GetBuiltinFormComponents()->GetCatalog());
	};
	CHECK(Split.ResizeStyle == TResizeStyle::Line && Save().find("ResizeStyle") == std::string::npos);
	Split.ResizeStyle = TResizeStyle::Update;
	{
		auto Loaded = LoadForm(Lease.Ui(), Save());
		CHECK(dynamic_cast<TSplitter&>(*Loaded.GetRoot().FindComponent("Split")).ResizeStyle == TResizeStyle::Update);
	}
	unsigned Moved = 0;
	Split.GetOnMoved().BindRuntime(Form,
		[&](TComponent&)
		{
			++Moved;
		});
	Form.Realize();
	const HWND Window = Split.GetHandle();
	const auto Width = [&]
	{
		return Edge.GetNativeBounds()->Width;
	};
	const int Initial = Width();
	const int Minimum = NativeLength(Edge, 80);
	const int Travel = NativeLength(Edge, 20);
	const int Start = Split.GetNativeBounds()->Left + 2;
	const auto Pointer = [&](UINT Message, int Delta)
	{
		const int X = Start + Delta - Split.GetNativeBounds()->Left;
		NativeSendMessage(Window, Message, Message == WM_LBUTTONUP ? 0 : MK_LBUTTON, MAKELPARAM(X, 2));
	};
	Pointer(WM_LBUTTONDOWN, 0);
	Pointer(WM_MOUSEMOVE, Travel);
	CHECK(Split.GetIsResizing() && !Detail::TLayoutTestAccess::Observe(Split).Ghost && Width() == Initial + Travel && Moved == 1);
	Pointer(WM_MOUSEMOVE, -Initial);
	CHECK(Width() == Minimum && Moved == 2);
	Pointer(WM_MOUSEMOVE, -Initial - Travel);
	CHECK(Width() == Minimum && Moved == 2);
	NativeSendMessage(Window, WM_KEYDOWN, VK_ESCAPE, 0);
	CHECK(!Split.GetIsResizing() && Width() == Initial && Moved == 3);
	Split.ResizeStyle = TResizeStyle::None;
	Pointer(WM_LBUTTONDOWN, 0);
	Pointer(WM_MOUSEMOVE, Travel);
	CHECK(Width() == Initial && Moved == 3 && !Detail::TLayoutTestAccess::Observe(Split).Ghost);
	Pointer(WM_LBUTTONUP, Travel);
	CHECK(Width() == Initial + Travel && Moved == 4);
	Split.ResizeStyle = TResizeStyle::Pattern;
	Pointer(WM_LBUTTONDOWN, Travel);
	Pointer(WM_MOUSEMOVE, 0);
	const auto Ghost = Detail::TLayoutTestAccess::Observe(Split).Ghost;
	CHECK(Ghost && (GetWindowLongPtrW(Ghost, GWL_STYLE) & WS_VISIBLE));
	TPaintedMemoryDc Guide(5, 5);
	NativeSendMessage(Ghost, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Guide.Get()), PRF_CLIENT);
	CHECK(Guide.Pixel(1, 1) != Guide.Pixel(2, 1) && Guide.Pixel(1, 1) == Guide.Pixel(2, 2));
	NativeSendMessage(Window, WM_KEYDOWN, VK_ESCAPE, 0);
	CHECK(!Split.GetIsResizing() && Width() == Initial + Travel && Moved == 4 && !Lease.App().GetLastException());
	unsigned Offers = 0;
	Split.GetOnCanResize().BindRuntime(Form,
		[&](TComponent& Sender, int& Extent, bool& Allow)
		{
			CHECK(&Sender == &Split && Allow);
			++Offers;
			Allow = Extent >= 150;
			Extent = 160;
		});
	Pointer(WM_LBUTTONDOWN, Travel);
	Pointer(WM_MOUSEMOVE, 0);
	CHECK(Split.GetProposedExtent() == 160 && Width() == Initial + Travel);
	Pointer(WM_MOUSEMOVE, -Travel);
	CHECK(Split.GetProposedExtent() == 160 && Offers == 2);
	Pointer(WM_LBUTTONUP, -Travel);
	CHECK(Offers == 2 && Width() == NativeLength(Edge, 160) && Moved == 5);
	NativeSendMessage(Window, WM_KEYDOWN, VK_HOME, 0);
	CHECK(Offers == 3 && Width() == NativeLength(Edge, 160) && Moved == 5);
	Split.ResizeStyle = TResizeStyle::Update;
	Pointer(WM_LBUTTONDOWN, NativeLength(Edge, 10));
	Pointer(WM_MOUSEMOVE, -Travel);
	Pointer(WM_LBUTTONUP, -Travel);
	CHECK(Offers == 4 && Width() == NativeLength(Edge, 160) && Moved == 5);
	Split.GetOnCanResize().BindRuntime(Form,
		[&](TComponent&, int&, bool&)
		{
			Split.CancelResize();
		});
	Pointer(WM_LBUTTONDOWN, NativeLength(Edge, 10));
	Pointer(WM_MOUSEMOVE, Travel);
	CHECK(!Split.GetIsResizing() && Width() == NativeLength(Edge, 160) && !Lease.App().GetLastException());
}

class THintCells final : public TCustomControl
{
public:
	using TCustomControl::TCustomControl;
	using TControl::RefreshHint;
	std::wstring Second = L"B";
	std::optional<std::int64_t> SecondKey;
	mutable unsigned Queries = 0;

protected:
	std::optional<TControlHint> GetHintAt(TPixelPoint Point) const override
	{
		++Queries;
		if (Point.X < 20)
			return TControlHint{ L"A|First", { 0, 0, 20, 20 } };
		if (Point.X < 40 && !Second.empty())
			return TControlHint{ Second + L"|Second", { 20, 0, 20, 20 }, TPixelPoint{ 123, 87 }, SecondKey };
		return std::nullopt;
	}
};

void ControlHintAreas()
{
	TUiContext Ui;
	TApplication App(Ui);
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& Form = *Root;
	auto& Cells = Form.Create<THintCells>();
	Cells.Parent = &Form;
	Cells.SetGeometry(TChildGeometry{ { 16, 8 }, 80, 40 });
	Cells.ShowHint = true;
	auto& Graph = Form.Create<TTrendGraph>();
	Graph.Parent = &Form;
	Graph.SetGeometry(TChildGeometry{ { 112, 8 }, 80, 40 });
	Graph.Hint = L"Graph";
	Graph.ShowHint = true;
	Form.Show(SW_SHOWNOACTIVATE);
	App.HintPause = 60000;
	App.HintShortPause = 0;
	std::vector<std::wstring> Shown;
	App.GetOnShowHint().BindRuntime(Cells,
		[&](TComponent&, std::wstring& Text, bool&)
		{
			Shown.push_back(Text);
		});
	const auto Move = [&](int X)
	{
		NativeSendMessage(Cells.GetHandle(), WM_MOUSEMOVE, 0, MAKELPARAM(X, 6));
	};
	const auto Hover = [&](int X)
	{
		NativeSendMessage(Cells.GetHandle(), WM_MOUSEHOVER, 0, MAKELPARAM(X, 6));
	};
	Move(5);
	const auto Receivers = TimerReceivers();
	if (Receivers.size() != 1)
		throw std::logic_error("Expected a single application hint timer receiver");
	const auto Receiver = *Receivers.begin();
	const auto DispatchTimer = [&]
	{
		auto Message = NextTimerMessage(Receiver);
		DispatchMessageW(&Message);
	};
	const auto Waiting = [&]
	{
		MSG Timer{};
		return !PeekMessageW(&Timer, Receiver, WM_TIMER, WM_TIMER, PM_NOREMOVE);
	};
	CHECK(App.Hint == L"First" && Shown.empty());
	Move(26);
	CHECK(App.Hint == L"Second" && Shown.empty() && Waiting());
	Move(5);
	CHECK(App.Hint == L"First" && Shown.empty() && Waiting());
	Hover(5);
	const auto Window = FindWindowExW(nullptr, nullptr, TOOLTIPS_CLASSW, nullptr);
	const auto Position = [&]() -> std::optional<TPixelPoint>
	{
		RECT Bounds{};
		if (!IsWindowVisible(Window) || !GetWindowRect(Window, &Bounds))
			return std::nullopt;
		return TPixelPoint{ Bounds.left, Bounds.top };
	};
	const auto First = Position();
	CHECK(First && Shown.size() == 1 && Shown.back() == L"A");
	const auto Queries = Cells.Queries;
	Move(13);
	CHECK(Position() == First && Cells.Queries == Queries && Shown.size() == 1);
	Move(26);
	CHECK(App.Hint == L"Second" && (Position() == TPixelPoint{ 123, 87 }) && Shown.size() == 2 && Shown.back() == L"B");

	struct TRefreshTraffic
	{
		unsigned Updates = 0, Removes = 0, Activations = 0;

		static LRESULT CALLBACK Observe(HWND Tip, UINT Message, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR Data)
		{
			auto& Count = *reinterpret_cast<TRefreshTraffic*>(Data);
			Count.Updates += Message == TTM_UPDATETIPTEXTW;
			Count.Removes += Message == TTM_DELTOOLW;
			Count.Activations += Message == TTM_TRACKACTIVATE;
			return DefSubclassProc(Tip, Message, W, L);
		}
	} Traffic;

	CHECK(SetWindowSubclass(Window, TRefreshTraffic::Observe, 1, reinterpret_cast<DWORD_PTR>(&Traffic)));
	Cells.Second = L"Updated";
	Cells.RefreshHint();
	CHECK(Position() && Shown.size() == 3 && Shown.back() == L"Updated");
	CHECK(Traffic.Updates == 1 && Traffic.Removes == 0 && Traffic.Activations == 0);
	std::array<wchar_t, 128> Text{};
	TOOLINFOW Tool{ sizeof(Tool) };
	Tool.hwnd = Cells.GetHandle();
	Tool.uId = 1;
	Tool.lpszText = Text.data();
	SendMessageW(Window, TTM_GETTEXTW, Text.size(), reinterpret_cast<LPARAM>(&Tool));
	CHECK(std::wstring_view(Text.data()) == L"Updated");
	CHECK(RemoveWindowSubclass(Window, TRefreshTraffic::Observe, 1));
	Cells.Second.clear();
	Cells.RefreshHint();
	CHECK(!Position() && App.Hint.empty());
	Cells.Second = L"Restored";
	Cells.RefreshHint();
	CHECK(!Position() && Waiting());
	Hover(26);
	CHECK(Position() && Shown.size() == 4 && Shown.back() == L"Restored");
	Move(56);
	CHECK(!Position() && App.Hint.empty());

	App.HintHidePause = USER_TIMER_MINIMUM;
	Move(5);
	CHECK(!Position() && Waiting());
	Hover(5);
	const auto Expire = [&]
	{
		DispatchTimer();
		CHECK(!Position());
	};
	CHECK(Position() && Shown.back() == L"A");
	Expire();
	Cells.RefreshHint();
	Move(8);
	Hover(8);
	CHECK(!Position() && Shown.size() == 5);
	Move(26);
	CHECK(Position() && Shown.size() == 6 && Shown.back() == L"Restored");
	auto OriginalExpiry = NextTimerMessage(Receiver);
	Cells.Second = L"Before expiry";
	Cells.RefreshHint();
	CHECK(Position() && Shown.back() == L"Before expiry");
	DispatchMessageW(&OriginalExpiry);
	CHECK(!Position());
	Cells.Second = L"Refreshed";
	Cells.RefreshHint();
	CHECK(!Position() && Shown.size() == 7);
	Hover(26);
	CHECK(!Position() && Shown.size() == 7);
	NativeSendMessage(Cells.GetHandle(), WM_MOUSELEAVE, 0, 0);
	Move(26);
	CHECK(!Position() && Waiting());
	Hover(26);
	CHECK(Position() && Shown.size() == 8 && Shown.back() == L"Refreshed");
	Expire();
	App.HintShortPause = USER_TIMER_MINIMUM;
	NativeSendMessage(Graph.GetHandle(), WM_MOUSEMOVE, 0, MAKELPARAM(4, 4));
	CHECK(!Position());
	DispatchTimer();
	CHECK(Position() && Shown.size() == 9 && Shown.back() == L"Graph" && !App.GetLastException());
	App.HintShortPause = 60000;
	Move(5);
	Hover(5);
	CHECK(Position() && Shown.back() == L"A");
	const auto Original = Cells.GetGeometry();
	auto Moved = std::get<TChildGeometry>(Original);
	Moved.Position.X -= PixelsToLogical(TPixelSize{ 22, 0 }, *Cells.GetWindowDpi()).Width;
	Cells.SetGeometry(Moved);
	Cells.RefreshHint();
	CHECK(!Position() && App.Hint == L"Second");
	Hover(27);
	CHECK(Position() && Shown.back() == L"Refreshed");
	App.HintShortPause = USER_TIMER_MINIMUM;
	Cells.SecondKey = 10;
	Cells.RefreshHint();
	Traffic = {};
	CHECK(SetWindowSubclass(Window, TRefreshTraffic::Observe, 1, reinterpret_cast<DWORD_PTR>(&Traffic)));
	Cells.Second = L"Updated item";
	Cells.RefreshHint();
	CHECK(Position() && Traffic.Updates == 1 && !Traffic.Activations && !Traffic.Removes);
	Cells.SecondKey = 11;
	Cells.RefreshHint();
	CHECK(!Position() && Traffic.Removes == 1 && Traffic.Activations == 1);
	DispatchTimer();
	CHECK(Position() && Shown.back() == L"Updated item");
	Expire();
	const auto AfterExpiry = Shown.size();
	Cells.Second = L"Latest item";
	Cells.RefreshHint();
	CHECK(!Position() && Shown.size() == AfterExpiry);
	Cells.SecondKey = 12;
	Cells.RefreshHint();
	CHECK(!Position());
	DispatchTimer();
	CHECK(Position() && Shown.size() == AfterExpiry + 1 && Shown.back() == L"Latest item");
	CHECK(RemoveWindowSubclass(Window, TRefreshTraffic::Observe, 1));
}

void SharedControls()
{
	::DclTests::OnPrivateDesktop(
		[]
		{
			ControlHintAreas();
			return 0;
		});
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	auto& App = Lease.App();
	auto& Host = Root.Create<TPanel>();
	Host.Parent = &Root;
	Host.SetGeometry(TChildGeometry{ { 0, 0 }, 200, 100 });
	auto& Child = Root.Create<TPanel>();
	Child.Parent = &Host;
	Child.SetGeometry(TChildGeometry{ { 20, 10 }, 60, 25 });
	Child.Anchors = TAnchors::Left | TAnchors::Right | TAnchors::Bottom;
	Child.MaxWidth = 90;
	Child.Hint = L"Preview|Preview the selected document";
	Host.ShowHint = true;
	Root.Realize();
	const auto Dpi = *Host.GetWindowDpi();
	Host.SetGeometry(TChildGeometry{ { 0, 0 }, 250, 125 });
	const auto Bounds = *Child.GetNativeBounds();
	CHECK((Bounds == LogicalToPixels(TLogicalBounds{ 20, 35, 90, 25 }, Dpi)));
	Host.SetGeometry(TChildGeometry{ { 0, 0 }, 200, 100 });
	CHECK((*Child.GetNativeBounds() == LogicalToPixels(TLogicalBounds{ 20, 10, 60, 25 }, Dpi)));
	Child.Cursor = TCursor::Hand;
	const auto W = Child.GetHandle();
	const auto NativeCursor = [&]
	{
		SendMessageW(W, WM_SETCURSOR, reinterpret_cast<WPARAM>(W), MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
		return ::GetCursor();
	};
	CHECK(NativeCursor() == LoadCursorW(nullptr, IDC_HAND));
	App.Screen.Cursor = TCursor::Wait;
	CHECK(NativeCursor() == LoadCursorW(nullptr, IDC_WAIT));
	App.Screen.Cursor = TCursor::Default;
	int Changes = 0, Shows = 0;
	App.GetOnHint().BindRuntime(Root,
		[&](TComponent&)
		{
			++Changes;
		});
	App.GetOnShowHint().BindRuntime(Root,
		[&](TComponent&, std::wstring& Text, bool& Allow)
		{
			++Shows;
			CHECK(Text == L"Preview" && Allow);
			Allow = false;
		});
	SendMessageW(W, WM_MOUSEMOVE, 0, MAKELPARAM(4, 4));
	SendMessageW(W, WM_MOUSEHOVER, 0, MAKELPARAM(4, 4));
	CHECK(Child.ShowHint && Shows == 1 && Changes == 1 && App.Hint == L"Preview the selected document");
	SendMessageW(W, WM_MOUSELEAVE, 0, 0);
	CHECK(Changes == 2 && App.Hint.empty());
	Child.ShowHint = false;
	CHECK(!Child.ParentShowHint && !Child.ShowHint);
	auto& Book = Root.Create<TNotebook>();
	Book.Parent = &Root;
	auto& Page = Book.AddPage(L"Details");
	Book.Realize();
	int Clicks = 0;
	Page.GetOnClick().BindRuntime(Root,
		[&](TComponent&)
		{
			++Clicks;
		});
	SendMessageW(Page.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(5, 5));
	SendMessageW(Page.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(5, 5));
	CHECK(Clicks == 1);
}
