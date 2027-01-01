namespace Detail
{
	struct TDockSitePolicy
	{
		bool Managed = false;
		bool Floating = false;
		bool AcceptsClients = true;
	};

	struct TDockEntry
	{
		TComponentRef<TControl> Client;
		TComponentRef<TControl> Beside;
		TAlign Side;
	};

	// One visible pane of a managed site: its tools in tab order and the chrome
	// rectangles, all in site client coordinates. Caption is the whole caption
	// bar, with the pin and close buttons inside it.
	struct TDockPaneView
	{
		std::vector<TComponentRef<TControl>> Tools;
		std::size_t Active = 0;
		RECT Bounds{};
		RECT Content{};
		RECT Caption{};
		RECT Pin{};
		RECT Close{};
		RECT Strip{};
		std::vector<RECT> Tabs;
	};

	// An auto-hide strip along one edge of a managed site, with one tab per
	// auto-hidden tool in site client coordinates.
	struct TDockStripTab
	{
		TComponentRef<TControl> Tool;
		RECT Bounds;
	};

	struct TDockStrip
	{
		TAlign Edge;
		RECT Bounds;
		std::vector<TDockStripTab> Tabs;
	};

	// A sizer between the two parts of a split in site client coordinates. Span is
	// the split's rectangle; dragging the sizer sets the preferred size of Leader,
	// the tool that opened the split, between Minimum and Maximum pixels.
	struct TDockSizer
	{
		RECT Bounds;
		RECT Span;
		TComponentRef<TControl> Leader;
		TAlign Side;
		LONG Minimum;
		LONG Maximum;
	};

	// The arrangement of a managed site: its visible panes, the sizers between
	// them and the rectangle of the site's document area.
	struct TDockArrangement
	{
		std::vector<TDockPaneView> Panes;
		std::vector<TDockSizer> Sizers;
		RECT Document{};
	};
	enum class TDockGuidePart
	{
		None,
		SiteLeft,
		SiteTop,
		SiteRight,
		SiteBottom,
		PaneLeft,
		PaneTop,
		PaneRight,
		PaneBottom,
		PaneCenter
	};

	struct TDockGuideButton
	{
		TDockGuidePart Part;
		RECT Bounds;
	};

	struct TDockGuideChoice
	{
		TAlign Side;
		TControl* Beside;
	};
	// What one guide window shows: a framed site or center button, the five-way
	// cross with or without its center button, or the outline. The window is drawn
	// again only when its look changes.
	enum class TDockGuideShape
	{
		Left,
		Top,
		Right,
		Bottom,
		Center,
		Cross,
		CrossWithoutCenter,
		Outline
	};

	struct TDockGuideLook
	{
		TDockGuideShape Shape = TDockGuideShape::Outline;
		LONG Width = 0;
		LONG Height = 0;
		unsigned Dpi = 0;
		bool operator==(const TDockGuideLook&) const = default;
	};

	// One guide window: a layered popup whose image carries per-pixel alpha.
	struct TDockGuideLayer
	{
		HWND Window = nullptr;
		HBITMAP Image = nullptr;
		RECT Bounds{};
		TDockGuideLook Look{};
		bool Shown = false;
	};

	// The drop guides and the outline of a dock drag: owned, nonactivating and
	// click-through layered windows that live for the whole drag and are hidden
	// while they have nothing to show. The outline is owned by the root of the
	// dragged tool; the guides are owned by the outline, so they stay above it.
	struct TDockGuides
	{
		std::vector<TDockGuideButton> Buttons;
		// The five-way indicator around the pane buttons, empty when the site has no panes.
		RECT Cross{};
		bool CenterGuide = true;
		// The root window of the site under the pointer; the guides show only while it is visible.
		HWND SiteRoot = nullptr;
		TDpi Dpi{ 96 };
		TDockGuideLayer OutlineLayer;
		TDockGuideLayer CrossLayer;
		std::array<TDockGuideLayer, 4> SiteLayers;
		// Renders and moves of the site guide and cross windows during the drag.
		std::uint64_t Updates = 0;
		TDockGuides() = default;
		TDockGuides(const TDockGuides&) = delete;
		TDockGuides& operator=(const TDockGuides&) = delete;
		~TDockGuides();
		std::optional<TDockGuideChoice> Track(TWinControl& Site, TControl& Source, POINT Screen);
		void Present(TNativeSession& Session, HWND Root);
		void Withdraw();
		void Outline(TNativeSession& Session, HWND Root, const RECT* Screen);
		void Clear();
		static LRESULT CALLBACK WindowProc(HWND, UINT, WPARAM, LPARAM);

	private:
		void Create(TNativeSession& Session, HWND Root);
		bool Place(TDockGuideLayer& Layer, const RECT* Bounds, TDockGuideShape Shape, bool Visible);
	};

	struct TDockPlacement
	{
		TComponentRef<TWinControl> Site, OriginalParent;
		std::vector<TPropertyAssignment> OriginalProperties;
		std::vector<TComponentRef<TControl>> OriginalOrder;
		std::vector<TComponentRef<TWinControl>> OriginalTabOrder;
		std::vector<TDockEntry> Entries;
		std::vector<TDockPaneView> Panes;
		std::vector<TDockSizer> Sizers;
		RECT Document{};
		// The sizer being dragged and the pointer's offset from its leading edge.
		std::optional<TDockSizer> Sizing;
		LONG SizingGrab = 0;
		std::vector<TDockStrip> Strips;
		RECT LayoutArea{};
		std::uint64_t Activation = 0;
		std::uint64_t ActivationClock = 0;
		// The site edge of an auto-hidden tool, or None while it is pinned in its pane.
		TAlign AutoHide = TAlign::None;
		// The tool of a site that contains the focus; its pane shows the active colors.
		TComponentRef<TControl> Focused;
		// The window inside a docked tool that last had the focus; activating the
		// tool returns the focus there.
		HWND FocusWindow = nullptr;
		// The caption button or tab under the pointer and the caption button being
		// pressed, in client coordinates of ChromeWindow: the site or its slide frame.
		HWND ChromeWindow = nullptr;
		RECT HotPart{};
		RECT PressedPart{};
		// The auto-hidden tool a site shows over its content. A sticky slide was
		// opened by a click or received focus and stays until focus or a press
		// goes elsewhere; otherwise moving the pointer elsewhere closes it. The
		// slide frame lies below the tool and draws its caption and edge.
		TComponentRef<TControl> Slid;
		bool SlideSticky = false;
		RECT SlideRect{};
		HWND SlideFrame = nullptr;
		TComponentPtr<TFloatingDockSite> Floating;
		TComponentRef<TControl> FloatingClient;
		std::optional<TStringList> OriginalTabs;
		int OriginalTabIndex = -1;
		bool Moving = false;
	};

	struct TDropFeedback;

	struct TDockingState
	{
		TComponentRef<TWinControl> Host() const noexcept
		{
			return Placement ? Placement->Site : TComponentRef<TWinControl>{};
		}

		static TDockingState& PropertiesOf(TControl& C)
		{
			return *C.Docking_;
		}

		static const TDockingState& PropertiesOf(const TControl& C)
		{
			return *C.Docking_;
		}
		template<class C>
		static std::vector<TPropertyDescriptor> Properties(std::vector<TPropertyDescriptor>);
		HCURSOR DragCursor = nullptr;
		TDragMode DragMode = TDragMode::Manual;
		TDragKind DragKind = TDragKind::Drag;
		int UndockWidth = 0;
		int UndockHeight = 0;
		int LRDockWidth = 0;
		int TBDockHeight = 0;
		bool DockSite = false;
		bool UseDockManager = false;
		TEvent<TDragObject&> StartDrag;
		TEvent<TDragArgs&> DragEnter, DragOver, DragLeave, DragDrop;
		bool AllowDrop = false;
		IDropTarget* Registered = nullptr;
		std::shared_ptr<TDropFeedback> (*Feedback)(TControl&) = nullptr;
		TEvent<TDragObject&> EndDrag;
		TEvent<TDragObject&> StartDock;
		TEvent<TDragObject&> EndDock;
		TEvent<TDockSiteInfo&> GetSiteInfo;
		TEvent<TDragOverArgs&> DockOver;
		TEvent<TDragObject&> DockDrop;
		TEvent<TUnDockArgs&> UnDock;
		std::shared_ptr<TDockPlacement> Placement;

		explicit TDockingState(TControl& C)
			: StartDrag(C)
			, DragEnter(C)
			, DragOver(C)
			, DragLeave(C)
			, DragDrop(C)
			, EndDrag(C)
			, StartDock(C)
			, EndDock(C)
			, GetSiteInfo(C)
			, DockOver(C)
			, DockDrop(C)
			, UnDock(C)
		{
		}
	};

	struct TItemDrag
	{
		virtual bool Over(TControl& Target, POINT Point) = 0;
		virtual void Drop(TDragSession&) = 0;
	};

	struct TDragSession
	{
		TComponentRef<TControl> Source, Target, Beside;
		TComponentPtr<TForm> CaptureForm;
		std::shared_ptr<TItemDrag> ItemDrag;
		std::shared_ptr<TDropTracking> Tracking;
		HWND Capture;
		TDragObject Object;
		TDockGuides Guides;
		TPixelPoint Origin;
		// The screen rectangle the drag started on: a pane caption, a tab, the
		// floating host's title bar or the dragged control. A floating tool keeps
		// the pointer at the same place of its title bar.
		RECT Grip;
		TPixelSize Threshold;
		bool Dock, Started = false, Accepted = false, Guided = false;

		TDragSession(TControl& C, HWND Window, TPixelPoint Start, RECT Grabbed, TPixelSize Distance, bool ForDock)
			: Source(C)
			, Capture(Window)
			, Object{ C }
			, Origin(Start)
			, Grip(Grabbed)
			, Threshold(Distance)
			, Dock(ForDock)
		{
			Object.ScreenPosition = Start;
		}
	};

	struct TDockingAccess final : TDockProjection
	{
		static TDockPlacement& State(TControl& C)
		{
			auto& P = C.Docking_->Placement;
			if (!P)
				P = std::make_shared<TDockPlacement>();
			return *P;
		}

		static const TDockPlacement& State(const TControl& C)
		{
			static const TDockPlacement Empty;
			return C.Docking_->Placement ? *C.Docking_->Placement : Empty;
		}

		static const TDockProjection& Projection();
		void ParentChanged(TControl&) const override;
		bool HideFloatingClient(TForm&) const override;

		bool HasClients(const TWinControl& Site) const override
		{
			return !State(Site).Entries.empty();
		}

		void CaptionChanged(TControl&) const override;
		void Arrange(TWinControl&, RECT, TDpi, std::vector<TControl*>&, const std::function<void(TControl&, RECT)>&) const override;

		bool Shown(const TControl& C) const override
		{
			return ShowsControl(C);
		}

		bool Managed(const TWinControl& C) const override
		{
			return ManagesSite(C);
		}

		const TControl* Document(const TWinControl& C) const override
		{
			return SiteDocument(C);
		}

		TPropertyValue Capture(const TControl&, const TPropertyDescriptor&) const override;
		std::vector<TControl*> Children(const TWinControl&) const override;

		static std::vector<TComponentRef<TWinControl>> AuthoredTabList(const TWinControl&);
		static void Leave(TControl&);
		void VisibleChanged(TControl&) const override;
		static void Reset(TControl&);
		void Disposing(TControl&) const noexcept override;
		static void Tabs(TWinControl&);
		void SelectTab(TWinControl&) const override;
		static bool ShowsControl(const TControl&);
		static void RedrawDockClient(TControl&);

		static bool Accepts(const TWinControl& Site, bool Floating = false)
		{
			const auto Policy = Site.DockSitePolicy();
			return (Floating || !Policy.Floating) && Site.GetDockSite() && Policy.AcceptsClients;
		}

		static void CollectDockLayout(const TComponent&, const TComponent&, std::vector<TDockLayoutItem>&);
		static bool ManagesSite(const TWinControl&);
		static bool Guided(const TWinControl&);
		static TControl* SiteDocument(const TWinControl&);
		static void Activate(TControl&);
		static void Refresh(TWinControl&);
		static TControl* ActiveTool(const TWinControl&, const TControl&);
		static void RemoveEntry(TWinControl&, std::vector<TDockEntry>&, const TControl&);
		static TDockArrangement LayoutPanes(const TWinControl&, const std::vector<TDockEntry>&, RECT, TDpi, const TControl* Forced);
		SIZE Minimum(const TWinControl&, TDpi) const override;
		static std::optional<LRESULT> SizerMessage(TWinControl&, HWND, UINT, WPARAM, LPARAM);
		static RECT PaneArea(const TWinControl&, TDpi);
		static void LayoutStrips(TWinControl&, TDpi);
		static void PaintStrips(TWinControl&, HDC, TDpi);
		static void PaintCaption(TWinControl&, HDC, TDpi, HWND, RECT Bar, const TControl&, bool Pinned, bool Active);
		static std::optional<LRESULT> ChromeMessage(TWinControl&, HWND, UINT, LPARAM);
		void FocusChanged(TControl&, bool Gained, HWND Related) const override;
		static TControl* DockedTool(TControl&);
		static void FocusTool(TControl&);
		static void SetAutoHide(TWinControl&, TControl&, TAlign);
		static void SlideOut(TWinControl&, TControl&, bool Sticky);
		static void Collapse(TNativeSession&);
		static void PlaceSlide(TWinControl&);
		static std::optional<LRESULT> AutoHideMessage(TWinControl&, HWND, UINT, LPARAM);
		static LRESULT CALLBACK SlideFrameProc(HWND, UINT, WPARAM, LPARAM);
		static RECT DropRect(TWinControl&, TControl&, TAlign, TControl*);
		static TLogicalSize PresentedSize(const TControl&);
		static TFormGeometry FloatBounds(const TDragSession&);
		static RECT FloatRect(const TControl&, const TFormGeometry&);
		bool Paint(TWinControl&, HDC) const override;
		static void Tiles(TWinControl&, RECT, TDpi, const std::function<void(TControl&, RECT)>&);
		static bool Dock(TControl&, TWinControl&, TAlign, TControl*, bool Floating = false, TDragObject* Gesture = nullptr);
		static void Begin(TControl&, TPixelPoint, bool, int, bool, std::optional<RECT> Grip = std::nullopt);
		static void End(TControl&, bool);
		std::optional<LRESULT> Message(TWinControl&, HWND, UINT, WPARAM, LPARAM) const override;
		void AfterPress(TWinControl&, WPARAM, LPARAM, bool NativeDrag) const override;
	};
} // namespace Detail
