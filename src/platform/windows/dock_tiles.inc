namespace Detail
{
	namespace
	{
		// Pane chrome in 96-based units. The caption is as high as its buttons with
		// their gaps above and below, and a one-pixel border frames each pane.
		constexpr int DockCaptionTextGap = 4;
		constexpr int DockButton = 15;
		constexpr int DockButtonGapTop = 4;
		constexpr int DockButtonGapBottom = 3;
		constexpr int DockButtonGapRight = 5;
		constexpr int DockButtonGapBetween = 1;
		constexpr int DockCaption = DockButtonGapTop + DockButton + DockButtonGapBottom;
		constexpr int DockBorder = 1;
		constexpr int DockStrip = 24;
		constexpr int DockTabPadding = 8;
		constexpr int DockStripTabGap = 12;
		constexpr int DockStripLine = 6;
		constexpr int DockSizer = 4;
		// Caption button glyphs on a 15 by 15 grid of 96-based pixels; '#' marks a glyph pixel.
		using TDockGlyph = std::array<std::string_view, 15>;
		constexpr TDockGlyph DockCloseGlyph{ "...............", "...............", "...............", "....#......#...", ".....#....#....",
			"......#..#.....", ".......##......", ".......##......", "......#..#.....", ".....#....#....", "....#......#...", "...............",
			"...............", "...............", "..............." };
		// A pin standing upright: the tool is pinned in its pane.
		constexpr TDockGlyph DockPinnedGlyph{ "...............", "...............", ".....#####.....", ".....#..##.....", ".....#..##.....",
			".....#..##.....", ".....#..##.....", ".....#..##.....", "....#######....", ".......#.......", ".......#.......", ".......#.......",
			".......#.......", "...............", "..............." };
		// A pin lying on its side: the tool is auto-hidden.
		constexpr TDockGlyph DockUnpinnedGlyph{ "...............", "...............", "...............", "...............", "......#........",
			"......#######..", "......#.....#..", "..#####.....#..", "......#######..", "......#######..", "......#........", "...............",
			"...............", "...............", "..............." };
		using TDockFont = std::unique_ptr<std::remove_pointer_t<HFONT>, decltype(&DeleteObject)>;

		// Escapement 2700 draws text downward, for the tabs of side strips.
		TDockFont DockTextFont(TDpi Dpi, bool Caption, LONG Escapement = 0)
		{
			NONCLIENTMETRICSW Metrics{ sizeof(Metrics) };
			if (!SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(Metrics), &Metrics, 0, Dpi.GetValue()))
				NativeError("Dock pane font metrics");
			auto Face = Caption ? Metrics.lfSmCaptionFont : Metrics.lfMessageFont;
			Face.lfEscapement = Escapement;
			Face.lfOrientation = Escapement;
			TDockFont Font(CreateFontIndirectW(&Face), &DeleteObject);
			if (!Font)
				NativeError("Dock pane font");
			return Font;
		}

		struct TDockCaptionButtons
		{
			RECT Pin;
			RECT Close;
		};

		// The close button is the rightmost caption button and the pin lies to its
		// left; both are squares below the top gap of the bar.
		TDockCaptionButtons DockCaptionButtons(RECT Bar, TDpi Dpi)
		{
			const LONG Size = DockPixels(DockButton, Dpi);
			const LONG Top = Bar.top + DockPixels(DockButtonGapTop, Dpi);
			const LONG CloseRight = Bar.right - DockPixels(DockButtonGapRight, Dpi);
			const RECT Close{ std::max(Bar.left, CloseRight - Size), Top, std::max(Bar.left, CloseRight), Top + Size };
			const LONG PinRight = Close.left - DockPixels(DockButtonGapBetween, Dpi);
			const RECT Pin{ std::max(Bar.left, PinRight - Size), Top, std::max(Bar.left, PinRight), Top + Size };
			return { Pin, Close };
		}

		struct TDockSlideParts
		{
			RECT Bar;
			RECT Body;
			RECT Content;
		};

		// The tool's area in the body of a pane, the part below its caption: inside
		// the border on both sides and, when the pane has no tab strip, above the
		// border at the bottom.
		RECT DockPaneContent(RECT Body, bool Tabs, TDpi Dpi)
		{
			const LONG Border = DockPixels(DockBorder, Dpi);
			Body.left = std::min(Body.right, Body.left + Border);
			Body.right = std::max(Body.left, Body.right - Border);
			if (!Tabs)
				Body.bottom = std::max(Body.top, Body.bottom - Border);
			return Body;
		}

		// Draws the border of a pane body around its tool.
		void PaintPaneFrame(HDC Dc, RECT Body, bool Tabs, TDpi Dpi)
		{
			const auto Color = DockPalette().PaneBorder;
			const LONG Border = DockPixels(DockBorder, Dpi);
			DockFill(Dc, RECT{ Body.left, Body.top, Body.left + Border, Body.bottom }, Color);
			DockFill(Dc, RECT{ Body.right - Border, Body.top, Body.right, Body.bottom }, Color);
			if (!Tabs)
				DockFill(Dc, RECT{ Body.left, Body.bottom - Border, Body.right, Body.bottom }, Color);
		}

		// A slide keeps an edge toward the panes it covers; inside it lie the caption
		// bar and, below the bar, the body with the tool. Edge is the site edge of
		// the slide's strip.
		TDockSlideParts DockSlideParts(RECT Slide, TAlign Edge, TDpi Dpi)
		{
			const LONG Border = DockPixels(DockSizer, Dpi);
			RECT Inner = Slide;
			if (Edge == TAlign::Left)
				Inner.right = std::max(Inner.left, Inner.right - Border);
			else if (Edge == TAlign::Right)
				Inner.left = std::min(Inner.right, Inner.left + Border);
			else if (Edge == TAlign::Top)
				Inner.bottom = std::max(Inner.top, Inner.bottom - Border);
			else
				Inner.top = std::min(Inner.bottom, Inner.top + Border);
			RECT Bar = Inner;
			Bar.bottom = std::min(Inner.bottom, Inner.top + DockPixels(DockCaption, Dpi));
			RECT Body = Inner;
			Body.top = Bar.bottom;
			return { Bar, Body, DockPaneContent(Body, false, Dpi) };
		}

		// Moves the pointer highlight to Part of Window, repainting what changes. The
		// highlight ends when the pointer leaves the window.
		void DockHighlight(TDockPlacement& S, HWND Window, RECT Part)
		{
			if (S.ChromeWindow == Window && EqualRect(&S.HotPart, &Part))
				return;
			if (S.ChromeWindow)
				InvalidateRect(S.ChromeWindow, &S.HotPart, TRUE);
			S.ChromeWindow = Window;
			S.HotPart = Part;
			if (IsRectEmpty(&Part))
				return;
			InvalidateRect(Window, &Part, TRUE);
			TRACKMOUSEEVENT Track{ sizeof(Track), TME_LEAVE, Window, 0 };
			TrackMouseEvent(&Track);
		}

		// The highlight follows the pointer; while a caption button is pressed, only
		// that button can be highlighted.
		void DockHover(TDockPlacement& S, HWND Window, POINT P, RECT Part)
		{
			if (S.ChromeWindow == Window && !IsRectEmpty(&S.PressedPart))
				Part = PtInRect(&S.PressedPart, P) ? S.PressedPart : RECT{};
			DockHighlight(S, Window, Part);
		}

		// A caption button is pressed with the pointer captured and acts when the
		// button is released over it.
		void DockPress(TDockPlacement& S, HWND Window, RECT Button)
		{
			DockHighlight(S, Window, Button);
			S.PressedPart = Button;
			InvalidateRect(Window, &Button, TRUE);
			Detail::CaptureGesture(Window);
		}

		// Ends a press in Window and returns the pressed button, or an empty rectangle
		// when no button of Window was pressed.
		RECT DockRelease(TDockPlacement& S, HWND Window)
		{
			if (S.ChromeWindow != Window || IsRectEmpty(&S.PressedPart))
				return {};
			const RECT Pressed = std::exchange(S.PressedPart, RECT{});
			InvalidateRect(Window, &Pressed, TRUE);
			if (GetCapture() == Window)
				ReleaseCapture();
			return Pressed;
		}

		// A caption button shows its hovered or pressed background while the pointer is over it.
		void PaintDockButton(HDC Dc, const TDockPlacement& S, HWND Window, RECT Button, const TDockGlyph& Glyph, bool Active, TDpi Dpi)
		{
			const auto& Palette = DockPalette();
			const bool Hot = S.ChromeWindow == Window && EqualRect(&S.HotPart, &Button);
			const bool Pressed = Hot && EqualRect(&S.PressedPart, &Button);
			COLORREF Ink = Active ? Palette.CaptionActive.Button : Palette.CaptionInactive.Button;
			if (Hot)
			{
				const auto& Look = Pressed ? Palette.ButtonPressed : Active ? Palette.ButtonActiveHovered : Palette.ButtonInactiveHovered;
				DockFill(Dc, Button, Look.Background);
				SetDCBrushColor(Dc, Look.Border);
				FrameRect(Dc, &Button, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
				Ink = Look.Glyph;
			}
			PaintDockGlyph(Dc, Button, Glyph, Ink, Dpi);
		}
	} // namespace

	// Draws a flat caption bar framed by the pane border on its left, top and
	// right: the tool's caption, a dotted grip after it, and the pin and close
	// buttons. An active pane uses the active colors.
	void TDockingAccess::PaintCaption(TWinControl& Site, HDC Dc, TDpi Dpi, HWND Window, RECT Bar, const TControl& Tool, bool Pinned, bool Active)
	{
		const auto& Colors = Active ? DockPalette().CaptionActive : DockPalette().CaptionInactive;
		DockFill(Dc, Bar, Colors.Background);
		const auto Border = DockPalette().PaneBorder;
		const LONG Line = DockPixels(DockBorder, Dpi);
		DockFill(Dc, RECT{ Bar.left, Bar.top, Bar.left + Line, Bar.bottom }, Border);
		DockFill(Dc, RECT{ Bar.left, Bar.top, Bar.right, Bar.top + Line }, Border);
		DockFill(Dc, RECT{ Bar.right - Line, Bar.top, Bar.right, Bar.bottom }, Border);
		const auto Buttons = DockCaptionButtons(Bar, Dpi);
		const LONG Gap = DockPixels(DockCaptionTextGap, Dpi);
		RECT Text{ Bar.left + Gap, Bar.top, std::max(Bar.left + Gap, Buttons.Pin.left - Gap), Bar.bottom };
		const auto Font = DockTextFont(Dpi, true);
		const auto Previous = SelectObject(Dc, Font.get());
		SetBkMode(Dc, TRANSPARENT);
		SetTextColor(Dc, Colors.Text);
		const auto Caption = Tool.GetCaption();
		RECT Measured = Text;
		DrawTextW(Dc, Caption.data(), static_cast<int>(Caption.size()), &Measured, DT_CALCRECT | DT_SINGLELINE | DT_HIDEPREFIX);
		DrawTextW(Dc, Caption.data(), static_cast<int>(Caption.size()), &Text, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_HIDEPREFIX);
		SelectObject(Dc, Previous);
		const RECT Grip{ std::min(Measured.right, Text.right) + Gap, Bar.top, Text.right, Bar.bottom };
		PaintDottedGrip(Dc, Grip, Colors.Grip, Dpi, TGripDirection::Horizontal);
		const auto& S = State(Site);
		PaintDockButton(Dc, S, Window, Buttons.Pin, Pinned ? DockPinnedGlyph : DockUnpinnedGlyph, Active, Dpi);
		PaintDockButton(Dc, S, Window, Buttons.Close, DockCloseGlyph, Active, Dpi);
	}

	namespace
	{
		bool AutoHidden(const TControl& Tool, const TWinControl& Site)
		{
			const auto& S = TDockingAccess::State(Tool);
			return S.AutoHide != TAlign::None && Tool.GetParent() == &Site && Tool.GetVisible();
		}

		constexpr int DockSplitNode = -1;

		// One node of the split tree that a managed site builds from its entries. A
		// leaf holds a pane or the document area; a split gives the added subtree an
		// edge of the existing one.
		struct TDockNode
		{
			int Pane = DockSplitNode;
			TAlign Side = TAlign::None;
			int Added = -1;
			int Existing = -1;
			int Sizer = -1;
		};

		// The document area is the first leaf; each pane then splits its anchor's
		// leaf, or the whole tree when it has no anchor.
		struct TDockTree
		{
			std::vector<TDockNode> Nodes;
			int Root = -1;
		};

		TDockTree BuildDockTree(const std::vector<TDockPaneMembers>& Panes, bool Document)
		{
			TDockTree Tree;
			std::vector<int> Leaf(Panes.size(), -1);
			int DocumentLeaf = -1;
			if (Document)
			{
				Tree.Nodes.push_back({ DockDocumentPane });
				Tree.Root = 0;
				DocumentLeaf = 0;
			}
			for (int P = 0; P < static_cast<int>(Panes.size()); ++P)
			{
				Tree.Nodes.push_back({ P });
				const int Added = static_cast<int>(Tree.Nodes.size()) - 1;
				Leaf[P] = Added;
				if (Tree.Root < 0)
				{
					Tree.Root = Added;
					continue;
				}
				int Target = Tree.Root;
				if (Panes[P].Anchor >= 0)
					Target = Leaf[Panes[P].Anchor];
				else if (Panes[P].Anchor == DockDocumentPane && DocumentLeaf >= 0)
					Target = DocumentLeaf;
				const auto Moved = Tree.Nodes[Target];
				Tree.Nodes.push_back(Moved);
				const int Existing = static_cast<int>(Tree.Nodes.size()) - 1;
				if (Moved.Pane >= 0)
					Leaf[Moved.Pane] = Existing;
				else if (Moved.Pane == DockDocumentPane)
					DocumentLeaf = Existing;
				Tree.Nodes[Target] = { DockSplitNode, Panes[P].Side, Added, Existing, P };
			}
			return Tree;
		}

		// The visible panes of a managed site and the minimum size of each subtree.
		class TDockTreeMetrics
		{
		public:
			TDockTreeMetrics(const TWinControl& Site, const std::vector<TDockPaneMembers>& Panes, const TControl* Forced, TDpi Dpi)
				: Site_(Site)
				, Panes_(Panes)
				, Forced_(Forced)
				, Dpi_(Dpi)
				, Document_(TDockingAccess::SiteDocument(Site))
				, Tree_(BuildDockTree(Panes, Document_ != nullptr))
				, Shown_(Panes.size())
			{
				for (std::size_t P = 0; P < Panes.size(); ++P)
					Shown_[P] = std::ranges::any_of(Panes[P].Members,
						[&](const TControl* Tool)
						{
							return Shows(Tool);
						});
			}

			bool Shows(const TControl* Tool) const
			{
				return Tool == Forced_ || (Tool->GetParent() == &Site_ && ToolVisible(*Tool));
			}

			bool PaneShown(int Pane) const
			{
				return Shown_[Pane];
			}

			const TDockTree& Tree() const
			{
				return Tree_;
			}

			TControl* SiteDocument() const
			{
				return Document_;
			}

			bool Empty(int N) const
			{
				const auto& Node = Tree_.Nodes[N];
				if (Node.Pane == DockDocumentPane)
					return false;
				if (Node.Pane >= 0)
					return !Shown_[Node.Pane];
				return Empty(Node.Added) && Empty(Node.Existing);
			}

			// The smallest size of a subtree: a pane needs its tools and its chrome; a
			// split adds both parts and the sizer along its axis.
			SIZE Minimum(int N) const
			{
				const auto& Node = Tree_.Nodes[N];
				if (Node.Pane == DockDocumentPane)
					return TLayoutAccess::OuterMinimum(*Document_);
				if (Node.Pane >= 0)
					return PaneMinimum(Node.Pane);
				if (Empty(Node.Added))
					return Minimum(Node.Existing);
				if (Empty(Node.Existing))
					return Minimum(Node.Added);
				const auto Added = Minimum(Node.Added);
				const auto Existing = Minimum(Node.Existing);
				const LONG Gap = DockPixels(DockSizer, Dpi_);
				if (Node.Side == TAlign::Left || Node.Side == TAlign::Right)
					return { Added.cx + Gap + Existing.cx, std::max(Added.cy, Existing.cy) };
				return { std::max(Added.cx, Existing.cx), Added.cy + Gap + Existing.cy };
			}

		private:
			SIZE PaneMinimum(int Pane) const
			{
				SIZE Result{};
				int Count = 0;
				for (const auto* Tool : Panes_[Pane].Members)
				{
					if (!Shows(Tool))
						continue;
					const auto Size = TLayoutAccess::OuterMinimum(*Tool);
					Result.cx = std::max(Result.cx, Size.cx);
					Result.cy = std::max(Result.cy, Size.cy);
					++Count;
				}
				// The caption, the border on both sides, and below the tools either
				// the tab strip or the bottom border.
				if (TDockingAccess::Guided(Site_))
				{
					const LONG Border = DockPixels(DockBorder, Dpi_);
					Result.cx += 2 * Border;
					Result.cy += DockPixels(DockCaption, Dpi_);
					Result.cy += Count > 1 ? DockPixels(DockStrip, Dpi_) : Border;
				}
				return Result;
			}

			const TWinControl& Site_;
			const std::vector<TDockPaneMembers>& Panes_;
			const TControl* Forced_;
			TDpi Dpi_;
			TControl* Document_;
			TDockTree Tree_;
			std::vector<bool> Shown_;
		};

		void LayoutTabs(TWinControl& Site, TDockPaneView& View, TDpi Dpi)
		{
			if (IsRectEmpty(&View.Strip))
				return;
			const auto Font = DockTextFont(Dpi, false);
			const TWindowDc WindowDc(Site.GetHandle());
			const auto Dc = WindowDc.Value;
			const TCanvasDcScope Saved(Dc);
			SelectObject(Dc, Font.get());
			const LONG Padding = DockPixels(DockTabPadding, Dpi);
			std::vector<LONG> Widths;
			LONG Total = 0;
			for (const auto& Tool : View.Tools)
			{
				const auto Caption = Tool.Get()->GetCaption();
				RECT Text{};
				DrawTextW(Dc, Caption.data(), static_cast<int>(Caption.size()), &Text, DT_CALCRECT | DT_SINGLELINE | DT_HIDEPREFIX);
				Widths.push_back(Text.right - Text.left + 2 * Padding);
				Total += Widths.back();
			}
			const LONG Available = View.Strip.right - View.Strip.left;
			LONG X = View.Strip.left;
			for (const auto Width : Widths)
			{
				const LONG Fitted = Total > Available ? MulDiv(Width, Available, Total) : Width;
				View.Tabs.push_back({ X, View.Strip.top, X + Fitted, View.Strip.bottom - DockPixels(2, Dpi) });
				X += Fitted;
			}
		}
	} // namespace

	TDockArrangement TDockingAccess::LayoutPanes(
		const TWinControl& Site, const std::vector<TDockEntry>& Entries, RECT Area, TDpi Dpi, const TControl* Forced)
	{
		const auto Panes = DockPanes(Entries);
		const TDockTreeMetrics Metrics(Site, Panes, Forced, Dpi);
		const auto& Nodes = Metrics.Tree().Nodes;
		const LONG Gap = DockPixels(DockSizer, Dpi);
		TDockArrangement Result;
		std::vector<RECT> Bounds(Panes.size());
		std::function<void(int, RECT)> Place = [&](int N, RECT R)
		{
			const auto& Node = Nodes[N];
			if (Node.Pane == DockDocumentPane)
			{
				Result.Document = R;
				return;
			}
			if (Node.Pane >= 0)
			{
				Bounds[Node.Pane] = R;
				return;
			}
			if (Metrics.Empty(Node.Added))
				return Place(Node.Existing, R);
			if (Metrics.Empty(Node.Existing))
				return Place(Node.Added, R);
			const bool Horizontal = Node.Side == TAlign::Left || Node.Side == TAlign::Right;
			const LONG Length = Horizontal ? R.right - R.left : R.bottom - R.top;
			auto& Leader = *Panes[Node.Sizer].Members.front();
			const int Desired = Horizontal ? Leader.GetLRDockWidth() : Leader.GetTBDockHeight();
			const auto AddedMinimum = Metrics.Minimum(Node.Added);
			const auto ExistingMinimum = Metrics.Minimum(Node.Existing);
			// The added part keeps its minimum, then leaves the existing part its minimum.
			const LONG Minimum = Horizontal ? AddedMinimum.cx : AddedMinimum.cy;
			const LONG Maximum = Length - Gap - (Horizontal ? ExistingMinimum.cx : ExistingMinimum.cy);
			LONG Extent = Desired ? DockPixels(Desired, Dpi) : (Length - Gap) / 2;
			Extent = std::max(std::min(Extent, Maximum), Minimum);
			Extent = std::clamp<LONG>(Extent, 0, std::max<LONG>(0, Length - Gap));
			RECT Added = R;
			RECT Existing = R;
			RECT Sizer = R;
			if (Node.Side == TAlign::Left)
			{
				Added.right = Sizer.left = R.left + Extent;
				Existing.left = Sizer.right = std::min(R.right, Sizer.left + Gap);
			}
			else if (Node.Side == TAlign::Right)
			{
				Added.left = Sizer.right = R.right - Extent;
				Existing.right = Sizer.left = std::max(R.left, Sizer.right - Gap);
			}
			else if (Node.Side == TAlign::Top)
			{
				Added.bottom = Sizer.top = R.top + Extent;
				Existing.top = Sizer.bottom = std::min(R.bottom, Sizer.top + Gap);
			}
			else
			{
				Added.top = Sizer.bottom = R.bottom - Extent;
				Existing.bottom = Sizer.top = std::max(R.top, Sizer.bottom - Gap);
			}
			Result.Sizers.push_back({ Sizer, R, TComponentRef<TControl>(Leader), Node.Side, Minimum, Maximum });
			Place(Node.Added, Added);
			Place(Node.Existing, Existing);
		};
		const int Root = Metrics.Tree().Root;
		if (Root >= 0 && !Metrics.Empty(Root))
			Place(Root, Area);
		const bool Chrome = Guided(Site);
		const LONG CaptionHeight = DockPixels(DockCaption, Dpi);
		for (std::size_t P = 0; P < Panes.size(); ++P)
		{
			if (!Metrics.PaneShown(static_cast<int>(P)))
				continue;
			auto& View = Result.Panes.emplace_back();
			const auto* Active = PaneActive(Panes[P].Members, Forced);
			for (auto* Tool : Panes[P].Members)
			{
				if (!Metrics.Shows(Tool))
					continue;
				if (Tool == Active)
					View.Active = View.Tools.size();
				View.Tools.emplace_back(*Tool);
			}
			View.Bounds = Bounds[P];
			View.Content = Bounds[P];
			if (!Chrome)
				continue;
			auto& R = View.Content;
			View.Caption = { R.left, R.top, R.right, std::min<LONG>(R.bottom, R.top + CaptionHeight) };
			const auto Buttons = DockCaptionButtons(View.Caption, Dpi);
			View.Pin = Buttons.Pin;
			View.Close = Buttons.Close;
			R.top = View.Caption.bottom;
			const bool Tabs = View.Tools.size() > 1;
			if (Tabs)
			{
				View.Strip = { R.left, std::max<LONG>(R.top, R.bottom - DockPixels(DockStrip, Dpi)), R.right, R.bottom };
				R.bottom = View.Strip.top;
			}
			R = DockPaneContent(R, Tabs, Dpi);
		}
		return Result;
	}

	SIZE TDockingAccess::Minimum(const TWinControl& Site, TDpi Dpi) const
	{
		const auto Panes = DockPanes(State(Site).Entries);
		const TDockTreeMetrics Metrics(Site, Panes, nullptr, Dpi);
		const int Root = Metrics.Tree().Root;
		SIZE Result{};
		if (Root >= 0 && !Metrics.Empty(Root))
			Result = Metrics.Minimum(Root);
		// Auto-hide strips take their thickness from the area.
		const LONG Thickness = DockPixels(DockStrip, Dpi);
		for (const auto& Strip : State(Site).Strips)
		{
			if (Strip.Edge == TAlign::Left || Strip.Edge == TAlign::Right)
				Result.cx += Thickness;
			else
				Result.cy += Thickness;
		}
		return Result;
	}

	void TDockingAccess::Tiles(TWinControl& Site, RECT Area, TDpi Dpi, const std::function<void(TControl&, RECT)>& Place)
	{
		auto& S = State(Site);
		if (Site.DockTabs())
		{
			SendMessageW(Site.GetHandle(), TCM_ADJUSTRECT, FALSE, reinterpret_cast<LPARAM>(&Area));
			for (const auto& E : S.Entries)
			{
				auto* Client = E.Client.Get();
				if (Client && Client->GetParent() == &Site && Client->GetVisible() && ShowsControl(*Client))
					Place(*Client, Area);
			}
			return;
		}
		S.LayoutArea = Area;
		LayoutStrips(Site, Dpi);
		auto Arrangement = LayoutPanes(Site, S.Entries, PaneArea(Site, Dpi), Dpi, nullptr);
		S.Panes = std::move(Arrangement.Panes);
		S.Sizers = std::move(Arrangement.Sizers);
		S.Document = Arrangement.Document;
		if (auto* DocumentArea = SiteDocument(Site))
			Place(*DocumentArea, S.Document);
		for (auto& View : S.Panes)
		{
			LayoutTabs(Site, View, Dpi);
			Place(*View.Tools[View.Active].Get(), View.Content);
		}
		if (auto* Tool = S.Slid.Get())
		{
			PlaceSlide(Site);
			Place(*Tool, DockSlideParts(S.SlideRect, State(*Tool).AutoHide, Dpi).Content);
		}
	}

	RECT TDockingAccess::PaneArea(const TWinControl& Site, TDpi Dpi)
	{
		const auto& S = State(Site);
		RECT Area = S.LayoutArea;
		const LONG Thickness = DockPixels(DockStrip, Dpi);
		for (const auto Edge : { TAlign::Left, TAlign::Right, TAlign::Top, TAlign::Bottom })
		{
			const bool Used = std::ranges::any_of(S.Entries,
				[&](const TDockEntry& E)
				{
					return E.Client && State(*E.Client.Get()).AutoHide == Edge && AutoHidden(*E.Client.Get(), Site);
				});
			if (!Used)
				continue;
			if (Edge == TAlign::Left)
				Area.left = std::min(Area.right, Area.left + Thickness);
			else if (Edge == TAlign::Right)
				Area.right = std::max(Area.left, Area.right - Thickness);
			else if (Edge == TAlign::Top)
				Area.top = std::min(Area.bottom, Area.top + Thickness);
			else
				Area.bottom = std::max(Area.top, Area.bottom - Thickness);
		}
		return Area;
	}

	void TDockingAccess::LayoutStrips(TWinControl& Site, TDpi Dpi)
	{
		auto& S = State(Site);
		S.Strips.clear();
		const RECT Area = S.LayoutArea;
		const RECT Inner = PaneArea(Site, Dpi);
		const auto Font = DockTextFont(Dpi, false);
		const TWindowDc WindowDc(Site.GetHandle());
		const auto Dc = WindowDc.Value;
		const TCanvasDcScope Saved(Dc);
		SelectObject(Dc, Font.get());
		const LONG Gap = DockPixels(DockStripTabGap, Dpi);
		for (const auto Edge : { TAlign::Left, TAlign::Right, TAlign::Top, TAlign::Bottom })
		{
			TDockStrip Strip{ Edge };
			// Left and right strips run along the whole area; top and bottom strips fit between them.
			if (Edge == TAlign::Left)
				Strip.Bounds = { Area.left, Area.top, Inner.left, Area.bottom };
			else if (Edge == TAlign::Right)
				Strip.Bounds = { Inner.right, Area.top, Area.right, Area.bottom };
			else if (Edge == TAlign::Top)
				Strip.Bounds = { Inner.left, Area.top, Inner.right, Inner.top };
			else
				Strip.Bounds = { Inner.left, Inner.bottom, Inner.right, Area.bottom };
			const bool Vertical = Edge == TAlign::Left || Edge == TAlign::Right;
			LONG Offset = Vertical ? Strip.Bounds.top : Strip.Bounds.left;
			// Tabs follow the panes they came from, each as long as its caption, with gaps between them.
			for (const auto& Pane : DockPanes(S.Entries))
			{
				for (auto* Tool : Pane.Members)
				{
					if (State(*Tool).AutoHide != Edge || !AutoHidden(*Tool, Site))
						continue;
					if (!Strip.Tabs.empty())
						Offset += Gap;
					const auto Caption = Tool->GetCaption();
					SIZE Text{};
					GetTextExtentPoint32W(Dc, Caption.data(), static_cast<int>(Caption.size()), &Text);
					RECT Tab = Vertical ? RECT{ Strip.Bounds.left, Offset, Strip.Bounds.right, Offset + Text.cx }
										: RECT{ Offset, Strip.Bounds.top, Offset + Text.cx, Strip.Bounds.bottom };
					Strip.Tabs.push_back({ TComponentRef<TControl>(*Tool), Tab });
					Offset += Text.cx;
				}
			}
			if (!Strip.Tabs.empty())
				S.Strips.push_back(std::move(Strip));
		}
	}

	void TDockingAccess::PaintStrips(TWinControl& Site, HDC Dc, TDpi Dpi)
	{
		const auto& S = State(Site);
		const auto& Palette = DockPalette();
		const auto Across = DockTextFont(Dpi, false);
		const auto Down = DockTextFont(Dpi, false, 2700);
		const LONG Line = DockPixels(DockStripLine, Dpi);
		const auto Previous = SelectObject(Dc, Across.get());
		SetBkMode(Dc, TRANSPARENT);
		for (const auto& Strip : S.Strips)
		{
			DockFill(Dc, Strip.Bounds, Palette.Background);
			const bool Vertical = Strip.Edge == TAlign::Left || Strip.Edge == TAlign::Right;
			SelectObject(Dc, Vertical ? Down.get() : Across.get());
			for (const auto& Tab : Strip.Tabs)
			{
				// A line along the site edge marks each tab, with the caption beside it. The
				// tab under the pointer and the slid-out tool's tab use the hovered colors.
				const bool Hot = (S.ChromeWindow == Site.GetHandle() && EqualRect(&S.HotPart, &Tab.Bounds)) || Tab.Tool.Get() == S.Slid.Get();
				const auto& Look = Hot ? Palette.StripHovered : Palette.StripDefault;
				DockFill(Dc, Tab.Bounds, Look.Background);
				RECT Mark = Tab.Bounds;
				RECT Text = Tab.Bounds;
				if (Strip.Edge == TAlign::Left)
				{
					Mark.right = Mark.left + Line;
					Text.left = Mark.right;
				}
				else if (Strip.Edge == TAlign::Right)
				{
					Mark.left = Mark.right - Line;
					Text.right = Mark.left;
				}
				else if (Strip.Edge == TAlign::Top)
				{
					Mark.bottom = Mark.top + Line;
					Text.top = Mark.bottom;
				}
				else
				{
					Mark.top = Mark.bottom - Line;
					Text.bottom = Mark.top;
				}
				DockFill(Dc, Mark, Look.Border);
				SetTextColor(Dc, Look.Text);
				const auto Caption = Tab.Tool.Get()->GetCaption();
				if (Vertical)
				{
					TEXTMETRICW Metrics{};
					GetTextMetricsW(Dc, &Metrics);
					const LONG X = Text.left + (Text.right - Text.left + Metrics.tmHeight) / 2;
					TextOutW(Dc, X, Text.top, Caption.data(), static_cast<int>(Caption.size()));
				}
				else
				{
					DrawTextW(Dc, Caption.data(), static_cast<int>(Caption.size()), &Text, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_HIDEPREFIX);
				}
			}
		}
		SelectObject(Dc, Previous);
	}

	RECT TDockingAccess::DropRect(TWinControl& Site, TControl& Tool, TAlign Side, TControl* Beside)
	{
		auto Entries = State(Site).Entries;
		RemoveEntry(Site, Entries, Tool);
		if (!Beside && Side == TAlign::Client)
			Beside = JoinedPane(Entries);
		Entries.push_back({ TComponentRef<TControl>(Tool), Beside ? TComponentRef<TControl>(*Beside) : TComponentRef<TControl>{}, Side });
		RECT Result{};
		const auto Dpi = *Site.GetWindowDpi();
		for (const auto& View : LayoutPanes(Site, Entries, PaneArea(Site, Dpi), Dpi, &Tool).Panes)
			if (std::ranges::any_of(View.Tools,
					[&](const auto& T)
					{
						return T.Get() == &Tool;
					}))
				Result = View.Bounds;
		MapWindowPoints(Site.GetHandle(), nullptr, reinterpret_cast<POINT*>(&Result), 2);
		return Result;
	}

	// The size a tool has now, in logical units.
	TLogicalSize TDockingAccess::PresentedSize(const TControl& C)
	{
		const auto Bounds = *C.GetNativeBounds();
		return PixelsToLogical(TPixelSize{ Bounds.Width, Bounds.Height }, *TLayoutAccess::ProjectionDpi(C));
	}

	namespace
	{
		// The frame and size range of a tool's floating host on the monitor at a point.
		// The host's layout minimum is the tool's minimum.
		TFormAccess::TTracking FloatTracking(const TControl& Tool, POINT At)
		{
			UINT DpiX = 0;
			UINT DpiY = 0;
			const auto Result = GetDpiForMonitor(MonitorFromPoint(At, MONITOR_DEFAULTTONEAREST), MDT_EFFECTIVE_DPI, &DpiX, &DpiY);
			if (FAILED(Result))
				throw std::system_error(Result, std::system_category(), "Floating host DPI");
			TFormAccess::TTracking Tracking{ TFormAccess::FramedStyle, WS_EX_TOOLWINDOW, false, TDpi(DpiX) };
			Tracking.Layout = true;
			Tracking.Minimum = TLayoutAccess::OuterMinimum(Tool);
			return Tracking;
		}
	} // namespace

	// A tool floats with its UndockWidth and UndockHeight as client size; a zero
	// value takes the size the tool has now. The floating window keeps the pointer
	// where the drag grabbed the tool: horizontally at the same fraction of the
	// window width as of the grabbed rectangle, vertically on the title bar at the
	// same depth into the grabbed rectangle.
	TFormGeometry TDockingAccess::FloatBounds(const TDragSession& Drag)
	{
		const auto& Tool = Drag.Object.Source;
		const auto Presented = PresentedSize(Tool);
		const auto W = Tool.GetUndockWidth();
		const auto H = Tool.GetUndockHeight();
		const TLogicalSize Client{ W ? W : Presented.Width, H ? H : Presented.Height };
		const POINT Pointer{ Drag.Object.ScreenPosition.X, Drag.Object.ScreenPosition.Y };
		const auto Tracking = FloatTracking(Tool, Pointer);
		const auto Dpi = Tracking.Dpi.GetValue();
		const auto Outer = FormOuterPixelSize(Client, Tracking.Dpi, Tracking.Style, Tracking.ExStyle, false);
		const auto Window = TFormAccess::Tracked({ 0, 0, Outer.Width, Outer.Height }, Tracking);
		RECT Frame{};
		if (!AdjustWindowRectExForDpi(&Frame, Tracking.Style, FALSE, Tracking.ExStyle, Dpi))
			NativeError("Floating host frame");
		const LONG TitleBottom = -Frame.top;
		const LONG TitleTop = TitleBottom - GetSystemMetricsForDpi(SM_CYSMCAPTION, Dpi);
		const LONG GripWidth = std::max<LONG>(Drag.Grip.right - Drag.Grip.left, 1);
		const LONG GrabX = MulDiv(Drag.Origin.X - Drag.Grip.left, Window.Width, GripWidth);
		const LONG OffsetX = std::clamp<LONG>(GrabX, 0, Window.Width - 1);
		const LONG OffsetY = std::clamp<LONG>(TitleTop + Drag.Origin.Y - Drag.Grip.top, TitleTop, TitleBottom - 1);
		return { { Pointer.x - OffsetX, Pointer.y - OffsetY }, Client };
	}

	// The window rectangle of the floating host that ManualFloat creates for a tool:
	// the host's tool-window frame at the DPI of the target monitor, placed as the
	// host's own placement places it.
	RECT TDockingAccess::FloatRect(const TControl& Tool, const TFormGeometry& Bounds)
	{
		const POINT At{ Bounds.DesktopPosition.X, Bounds.DesktopPosition.Y };
		const auto Tracking = FloatTracking(Tool, At);
		const auto Size = FormOuterPixelSize(Bounds.ClientSize, Tracking.Dpi, Tracking.Style, Tracking.ExStyle, false);
		const auto Window = TFormAccess::OnWorkArea(TFormAccess::Tracked({ At.x, At.y, Size.Width, Size.Height }, Tracking));
		return { Window.Left, Window.Top, Window.Left + Window.Width, Window.Top + Window.Height };
	}

	// Dragging a sizer resizes the pane that opened its split while the pointer
	// moves, by changing that tool's LRDockWidth or TBDockHeight.
	std::optional<LRESULT> TDockingAccess::SizerMessage(TWinControl& Site, HWND Window, UINT Msg, WPARAM W, LPARAM L)
	{
		if (Window != Site.GetHandle() || !ManagesSite(Site))
			return {};
		auto& S = State(Site);
		const POINT P{ GET_X_LPARAM(L), GET_Y_LPARAM(L) };
		const auto SizerAt = [&](POINT Point) -> const TDockSizer*
		{
			for (const auto& Sizer : S.Sizers)
				if (PtInRect(&Sizer.Bounds, Point))
					return &Sizer;
			return nullptr;
		};
		const auto Across = [](TAlign Side)
		{
			return Side == TAlign::Left || Side == TAlign::Right;
		};
		if (Msg == WM_SETCURSOR)
		{
			if (reinterpret_cast<HWND>(W) != Window || LOWORD(L) != HTCLIENT)
				return {};
			const DWORD Position = GetMessagePos();
			POINT Pointer{ GET_X_LPARAM(Position), GET_Y_LPARAM(Position) };
			ScreenToClient(Window, &Pointer);
			const auto* Sizer = S.Sizing ? &*S.Sizing : SizerAt(Pointer);
			if (!Sizer)
				return {};
			SetCursor(LoadCursorW(nullptr, Across(Sizer->Side) ? IDC_SIZEWE : IDC_SIZENS));
			return TRUE;
		}
		if (Msg == WM_LBUTTONDOWN)
		{
			const auto* Sizer = SizerAt(P);
			if (!Sizer)
				return {};
			S.Sizing = *Sizer;
			S.SizingGrab = Across(Sizer->Side) ? P.x - Sizer->Bounds.left : P.y - Sizer->Bounds.top;
			Detail::CaptureGesture(Window);
			return 0;
		}
		if (!S.Sizing)
			return {};
		if (Msg == WM_CAPTURECHANGED || Msg == WM_CANCELMODE)
		{
			S.Sizing.reset();
			return {};
		}
		if (Msg != WM_MOUSEMOVE && Msg != WM_LBUTTONUP)
			return {};
		const auto Sizer = *S.Sizing;
		const LONG Gap = Across(Sizer.Side) ? Sizer.Bounds.right - Sizer.Bounds.left : Sizer.Bounds.bottom - Sizer.Bounds.top;
		const LONG Leading = (Across(Sizer.Side) ? P.x : P.y) - S.SizingGrab;
		LONG Extent = 0;
		if (Sizer.Side == TAlign::Left)
			Extent = Leading - Sizer.Span.left;
		else if (Sizer.Side == TAlign::Right)
			Extent = Sizer.Span.right - Leading - Gap;
		else if (Sizer.Side == TAlign::Top)
			Extent = Leading - Sizer.Span.top;
		else
			Extent = Sizer.Span.bottom - Leading - Gap;
		Extent = std::max(std::min(Extent, Sizer.Maximum), Sizer.Minimum);
		if (Msg == WM_LBUTTONUP)
		{
			S.Sizing.reset();
			ReleaseCapture();
		}
		if (auto* Leader = Sizer.Leader.Get())
		{
			const auto Dpi = *Site.GetWindowDpi();
			const auto Logical = PixelsToLogical(TPixelSize{ static_cast<int>(Extent), static_cast<int>(Extent) }, Dpi);
			// Zero means an even split, so a preferred size is at least one unit.
			if (Across(Sizer.Side))
				Leader->SetLRDockWidth(std::max(1, Logical.Width));
			else
				Leader->SetTBDockHeight(std::max(1, Logical.Height));
			Refresh(Site);
		}
		return 0;
	}

	namespace
	{
		// Flat tabs along the bottom of a pane. The pane border runs along the top of
		// the strip; the selected tab opens into the tool above it and is framed on
		// its other sides, and the other tabs lie on the site background.
		void PaintDockTabs(HDC Dc, const TDockPlacement& S, HWND Window, const TDockPaneView& View, bool Active, TDpi Dpi)
		{
			const auto& Palette = DockPalette();
			const LONG Line = DockPixels(DockBorder, Dpi);
			DockFill(Dc, View.Strip, Palette.Background);
			DockFill(Dc, RECT{ View.Strip.left, View.Strip.top, View.Strip.right, View.Strip.top + Line }, Palette.PaneBorder);
			const auto Font = DockTextFont(Dpi, false);
			const auto Previous = SelectObject(Dc, Font.get());
			SetBkMode(Dc, TRANSPARENT);
			for (std::size_t I = 0; I < View.Tabs.size(); ++I)
			{
				RECT Tab = View.Tabs[I];
				const bool Selected = I == View.Active;
				const bool Hot = S.ChromeWindow == Window && EqualRect(&S.HotPart, &Tab);
				if (Selected)
				{
					const auto& Look = Active ? Palette.TabSelectedActive : Palette.TabSelectedInactive;
					DockFill(Dc, Tab, Look.Background);
					DockFill(Dc, RECT{ Tab.left, Tab.top, Tab.left + Line, Tab.bottom }, Palette.PaneBorder);
					DockFill(Dc, RECT{ Tab.left, Tab.bottom - Line, Tab.right, Tab.bottom }, Palette.PaneBorder);
					DockFill(Dc, RECT{ Tab.right - Line, Tab.top, Tab.right, Tab.bottom }, Palette.PaneBorder);
					SetTextColor(Dc, Look.Text);
				}
				else if (Hot)
				{
					DockFill(Dc, RECT{ Tab.left, Tab.top + Line, Tab.right, Tab.bottom }, Palette.TabUnselectedHovered.Background);
					SetTextColor(Dc, Palette.TabUnselectedHovered.Text);
				}
				else
				{
					SetTextColor(Dc, Palette.TabUnselectedText);
				}
				const auto Label = View.Tools[I].Get()->GetCaption();
				DrawTextW(
					Dc, Label.data(), static_cast<int>(Label.size()), &Tab, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_HIDEPREFIX);
			}
			SelectObject(Dc, Previous);
		}

		bool DockPaneFocused(const TDockPlacement& S, const TDockPaneView& View)
		{
			const auto* Focused = S.Focused.Get();
			return Focused &&
				std::ranges::any_of(View.Tools,
					[&](const auto& Tool)
					{
						return Tool.Get() == Focused;
					});
		}

		// The caption button or tab under a point of a site.
		RECT DockChromePartAt(const TDockPlacement& S, POINT P)
		{
			for (const auto& View : S.Panes)
			{
				for (const auto& Part : { View.Pin, View.Close })
					if (PtInRect(&Part, P))
						return Part;
				for (const auto& Tab : View.Tabs)
					if (PtInRect(&Tab, P))
						return Tab;
			}
			for (const auto& Strip : S.Strips)
				for (const auto& Tab : Strip.Tabs)
					if (PtInRect(&Tab.Bounds, P))
						return Tab.Bounds;
			return {};
		}
	} // namespace

	// A guided site paints its chrome flat over the palette background; the gaps
	// between panes are its sizers.
	bool TDockingAccess::Paint(TWinControl& Site, HDC Dc) const
	{
		const auto& S = State(std::as_const(Site));
		if (S.Entries.empty() || !ManagesSite(Site))
			return false;
		TCanvasDcScope Saved(Dc);
		RECT Client{};
		GetClientRect(Site.GetHandle(), &Client);
		if (!Guided(Site))
		{
			if (!Site.EraseNativeContentBackground(Dc))
				FillRect(Dc, &Client, ::Dcl::SystemColorBrush(COLOR_BTNFACE));
			return true;
		}
		DockFill(Dc, Client, DockPalette().Background);
		const auto Dpi = *Site.GetWindowDpi();
		PaintStrips(Site, Dc, Dpi);
		for (const auto& View : S.Panes)
		{
			const auto* Active = View.Tools[View.Active].Get();
			if (!Active || IsRectEmpty(&View.Caption))
				continue;
			const bool Focused = DockPaneFocused(S, View);
			PaintCaption(Site, Dc, Dpi, Site.GetHandle(), View.Caption, *Active, true, Focused);
			const bool Tabs = !View.Tabs.empty();
			RECT Body = View.Bounds;
			Body.top = View.Caption.bottom;
			if (Tabs)
				Body.bottom = View.Strip.top;
			PaintPaneFrame(Dc, Body, Tabs, Dpi);
			if (Tabs)
				PaintDockTabs(Dc, S, Site.GetHandle(), View, Focused, Dpi);
		}
		return true;
	}

	// A pane is active while the focus is inside one of its tools, which also
	// covers the tool of a slide. Focus moving between windows of the same tool
	// keeps the pane active. The tool remembers the focused window for FocusTool.
	void TDockingAccess::FocusChanged(TControl& Focus, bool Gained, HWND Related) const
	{
		for (TControl* C = &Focus; C; C = C->GetParent())
		{
			auto* Site = C->GetHostDockSite();
			if (!Site || C->GetParent() != Site || !Guided(*Site))
				continue;
			auto& S = State(*Site);
			auto* Tool = C->WindowControl();
			if (Gained)
			{
				State(*C).FocusWindow = GetFocus();
				if (S.Focused.Get() == C)
					continue;
				S.Focused = TComponentRef<TControl>(*C);
			}
			else
			{
				if (S.Focused.Get() != C)
					continue;
				if (Related && Tool && Tool->HandleAllocated() && IsChild(Tool->GetHandle(), Related))
					continue;
				S.Focused = {};
			}
			for (const auto& View : S.Panes)
			{
				InvalidateRect(Site->GetHandle(), &View.Caption, TRUE);
				InvalidateRect(Site->GetHandle(), &View.Strip, TRUE);
			}
			if (S.SlideFrame)
				InvalidateRect(S.SlideFrame, nullptr, FALSE);
		}
	}

	// The tool docked in a guided site that contains a control.
	TControl* TDockingAccess::DockedTool(TControl& Control)
	{
		for (TControl* C = &Control; C; C = C->GetParent())
		{
			auto* Site = C->GetHostDockSite();
			if (Site && C->GetParent() == Site && Guided(*Site))
				return C;
		}
		return nullptr;
	}

	// Activating a docked tool moves the focus into it: to the window that had the
	// focus there last, or else to its first tab stop, or else to the tool itself.
	void TDockingAccess::FocusTool(TControl& Tool)
	{
		auto* Window = Tool.WindowControl();
		if (!Window || !Window->HandleAllocated())
			return;
		const auto Handle = Window->GetHandle();
		const auto Focus = GetFocus();
		if (Focus == Handle || IsChild(Handle, Focus))
			return;
		auto Target = State(Tool).FocusWindow;
		const bool Usable = Target && IsChild(Handle, Target) && IsWindowVisible(Target) && IsWindowEnabled(Target);
		if (!Usable)
			Target = TFormAccess::NextTabStop(*Window, nullptr, false);
		if (!Target || !IsChild(Handle, Target))
			Target = Handle;
		TFormAccess::Focus(*Window, Target);
	}
} // namespace Detail
