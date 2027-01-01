void VerifyScrolling(TWorkbenchForm& Root, TLoadedForm& Loaded, const TFormClassCatalog& Catalog)
{
	auto& View = RangeNamed<TScrollBox>(Loaded, "Viewport");
	auto& Tools = RangeNamed<TToolBar>(Loaded, "Tools");
	auto& Status = RangeNamed<TStatusBar>(Loaded, "Status");
	const auto Original = std::get<TFormGeometry>(Root.GetGeometry());
	const auto Source = WriteForm(CaptureForm(Loaded).GetDocument(), Catalog);
	Require(View.GetParent() == &Root && Tools.GetParent() == &Root && Status.GetParent() == &Root && View.GetAlign() == TAlign::Client,
		"Scrolling body or pinned chrome parent differs");
	const auto Dpi = *Root.GetWindowDpi();
	RECT Outer{}, Client{};
	Require(GetWindowRect(Root.GetHandle(), &Outer) && GetClientRect(Root.GetHandle(), &Client), "Native root frame missing");
	const TPixelSize Frame{ Outer.right - Outer.left - Client.right, Outer.bottom - Outer.top - Client.bottom };
	std::vector<TLogicalSize> Sizes;
	for (const int Height : { 1040, 960 })
		Sizes.push_back(DclWorkbench::FitClientToWorkArea(Original.ClientSize, { 1920, Height }, Frame, Dpi));
	Sizes.push_back({ 320, 240 });
	for (const auto Size : Sizes)
	{
		Root.SetGeometry(TFormGeometry{ Original.DesktopPosition, Size });
		RECT RootClient{};
		Require(GetClientRect(Root.GetHandle(), &RootClient) != FALSE, "Resized root client missing");
		const auto Top = *Tools.GetNativeBounds(), Bottom = *Status.GetNativeBounds(), Body = *View.GetNativeBounds();
		Require(Top.Top == 0 && Bottom.Top + Bottom.Height == RootClient.bottom && Body.Top == Top.Height && Body.Top + Body.Height == Bottom.Top &&
				Body.Left == 0 && Body.Width == RootClient.right,
			"Pinned chrome/client viewport alignment differs");
		for (const auto* Name : { "Content", "BoundInspector", "ApplicationRows", "Meter", "Features", "RangeTrack", "RangeProgress", "SpinBuddy",
				 "RangeSpin", "PaintCanvas", "PaintEdge", "ShapeSample", "PictureSample", "ScrollBarSample", "PagerSample" })
		{
			auto& C = RangeNamed<TControl>(Loaded, Name);
			Require(C.GetParent() == &View, "Authored body peer parent differs");
			const auto Geometry = C.GetGeometry();
			View.ScrollInView(C);
			const auto B = *C.GetNativeBounds();
			RECT ViewClient{};
			Require(GetClientRect(View.GetHandle(), &ViewClient) != FALSE, "Viewport client missing");
			Require(B.Left < ViewClient.right && B.Top < ViewClient.bottom && B.Left + B.Width > 0 && B.Top + B.Height > 0,
				"ScrollInView did not reach an authored body control");
			if (B.Width <= ViewClient.right)
				Require(B.Left >= 0 && B.Left + B.Width <= ViewClient.right, "Fitting child not horizontally revealed");
			else
				Require(B.Left == 0, "Oversized child leading horizontal edge differs");
			if (B.Height <= ViewClient.bottom)
				Require(B.Top >= 0 && B.Top + B.Height <= ViewClient.bottom, "Fitting child not vertically revealed");
			else
				Require(B.Top == 0, "Oversized child leading vertical edge differs");
			Require(C.GetGeometry() == Geometry, "View navigation changed authored geometry");
			Require(*Tools.GetNativeBounds() == Top && *Status.GetNativeBounds() == Bottom, "Scrolling moved pinned chrome");
		}
	}
	Root.SetGeometry(Original);
	View.SetScrollOffset({ 0, 0 });
	Require(WriteForm(CaptureForm(Loaded).GetDocument(), Catalog) == Source, "Viewport navigation changed saved geometry or properties");
	std::printf(
		"WORKBENCH_SCROLLING native_dpi=%u requested_work_areas=1920x1040,1920x960 physical_work_area_certified=0 smaller_client=320x240 peers=15 reveal=real chrome=pinned source=unchanged\n",
		Dpi.Value);
}

void VerifyScrollBar(TWorkbenchForm& Root, TLoadedForm& Loaded, const TFormClassCatalog& Catalog)
{
	auto& View = RangeNamed<TScrollBox>(Loaded, "Viewport");
	auto& Bar = RangeNamed<TScrollBar>(Loaded, "ScrollBarSample");
	const auto Source = WriteForm(CaptureForm(Loaded).GetDocument(), Catalog);
	Require(Bar.GetParent() == &View && Bar.GetOwner() == &Root && Bar.GetKind() == TScrollBarKind::Horizontal,
		"Authored scroll bar relation or kind differs");
	Require(Bar.GetMin() == -20 && Bar.GetMax() == 400 && Bar.GetPageSize() == 40 && Bar.GetSmallChange() == 4 && Bar.GetLargeChange() == 30 &&
			Bar.GetConfiguredPosition() == 120 && Bar.GetPosition() == 120 && Bar.GetPositionLimit() == 361,
		"Authored scroll bar range differs");
	SCROLLINFO Info{ sizeof(Info), SIF_ALL };
	Require(SendMessageW(Bar.GetHandle(), SBM_GETSCROLLINFO, 0, reinterpret_cast<LPARAM>(&Info)) != FALSE && Info.nMin == -20 && Info.nMax == 400 &&
			Info.nPage == 40u && Info.nPos == 120,
		"Native scroll bar projection differs");
	Require((GetWindowLongPtrW(Bar.GetHandle(), GWL_STYLE) & SBS_VERT) == 0, "Native scroll bar direction differs");
	const auto Offset = View.GetScrollOffset();
	const auto Scrolls = Root.Calls("ScrollBarSample_OnScroll"), Changes = Root.Calls("ScrollBarSample_OnChange");
	const auto Send = [&](WORD Code)
	{
		SendMessageW(View.GetHandle(), WM_HSCROLL, MAKEWPARAM(Code, 0), reinterpret_cast<LPARAM>(Bar.GetHandle()));
	};
	Send(SB_PAGEDOWN);
	Require(Bar.GetPosition() == 150 && Bar.GetConfiguredPosition() == 120 && Root.LastScroll == TScrollCode::PageDown &&
			Root.Calls("ScrollBarSample_OnScroll") == Scrolls + 1 && Root.Calls("ScrollBarSample_OnChange") == Changes + 1,
		"Scroll bar page input or callbacks differ");
	Info = { sizeof(Info), SIF_POS };
	Require(SendMessageW(Bar.GetHandle(), SBM_GETSCROLLINFO, 0, reinterpret_cast<LPARAM>(&Info)) != FALSE && Info.nPos == 150,
		"Native scroll bar current position differs");
	Send(SB_ENDSCROLL);
	Require(Bar.GetPosition() == 150 && Root.LastScroll == TScrollCode::EndScroll && Root.Calls("ScrollBarSample_OnScroll") == Scrolls + 2 &&
			Root.Calls("ScrollBarSample_OnChange") == Changes + 1,
		"Scroll bar end notification differs");
	Require(View.GetScrollOffset() == Offset, "Child scroll bar notification scrolled the viewport");
	Bar.SetPosition(120);
	Require(
		Bar.GetPosition() == 120 && Root.Calls("ScrollBarSample_OnScroll") == Scrolls + 2 && Root.Calls("ScrollBarSample_OnChange") == Changes + 1,
		"Programmatic scroll bar position called handlers");
	Require(WriteForm(CaptureForm(Loaded).GetDocument(), Catalog) == Source, "Scroll bar input changed saved properties");
	std::puts(
		"WORKBENCH_SCROLL_BAR kind=horizontal limit=361 page_input=150 callbacks=scroll,change end_scroll=scroll_only viewport=unchanged source=unchanged");
}

void VerifyScrollBarValues(TWorkbenchForm& Root, TLoadedForm& Loaded, const TFormClassCatalog& Catalog)
{
	using V = TControlScrollBarValue;
	auto& View = RangeNamed<TScrollBox>(Loaded, "Viewport");
	const auto Source = WriteForm(CaptureForm(Loaded).GetDocument(), Catalog);
	Require(
		Root.GetAutoScroll() && Root.GetHorzScrollBar() == (V{ 16, 4, 0, true, false }) && Root.GetVertScrollBar() == (V{ 24, 6, 0, true, false }),
		"Authored form scroll bar values differ");
	Require(View.GetAutoScroll() && View.GetHorzScrollBar() == (V{ 16, 0, 0, true, true }) && View.GetVertScrollBar() == (V{ 8, 0, 0, true, true }),
		"Authored viewport scroll bar values differ");
	// Both form axes are hidden, so the AutoScroll form shows no bars and keeps its origin.
	Require(!(GetWindowLongPtrW(Root.GetHandle(), GWL_STYLE) & (WS_HSCROLL | WS_VSCROLL)) && Root.GetScrollOffset() == TLogicalPoint{},
		"Hidden form scroll bar axes differ");
	Require(WriteForm(CaptureForm(Loaded).GetDocument(), Catalog) == Source, "Scroll bar value checks changed saved properties");
	std::puts("WORKBENCH_SCROLL_BAR_VALUES form=autoscroll_hidden_axes viewport=members source=unchanged");
}

void VerifyPageScroller(TWorkbenchForm& Root, TLoadedForm& Loaded, const TFormClassCatalog& Catalog)
{
	auto& View = RangeNamed<TScrollBox>(Loaded, "Viewport");
	auto& Pager = RangeNamed<TPageScroller>(Loaded, "PagerSample");
	auto& Content = RangeNamed<TPanel>(Loaded, "PagerContent");
	const auto Source = WriteForm(CaptureForm(Loaded).GetDocument(), Catalog);
	Require(Pager.GetParent() == &View && Content.GetParent() == &Pager && Pager.GetControl().Get() == &Content,
		"Authored page scroller relation differs");
	Require(Pager.GetOrientation() == TRangeOrientation::Horizontal && Pager.GetButtonSize() == 16 && Pager.GetMargin() == 2 &&
			Pager.GetAutoScroll() && !Pager.GetDragScroll(),
		"Authored page scroller configuration differs");
	const auto Dpi = *Pager.GetWindowDpi();
	const auto Pixels = [&](int Logical)
	{
		return LogicalToPixels(TLogicalSize{ Logical, 0 }, Dpi).Width;
	};
	Require((GetWindowLongPtrW(Pager.GetHandle(), GWL_STYLE) & (PGS_HORZ | PGS_AUTOSCROLL | PGS_DRAGNDROP)) == (PGS_HORZ | PGS_AUTOSCROLL),
		"Native page scroller style differs");
	Require(GetParent(Content.GetHandle()) == Pager.GetHandle() &&
			static_cast<int>(SendMessageW(Pager.GetHandle(), PGM_GETBUTTONSIZE, 0, 0)) == Pixels(16) &&
			static_cast<int>(SendMessageW(Pager.GetHandle(), PGM_GETBORDER, 0, 0)) == Pixels(2),
		"Native page scroller projection differs");
	Require(Content.GetNativeBounds()->Width == Pixels(600), "Page scroller child extent differs");
	const auto Offset = View.GetScrollOffset();
	const auto Calls = Root.Calls("PagerSample_OnScroll");
	NMPGSCROLL Scroll{};
	Scroll.hdr.hwndFrom = Pager.GetHandle();
	Scroll.hdr.idFrom = static_cast<UINT_PTR>(GetDlgCtrlID(Pager.GetHandle()));
	Scroll.hdr.code = PGN_SCROLL;
	Scroll.iDir = PGF_SCROLLRIGHT;
	Scroll.iScroll = Pixels(8);
	SendMessageW(View.GetHandle(), WM_NOTIFY, Scroll.hdr.idFrom, reinterpret_cast<LPARAM>(&Scroll));
	Require(Root.Calls("PagerSample_OnScroll") == Calls + 1 && Root.LastPageScroll == TPageScrollDirection::Forward && Scroll.iScroll == Pixels(8),
		"Page scroller notification or callback differs");
	Pager.SetPosition(40);
	Require(Pager.GetPosition() == 40 && Root.Calls("PagerSample_OnScroll") == Calls + 1, "Programmatic page scroller position called handlers");
	Pager.SetPosition(0);
	Require(View.GetScrollOffset() == Offset, "Page scroller notification scrolled the viewport");
	Require(WriteForm(CaptureForm(Loaded).GetDocument(), Catalog) == Source, "Page scroller position changed saved properties");
	std::puts(
		"WORKBENCH_PAGE_SCROLLER control=adopted button=16 margin=2 style=autoscroll extent=authored notification=callback position=view_state viewport=unchanged source=unchanged");
}
