namespace Detail
{
	namespace
	{
		// A slide without a preferred dock size takes this fraction of the content.
		constexpr int DockSlideDivisor = 4;

		// The edge a pinned pane collapses to: the site edge nearest to the pane.
		// Ties go to the pane's long sides, so a column goes to the left or right.
		TAlign DockNearestEdge(RECT Pane, RECT Area)
		{
			using TCandidate = std::pair<TAlign, LONG>;
			const std::array<TCandidate, 4> Column{ { { TAlign::Left, Pane.left - Area.left }, { TAlign::Right, Area.right - Pane.right },
				{ TAlign::Bottom, Area.bottom - Pane.bottom }, { TAlign::Top, Pane.top - Area.top } } };
			const std::array<TCandidate, 4> Row{ { { TAlign::Bottom, Area.bottom - Pane.bottom }, { TAlign::Top, Pane.top - Area.top },
				{ TAlign::Left, Pane.left - Area.left }, { TAlign::Right, Area.right - Pane.right } } };
			const bool Tall = Pane.bottom - Pane.top >= Pane.right - Pane.left;
			const auto& Order = Tall ? Column : Row;
			return std::ranges::min_element(Order, {}, &TCandidate::second)->first;
		}

		TControl* DockStripTabAt(const TWinControl& Site, POINT P)
		{
			for (const auto& Strip : TDockingAccess::State(Site).Strips)
				for (const auto& Tab : Strip.Tabs)
					if (PtInRect(&Tab.Bounds, P))
						return Tab.Tool.Get();
			return nullptr;
		}

		// The slide frame's caption bar in frame client coordinates.
		RECT DockSlideBar(const TWinControl& Site, const TControl& Tool)
		{
			const auto& S = TDockingAccess::State(Site);
			RECT Bar = DockSlideParts(S.SlideRect, TDockingAccess::State(Tool).AutoHide, *Site.GetWindowDpi()).Bar;
			OffsetRect(&Bar, -S.SlideRect.left, -S.SlideRect.top);
			return Bar;
		}
	} // namespace

	void TDockingAccess::SetAutoHide(TWinControl& Site, TControl& Tool, TAlign Edge)
	{
		// Pinning and unpinning act on the whole pane of the tool.
		for (const auto& Pane : DockPanes(State(Site).Entries))
			if (std::ranges::find(Pane.Members, &Tool) != Pane.Members.end())
				for (auto* Member : Pane.Members)
					State(*Member).AutoHide = Edge;
		Refresh(Site);
	}

	void TDockingAccess::SlideOut(TWinControl& Site, TControl& Tool, bool Sticky)
	{
		auto& Session = *Site.Session_;
		if (auto* Other = Session.DockSlideSite.Get(); Other && Other != &Site)
			Collapse(Session);
		auto& S = State(Site);
		S.SlideSticky = Sticky || (S.Slid.Get() == &Tool && S.SlideSticky);
		S.Slid = TComponentRef<TControl>(Tool);
		Session.DockSlideSite = TComponentRef<TWinControl>(Site);
		if (!S.SlideFrame)
		{
			const auto& Class = Session.AuxiliaryWindowClass(SlideFrameProc, TWindowClassKind::DockSlide);
			S.SlideFrame =
				CreateWindowExW(0, Class.Name(), L"", WS_CHILD | WS_CLIPSIBLINGS, 0, 0, 0, 0, Site.GetHandle(), nullptr, Class.Module(), &Site);
			if (!S.SlideFrame)
				NativeError("Create dock slide frame");
		}
		Refresh(Site);
	}

	void TDockingAccess::Collapse(TNativeSession& Session)
	{
		auto* Site = Session.DockSlideSite.Get();
		Session.DockSlideSite = {};
		if (!Site)
			return;
		State(*Site).Slid = {};
		Refresh(*Site);
	}

	void TDockingAccess::PlaceSlide(TWinControl& Site)
	{
		auto& S = State(Site);
		auto& Tool = *S.Slid.Get();
		const auto Dpi = *Site.GetWindowDpi();
		const RECT Inner = PaneArea(Site, Dpi);
		const auto Edge = State(Tool).AutoHide;
		const bool Horizontal = Edge == TAlign::Left || Edge == TAlign::Right;
		const LONG Length = Horizontal ? Inner.right - Inner.left : Inner.bottom - Inner.top;
		const int Desired = Horizontal ? Tool.GetLRDockWidth() : Tool.GetTBDockHeight();
		// A preferred dock size is the tool's size; the slide adds its edge.
		const LONG Border = DockPixels(DockSizer, Dpi);
		const LONG Extent = Desired ? std::min<LONG>(Length, DockPixels(Desired, Dpi) + Border) : Length / DockSlideDivisor;
		S.SlideRect = Inner;
		if (Edge == TAlign::Left)
			S.SlideRect.right = Inner.left + Extent;
		else if (Edge == TAlign::Right)
			S.SlideRect.left = Inner.right - Extent;
		else if (Edge == TAlign::Top)
			S.SlideRect.bottom = Inner.top + Extent;
		else
			S.SlideRect.top = Inner.bottom - Extent;
		// The slide frame lies over the panes, and the tool over the frame.
		if (!SetWindowPos(S.SlideFrame, HWND_TOP, S.SlideRect.left, S.SlideRect.top, S.SlideRect.right - S.SlideRect.left,
				S.SlideRect.bottom - S.SlideRect.top, SWP_NOACTIVATE | SWP_SHOWWINDOW))
			NativeError("Place dock slide frame");
		if (auto* Window = TControlAccess::Window(Tool); Window && Window->GetHandle())
			if (!SetWindowPos(Window->GetHandle(), HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE))
				NativeError("Raise dock slide");
		InvalidateRect(S.SlideFrame, nullptr, FALSE);
	}

	std::optional<LRESULT> TDockingAccess::AutoHideMessage(TWinControl& Host, HWND Window, UINT Msg, LPARAM L)
	{
		auto& Session = *Host.Session_;
		const POINT P{ GET_X_LPARAM(L), GET_Y_LPARAM(L) };
		const bool Pointer = Msg == WM_MOUSEMOVE || Msg == WM_MOUSEHOVER || Msg == WM_LBUTTONDOWN || Msg == WM_RBUTTONDOWN;
		auto* StripTool = Pointer && Window == Host.GetHandle() ? DockStripTabAt(Host, P) : nullptr;
		if (auto* Site = Session.DockSlideSite.Get())
		{
			auto& S = State(*Site);
			const auto* Slid = S.Slid.Get();
			bool Inside = false;
			for (const TControl* C = &Host; C && !Inside; C = C->GetParent())
				Inside = C == Slid;
			// Focus or a press elsewhere closes any slide; moving the pointer elsewhere closes a hover slide.
			if (Msg == WM_SETFOCUS && Inside)
				S.SlideSticky = true;
			const bool Away = !Inside && !StripTool;
			const bool Leaves = Msg == WM_SETFOCUS || Msg == WM_LBUTTONDOWN || Msg == WM_RBUTTONDOWN || (Msg == WM_MOUSEMOVE && !S.SlideSticky);
			if (Away && Leaves)
				Collapse(Session);
		}
		if (!StripTool)
			return {};
		if (Msg == WM_MOUSEMOVE)
		{
			TRACKMOUSEEVENT Track{ sizeof(Track), TME_HOVER, Window, HOVER_DEFAULT };
			TrackMouseEvent(&Track);
			return {};
		}
		if (Msg == WM_MOUSEHOVER || Msg == WM_LBUTTONDOWN)
		{
			SlideOut(Host, *StripTool, Msg == WM_LBUTTONDOWN);
			return 0;
		}
		return {};
	}

	// The slide frame draws the caption of the slid-out tool and the slide's edge.
	// A press on it keeps the slide; its caption buttons unpin or close the tool
	// when released over them.
	LRESULT CALLBACK TDockingAccess::SlideFrameProc(HWND W, UINT Message, WPARAM Word, LPARAM Data)
	{
		if (Message == WM_NCCREATE)
		{
			auto* Create = reinterpret_cast<CREATESTRUCTW*>(Data);
			SetWindowLongPtrW(W, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(Create->lpCreateParams));
		}
		auto* Site = reinterpret_cast<TWinControl*>(GetWindowLongPtrW(W, GWLP_USERDATA));
		if (!Site)
			return DefWindowProcW(W, Message, Word, Data);
		auto& S = State(*Site);
		auto* Tool = S.Slid.Get();
		const POINT P{ GET_X_LPARAM(Data), GET_Y_LPARAM(Data) };
		switch (Message)
		{
			case WM_NCDESTROY:
				SetWindowLongPtrW(W, GWLP_USERDATA, 0);
				if (S.SlideFrame == W)
					S.SlideFrame = nullptr;
				if (S.ChromeWindow == W)
				{
					S.ChromeWindow = nullptr;
					S.HotPart = {};
					S.PressedPart = {};
				}
				break;
			case WM_ERASEBKGND:
				return 1;
			case WM_PAINT:
			{
				const TNativePaintScope Paint(W);
				const auto Dc = Paint.GetDc();
				RECT Client{};
				GetClientRect(W, &Client);
				DockFill(Dc, Client, DockPalette().Background);
				if (Tool)
				{
					const auto Dpi = *Site->GetWindowDpi();
					PaintCaption(*Site, Dc, Dpi, W, DockSlideBar(*Site, *Tool), *Tool, false, S.Focused.Get() == Tool);
					RECT Body = DockSlideParts(S.SlideRect, TDockingAccess::State(*Tool).AutoHide, Dpi).Body;
					OffsetRect(&Body, -S.SlideRect.left, -S.SlideRect.top);
					PaintPaneFrame(Dc, Body, false, Dpi);
				}
				return 0;
			}
			case WM_MOUSEMOVE:
			{
				RECT Part{};
				if (Tool)
				{
					const auto Buttons = DockCaptionButtons(DockSlideBar(*Site, *Tool), *Site->GetWindowDpi());
					for (const auto& Button : { Buttons.Pin, Buttons.Close })
						if (PtInRect(&Button, P))
							Part = Button;
				}
				DockHover(S, W, P, Part);
				return 0;
			}
			case WM_MOUSELEAVE:
				DockHighlight(S, W, RECT{});
				return 0;
			case WM_CAPTURECHANGED:
				DockRelease(S, W);
				return 0;
			case WM_LBUTTONDOWN:
			{
				if (!Tool)
					return 0;
				S.SlideSticky = true;
				const auto Buttons = DockCaptionButtons(DockSlideBar(*Site, *Tool), *Site->GetWindowDpi());
				for (const auto& Button : { Buttons.Pin, Buttons.Close })
					if (PtInRect(&Button, P))
						DockPress(S, W, Button);
				return 0;
			}
			case WM_LBUTTONUP:
			{
				const RECT Pressed = DockRelease(S, W);
				if (!Tool || !PtInRect(&Pressed, P))
					return 0;
				const auto Session = Site->Session_;
				try
				{
					TDispatchScope Scope(Session->Context);
					const auto Buttons = DockCaptionButtons(DockSlideBar(*Site, *Tool), *Site->GetWindowDpi());
					if (EqualRect(&Pressed, &Buttons.Close))
						Tool->SetVisible(false);
					else
						SetAutoHide(*Site, *Tool, TAlign::None);
				}
				catch (...)
				{
					Session->Report(std::current_exception());
				}
				return 0;
			}
		}
		return DefWindowProcW(W, Message, Word, Data);
	}

	// The pointer highlights the caption buttons and tabs of a guided site. A
	// caption button acts when it is released over it: close hides the tool and
	// the pin collapses the pane to the nearest site edge.
	std::optional<LRESULT> TDockingAccess::ChromeMessage(TWinControl& Site, HWND Window, UINT Msg, LPARAM L)
	{
		if (Window != Site.GetHandle() || !Guided(Site))
			return {};
		auto& S = State(Site);
		const POINT P{ GET_X_LPARAM(L), GET_Y_LPARAM(L) };
		if (Msg == WM_MOUSEMOVE)
		{
			DockHover(S, Window, P, DockChromePartAt(S, P));
			return {};
		}
		if (Msg == WM_MOUSELEAVE)
		{
			DockHighlight(S, Window, RECT{});
			return {};
		}
		if (Msg == WM_CAPTURECHANGED)
		{
			DockRelease(S, Window);
			return {};
		}
		if (Msg == WM_LBUTTONDOWN)
		{
			for (const auto& View : S.Panes)
			{
				for (const auto& Button : { View.Pin, View.Close })
				{
					if (!PtInRect(&Button, P))
						continue;
					DockPress(S, Window, Button);
					return 0;
				}
			}
			return {};
		}
		if (Msg != WM_LBUTTONUP)
			return {};
		const RECT Pressed = DockRelease(S, Window);
		if (IsRectEmpty(&Pressed))
			return {};
		if (!PtInRect(&Pressed, P))
			return 0;
		for (const auto& View : S.Panes)
		{
			auto& Tool = *View.Tools[View.Active].Get();
			if (EqualRect(&View.Close, &Pressed))
			{
				Tool.SetVisible(false);
				return 0;
			}
			if (EqualRect(&View.Pin, &Pressed))
			{
				SetAutoHide(Site, Tool, DockNearestEdge(View.Bounds, S.LayoutArea));
				return 0;
			}
		}
		return 0;
	}
} // namespace Detail
