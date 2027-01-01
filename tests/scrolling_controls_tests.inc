#define SCROLL_CHECK(E)                                                                                                                              \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool Ok = static_cast<bool>(E);                                                                                                        \
		CHECK(Ok);                                                                                                                                   \
		if (!Ok)                                                                                                                                     \
			throw TScenarioFailure{};                                                                                                                \
	}                                                                                                                                                \
	while (false)

class TScrollingFixtureForm final : public TForm
{
public:
	explicit TScrollingFixtureForm(TConstructionKey Key)
		: TForm(Key)
	{
	}

	TComponentRef<TPaintBox> PaintSource;
	TComponentRef<TScrollBox> ViewportSource;
	unsigned GraphicClicks = 0, ViewClicks = 0, RootClicks = 0, Paints = 0;
	std::function<void(TComponent&)> EnterObserver;

	void GraphicClick(TComponent& Sender)
	{
		SCROLL_CHECK(&Sender == PaintSource.Get());
		++GraphicClicks;
	}

	void ViewportClick(TComponent& Sender)
	{
		SCROLL_CHECK(&Sender == ViewportSource.Get());
		++ViewClicks;
	}

	void RootClick(TComponent& Sender)
	{
		SCROLL_CHECK(&Sender == this);
		++RootClicks;
	}

	void Paint(TComponent& Sender, TPaintEventArgs& A)
	{
		SCROLL_CHECK(&Sender == PaintSource.Get());
		++Paints;
		A.Canvas.Rectangle(A.Canvas.GetBounds(), TPenValue{ TRgbColor{ 0, 0, 0 }, 0, TPenStyle::Clear, TPenMode::Copy },
			TBrushValue{ TRgbColor{ 20, 80, 140 }, TBrushStyle::Solid });
	}

	void Enter(TComponent& Sender)
	{
		if (EnterObserver)
			EnterObserver(Sender);
	}
};

struct TScrollingFixture
{
	struct TTag
	{
	};

	TNativeFixtureLease<TTag> Lease;

	static TScrollingFixtureForm& ResetRoot(TNativeFixtureLease<TTag>& Owner)
	{
		auto Form = MakeComponent<TScrollingFixtureForm>(TConstructionContext(Owner.Ui()));
		auto& Result = *Form;
		Owner.Host() = std::move(Form);
		return Result;
	}

	TScrollingFixtureForm& Root = ResetRoot(Lease);
	TScrollBox& View = Root.Create<TScrollBox>();
	TButton& Button = Root.Create<TButton>();
	TPaintBox& Canvas = Root.Create<TPaintBox>();
	TBevel& Far = Root.Create<TBevel>();

	TScrollingFixture()
	{
		Root.Name = "ScrollingRoot";
		Root.SetGeometry(TFormGeometry{ { 100, 100 }, { 360, 240 } });
		View.Name = "Viewport";
		View.Parent = &Root;
		View.Align = TAlign::Client;
		Button.Name = "Button";
		Button.Parent = &View;
		Button.SetGeometry(TChildGeometry{ { 600, 700 }, 80, 30 });
		Canvas.Name = "Canvas";
		Canvas.Parent = &View;
		Canvas.SetGeometry(TChildGeometry{ { 800, 950 }, 120, 90 });
		Far.Name = "Far";
		Far.Parent = &View;
		Far.SetGeometry(TChildGeometry{ { 100000, 110000 }, 100, 100 });
		Root.PaintSource = TComponentRef<TPaintBox>(Canvas);
		Root.ViewportSource = TComponentRef<TScrollBox>(View);
		THandlerTable<TScrollingFixtureForm> Handlers(Root);
		Handlers.Register<&TScrollingFixtureForm::GraphicClick>("ScrollingGraphicClick");
		Handlers.Register<&TScrollingFixtureForm::ViewportClick>("ScrollingViewportClick");
		Handlers.Register<&TScrollingFixtureForm::RootClick>("ScrollingRootClick");
		Handlers.Register<&TScrollingFixtureForm::Paint>("ScrollingPaint");
		Handlers.Register<&TScrollingFixtureForm::Enter>("ScrollingEnter");
		Canvas.GetOnClick().BindNamed(Handlers, "ScrollingGraphicClick");
		View.GetOnClick().BindNamed(Handlers, "ScrollingViewportClick");
		Root.GetOnClick().BindNamed(Handlers, "ScrollingRootClick");
		Canvas.GetOnPaint().BindNamed(Handlers, "ScrollingPaint");
		Button.GetOnEnter().BindNamed(Handlers, "ScrollingEnter");
	}

	void Realize()
	{
		RealizeHost(Root, TDesktopPolicy::Hidden);
	}

	void Clean()
	{
		SCROLL_CHECK(!Lease.App().GetLastException() && !Lease.App().GetLastDeferredFailure());
	}
};

void ScrollingModel()
{
	ScrollGeometryModel();
	const auto Before = Failures;
	TUiContext Ui;
	auto View = MakeComponent<TScrollBox>(TConstructionContext(Ui));
	SCROLL_CHECK(View->GetAutoScroll() && View->GetBorderStyle() == TBorderStyle::Single);
	SCROLL_CHECK(View->GetScrollOffset() == TLogicalPoint{});
	SCROLL_CHECK(View->GetGeometry() == TControlGeometry(TChildGeometry{ { 0, 0 }, 185, 41 }));
	SCROLL_CHECK(Throws<std::logic_error>(
		[&]
		{
			(void)View->GetScrollExtent();
		}));
	SCROLL_CHECK(Throws<std::logic_error>(
		[&]
		{
			View->SetScrollOffset({ 1, 2 });
		}));
	SCROLL_CHECK(Throws<std::out_of_range>(
		[&]
		{
			View->SetScrollOffset({ -1, 0 });
		}));
	const auto& Type = TScrollBox::StaticClass();
	SCROLL_CHECK(Type.IsA(TScrollingWinControl::StaticIdentity()));
	SCROLL_CHECK(Type.FindProperty("AutoScroll") && Type.FindProperty("BorderStyle"));
	SCROLL_CHECK(Type.FindProperty("AutoScroll")->GetRole() == TPropertyRole::PersistentValue);
	SCROLL_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			(void)Type.PrepareEdit(
				*View, std::array{ TPropertyAssignment{ "AutoScroll", false }, TPropertyAssignment{ "BorderStyle", std::int64_t{ 0 } } });
		}));
	auto Edit = Type.PrepareEdit(*View, std::array{ TPropertyAssignment{ "AutoScroll", false } });
	Edit.Apply();
	SCROLL_CHECK(Edit.WasPublished() && !View->GetAutoScroll() && View->GetBorderStyle() == TBorderStyle::Single);
	auto Border = Type.PrepareEdit(*View, std::array{ TPropertyAssignment{ "BorderStyle", std::int64_t{ 0 } } });
	Border.Apply();
	SCROLL_CHECK(Border.WasPublished() && View->GetBorderStyle() == TBorderStyle::None);
	SCROLL_CHECK(Throws<std::out_of_range>(
		[&]
		{
			View->SetBorderStyle(static_cast<TBorderStyle>(2));
		}));
	SCROLL_CHECK(!View->GetAutoScroll() && View->GetBorderStyle() == TBorderStyle::None);
	SCROLL_CHECK(!TPanel::StaticClass().FindProperty("AutoScroll") && TForm::StaticClass().FindProperty("AutoScroll"));
	SCROLL_CHECK(
		!std::get<bool>(*TForm::StaticClass().FindDefault("AutoScroll")) && TForm::StaticClass().IsA(TScrollingWinControl::StaticIdentity()));
	if (Failures == Before)
		std::puts("SCROLLING_MODEL defaults=explicit prepared=group_or_property invalid=refused panel_unchanged=1 form_scrolling=1");
}

// Compare native frames after first realization, after resize and with content that fits.
void CheckScrollingFrame(bool Nested)
{
	struct TFrame
	{
		RECT Window{}, Client{}, Bar{};
		TPixelBounds Top{};
	};

	const auto Measure = [&](bool Resize, bool Overflow)
	{
		struct TFrameTag
		{
		};
		TNativeFixtureLease<TFrameTag> Lease;
		auto& Root = *Lease.Host();
		const TFormGeometry Final{ { 100, 100 }, { 400, 280 } };
		Root.SetGeometry(Resize ? TFormGeometry{ { 100, 100 }, { 360, 240 } } : Final);
		Root.SetAutoScroll(!Nested);
		TScrollingWinControl* View = &Root;
		if (Nested)
		{
			auto& Box = Root.Create<TScrollBox>();
			Box.Parent = &Root;
			Box.Align = TAlign::Client;
			View = &Box;
		}
		auto& Far = Root.Create<TButton>();
		Far.Parent = View;
		Far.SetGeometry(TChildGeometry{ { 10, Overflow ? 700 : 80 }, 80, 30 });
		auto& Top = Root.Create<TButton>();
		Top.Parent = View;
		Top.Align = TAlign::Top;
		RealizeHost(Root, TDesktopPolicy::Hidden);
		if (Resize)
			Root.SetGeometry(Final);
		TFrame Frame;
		const auto Window = View->GetHandle();
		SCROLL_CHECK(GetWindowRect(Window, &Frame.Window) && GetClientRect(Window, &Frame.Client));
		SCROLL_CHECK(((GetWindowLongPtrW(Window, GWL_STYLE) & WS_VSCROLL) != 0) == Overflow);
		if (Overflow)
		{
			SCROLLBARINFO Info{ sizeof(Info) };
			SCROLL_CHECK(GetScrollBarInfo(Window, OBJID_VSCROLL, &Info) && !IsRectEmpty(&Info.rcScrollBar));
			Frame.Bar = Info.rcScrollBar;
		}
		Frame.Top = *Top.GetNativeBounds();
		SCROLL_CHECK(Frame.Top.Width == Frame.Client.right);
		return Frame;
	};
	const auto Fresh = Measure(false, true), Resized = Measure(true, true), Fits = Measure(false, false);
	SCROLL_CHECK(EqualRect(&Fresh.Window, &Resized.Window) && EqualRect(&Fresh.Window, &Fits.Window));
	SCROLL_CHECK(EqualRect(&Fresh.Client, &Resized.Client) && EqualRect(&Fresh.Bar, &Resized.Bar) && Fresh.Top == Resized.Top);
	SCROLL_CHECK(Fresh.Client.right + (Fresh.Bar.right - Fresh.Bar.left) == Fits.Client.right && Fresh.Client.bottom == Fits.Client.bottom);
}

void ScrollingRuntime()
{
	const auto Before = Failures;
	TScrollingFixture F;
	auto& GraphicClicks = F.Root.GraphicClicks;
	auto& ViewClicks = F.Root.ViewClicks;
	auto& RootClicks = F.Root.RootClicks;
	F.Realize();
	const auto Dpi = *F.View.GetWindowDpi();
	const auto Source = WriteForm(CaptureForm<TScrollingFixtureForm>(F.Root).GetDocument(), GetBuiltinFormComponents()->GetCatalog());
	const auto Geometry = F.Button.GetGeometry(), GraphicGeometry = F.Canvas.GetGeometry();
	const auto Window = F.View.GetHandle(), Child = F.Button.GetHandle();
	const auto B = *F.Button.GetNativeBounds();
	RECT Old{};
	SCROLL_CHECK(GetWindowRect(Child, &Old));
	F.View.SetScrollOffset({ 50, 60 });
	SCROLL_CHECK(F.View.GetScrollOffset() == (TLogicalPoint{ 50, 60 }));
	const auto Shift = LogicalToPixels(TLogicalPoint{ 50, 60 }, Dpi);
	const auto After = *F.Button.GetNativeBounds();
	SCROLL_CHECK(After.Left == B.Left - Shift.X && After.Top == B.Top - Shift.Y && After.Width == B.Width && After.Height == B.Height);
	RECT Native{};
	SCROLL_CHECK(GetWindowRect(Child, &Native));
	SCROLL_CHECK(Native.left == Old.left - Shift.X && Native.top == Old.top - Shift.Y);
	SCROLL_CHECK(F.View.GetHandle() == Window && F.Button.GetHandle() == Child && F.Button.GetGeometry() == Geometry &&
		F.Canvas.GetGeometry() == GraphicGeometry);
	SCROLL_CHECK(WriteForm(CaptureForm<TScrollingFixtureForm>(F.Root).GetDocument(), GetBuiltinFormComponents()->GetCatalog()) == Source);
	F.View.SetScrollOffset({ 70000, 80000 });
	SCROLL_CHECK(F.View.GetScrollOffset() == (TLogicalPoint{ 70000, 80000 }));
	SCROLLINFO Horizontal{ sizeof(Horizontal), SIF_POS }, Vertical{ sizeof(Vertical), SIF_POS };
	SCROLL_CHECK(GetScrollInfo(Window, SB_HORZ, &Horizontal) && GetScrollInfo(Window, SB_VERT, &Vertical));
	SCROLL_CHECK(Horizontal.nPos == 70000 && Vertical.nPos == 80000);
	F.View.ScrollInView(F.Button);
	const auto RevealedButton = *F.Button.GetNativeBounds();
	SCROLL_CHECK(F.View.GetScrollOffset() == std::get<TChildGeometry>(F.Button.GetGeometry()).Position);
	SCROLL_CHECK(RevealedButton.Left == 0 && RevealedButton.Top == 0);
	auto& Paints = F.Root.Paints;
	F.View.ScrollInView(F.Canvas);
	const auto C = *F.Canvas.GetNativeBounds();
	RECT Client{};
	SCROLL_CHECK(GetClientRect(Window, &Client));
	SCROLL_CHECK(C.Left >= 0 && C.Top >= 0 && C.Left + C.Width <= Client.right && C.Top + C.Height <= Client.bottom);
	TPaintedMemoryDc Dc(Client.right, Client.bottom);
	Dc.Fill(RGB(0, 0, 0));
	NativeSendMessage(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Dc.Get()), PRF_CLIENT);
	SCROLL_CHECK(Paints == 1 && Dc.Pixel(C.Left + C.Width / 2, C.Top + C.Height / 2) == RGB(20, 80, 140));
	const auto Focus = GetFocus();
	const auto Point = MAKELPARAM(C.Left + C.Width / 2, C.Top + C.Height / 2);
	NativeSendMessage(Window, WM_LBUTTONDOWN, MK_LBUTTON, Point);
	NativeSendMessage(Window, WM_LBUTTONUP, 0, Point);
	SCROLL_CHECK(GraphicClicks == 1 && ViewClicks == 0 && RootClicks == 0 && GetFocus() == Focus);
	NativeSendMessage(Window, WM_LBUTTONDOWN, MK_LBUTTON, Point);
	SCROLL_CHECK(GetCapture() == Window);
	NativeSendMessage(Window, WM_VSCROLL, SB_TOP, 0);
	SCROLL_CHECK(GetCapture() != Window);
	NativeSendMessage(Window, WM_LBUTTONUP, 0, Point);
	SCROLL_CHECK(GraphicClicks == 1 && ViewClicks == 0 && RootClicks == 0);
	SCROLL_CHECK(WriteForm(CaptureForm<TScrollingFixtureForm>(F.Root).GetDocument(), GetBuiltinFormComponents()->GetCatalog()) == Source);
	F.Clean();
	CheckScrollingFrame(true);
	if (Failures == Before)
		std::puts("SCROLLING_RUNTIME native_moves=exact source_unchanged=1 ranges32=1 graphic_parent=viewport no_bubble=1 capture_retired=1");
}

void ScrollingInputAndFocus()
{
	const auto Before = Failures;
	TScrollingFixture F;
	F.Realize();
	const auto W = F.View.GetHandle();
	const auto Source = WriteForm(CaptureForm<TScrollingFixtureForm>(F.Root).GetDocument(), GetBuiltinFormComponents()->GetCatalog());
	const auto Last = [&](int Bar)
	{
		SCROLLINFO I{ sizeof(I), SIF_RANGE | SIF_PAGE };
		SCROLL_CHECK(GetScrollInfo(W, Bar, &I));
		return I.nMax - static_cast<int>(I.nPage) + 1;
	};
	NativeSendMessage(W, WM_VSCROLL, SB_BOTTOM, 0);
	SCROLL_CHECK(F.View.GetScrollOffset().Y == Last(SB_VERT));
	NativeSendMessage(W, WM_HSCROLL, SB_BOTTOM, 0);
	SCROLL_CHECK(F.View.GetScrollOffset().X == Last(SB_HORZ));
	NativeSendMessage(W, WM_HSCROLL, SB_TOP, 0);
	NativeSendMessage(W, WM_VSCROLL, SB_TOP, 0);
	SCROLL_CHECK(F.View.GetScrollOffset() == TLogicalPoint{});
	NativeSendMessage(W, WM_VSCROLL, SB_LINEDOWN, 0);
	SCROLL_CHECK(F.View.GetScrollOffset().Y == 8);
	NativeSendMessage(W, WM_VSCROLL, SB_LINEUP, 0);
	SCROLL_CHECK(F.View.GetScrollOffset().Y == 0);
	SCROLLINFO I{ sizeof(I), SIF_PAGE };
	SCROLL_CHECK(GetScrollInfo(W, SB_VERT, &I));
	NativeSendMessage(W, WM_VSCROLL, SB_PAGEDOWN, 0);
	SCROLL_CHECK(F.View.GetScrollOffset().Y == static_cast<int>(I.nPage));
	NativeSendMessage(W, WM_VSCROLL, SB_PAGEUP, 0);
	SCROLL_CHECK(F.View.GetScrollOffset().Y == 0);
	UINT Lines = 0;
	SCROLL_CHECK(SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &Lines, 0));
	NativeSendMessage(W, WM_MOUSEWHEEL, MAKEWPARAM(0, static_cast<WORD>(-WHEEL_DELTA / 2)), 0);
	SCROLL_CHECK(F.View.GetScrollOffset() == TLogicalPoint{});
	NativeSendMessage(W, WM_MOUSEWHEEL, MAKEWPARAM(0, static_cast<WORD>(-WHEEL_DELTA / 2)), 0);
	const auto Step = Lines == WHEEL_PAGESCROLL ? static_cast<std::int64_t>(I.nPage) : static_cast<std::int64_t>(Lines) * 8;
	SCROLL_CHECK(F.View.GetScrollOffset() == (TLogicalPoint{ 0, static_cast<int>(std::min<std::int64_t>(Last(SB_VERT), Step)) }));
	F.View.SetScrollOffset({ 0, 0 });
	unsigned Enters = 0;
	F.Root.EnterObserver = [&](TComponent& Sender)
	{
		SCROLL_CHECK(&Sender == &F.Button);
		++Enters;
		SCROLL_CHECK(F.View.GetScrollOffset() == TLogicalPoint{});
	};
	NativeSendMessage(F.Button.GetHandle(), WM_SETFOCUS, 0, 0);
	SCROLL_CHECK(Enters == 1 && F.View.GetScrollOffset().X > 0 && F.View.GetScrollOffset().Y > 0);
	const auto Revealed = *F.Button.GetNativeBounds();
	RECT FocusClient{};
	SCROLL_CHECK(GetClientRect(W, &FocusClient));
	SCROLL_CHECK(Revealed.Left >= 0 && Revealed.Top >= 0 && Revealed.Left + Revealed.Width <= FocusClient.right &&
		Revealed.Top + Revealed.Height <= FocusClient.bottom);
	const auto Offset = F.View.GetScrollOffset();
	NativeSendMessage(W, WM_VSCROLL, SB_LINEDOWN, reinterpret_cast<LPARAM>(F.Button.GetHandle()));
	SCROLL_CHECK(F.View.GetScrollOffset() == Offset);
	auto Edit = TScrollBox::StaticClass().PrepareEdit(F.View, std::array{ TPropertyAssignment{ "AutoScroll", false } });
	Edit.Apply();
	SCROLL_CHECK(Edit.WasPublished() && !F.View.GetAutoScroll());
	auto Border = TScrollBox::StaticClass().PrepareEdit(F.View, std::array{ TPropertyAssignment{ "BorderStyle", std::int64_t{ 0 } } });
	Border.Apply();
	SCROLL_CHECK(Border.WasPublished() && F.View.GetBorderStyle() == TBorderStyle::None);
	SCROLL_CHECK(F.View.GetScrollOffset() == TLogicalPoint{});
	F.View.SetAutoScroll(true);
	F.View.SetBorderStyle(TBorderStyle::Single);
	SCROLL_CHECK(WriteForm(CaptureForm<TScrollingFixtureForm>(F.Root).GetDocument(), GetBuiltinFormComponents()->GetCatalog()) == Source);
	F.Clean();
	if (Failures == Before)
		std::puts(
			"SCROLLING_INPUT axes=independent native=page_line_home_end wheel=fractional_system_setting focus_reveal=after_enter source_geometry=unchanged");
}

void ScrollingAccessibility()
{
	const auto Before = Failures;
	TScrollingFixture F;
	F.Realize();
	auto Raw = NativeAccessibleRaw(F.View);
	ToolbarInteger(*Raw.Get(), UIA_ControlTypePropertyId, UIA_PaneControlTypeId);
	auto Scroll = NativeAccessiblePattern<IScrollProvider>(*Raw.Get(), UIA_ScrollPatternId);
	BOOL Horizontal = FALSE, Vertical = FALSE;
	double Percent = 0;
	SCROLL_CHECK(Scroll->get_HorizontallyScrollable(&Horizontal) == S_OK && Horizontal);
	SCROLL_CHECK(Scroll->get_VerticallyScrollable(&Vertical) == S_OK && Vertical);
	SCROLL_CHECK(Scroll->SetScrollPercent(50, 50) == S_OK && F.View.GetScrollOffset() == TLogicalPoint{});
	DrainAccessibleSourceCommands();
	SCROLL_CHECK(F.View.GetScrollOffset().X > 0 && F.View.GetScrollOffset().Y > 0);
	SCROLL_CHECK(Scroll->get_HorizontalScrollPercent(&Percent) == S_OK && std::abs(Percent - 50) < .01);
	SCROLL_CHECK(Scroll->SetScrollPercent(101, 0) == E_INVALIDARG && Scroll->SetScrollPercent(NAN, 0) == E_INVALIDARG);
	auto ChildRaw = NativeAccessibleRaw(F.Button);
	auto Item = NativeAccessiblePattern<IScrollItemProvider>(*ChildRaw.Get(), UIA_ScrollItemPatternId);
	SCROLL_CHECK(Item->ScrollIntoView() == S_OK);
	DrainAccessibleSourceCommands();
	const auto B = *F.Button.GetNativeBounds();
	RECT Client{};
	SCROLL_CHECK(GetClientRect(F.View.GetHandle(), &Client));
	SCROLL_CHECK(B.Left >= 0 && B.Top >= 0 && B.Left + B.Width <= Client.right && B.Top + B.Height <= Client.bottom);
	const auto Offset = F.View.GetScrollOffset();
	SCROLL_CHECK(Scroll->SetScrollPercent(100, 100) == S_OK);
	F.View.SetEnabled(false);
	F.View.SetEnabled(true);
	DrainAccessibleSourceCommands();
	SCROLL_CHECK(F.View.GetScrollOffset() == Offset);
	F.View.RecreateHandle();
	SCROLL_CHECK(Scroll->get_HorizontalScrollPercent(&Percent) == UIA_E_ELEMENTNOTAVAILABLE);
	auto New = NativeAccessibleRaw(F.View);
	auto Replacement = NativeAccessiblePattern<IScrollProvider>(*New.Get(), UIA_ScrollPatternId);
	SCROLL_CHECK(Replacement->get_HorizontalScrollPercent(&Percent) == S_OK);
	F.Clean();
	if (Failures == Before)
		std::puts(
			"SCROLLING_UIA pane=1 scroll=queued percentages=validated ancestor_scroll_item=1 disabled_claim=retired recreated_provider=expired");
}

void ScrollingNested()
{
	const auto Before = Failures;
	TScrollingFixture F;
	auto& Inner = F.Root.Create<TScrollBox>();
	Inner.Name = "Inner";
	Inner.Parent = &F.View;
	Inner.SetGeometry(TChildGeometry{ { 500, 600 }, 220, 140 });
	auto& Child = F.Root.Create<TButton>();
	Child.Name = "Nested";
	Child.Parent = &Inner;
	Child.SetGeometry(TChildGeometry{ { 700, 800 }, 80, 25 });
	F.Realize();
	const auto Source = WriteForm(CaptureForm<TScrollingFixtureForm>(F.Root).GetDocument(), GetBuiltinFormComponents()->GetCatalog());
	NativeSendMessage(Child.GetHandle(), WM_SETFOCUS, 0, 0);
	SCROLL_CHECK(Inner.GetScrollOffset().X > 0 && Inner.GetScrollOffset().Y > 0 && F.View.GetScrollOffset().X > 0 && F.View.GetScrollOffset().Y > 0);
	const auto FullyVisible = [](const TControl& C, const TWinControl& Parent)
	{
		const auto B = *C.GetNativeBounds();
		RECT R{};
		SCROLL_CHECK(GetClientRect(Parent.GetHandle(), &R));
		return B.Left >= 0 && B.Top >= 0 && B.Left + B.Width <= R.right && B.Top + B.Height <= R.bottom;
	};
	SCROLL_CHECK(FullyVisible(Child, Inner));
	const auto Bounds = *Child.GetNativeBounds();
	POINT Edges[2]{ { Bounds.Left, Bounds.Top }, { Bounds.Left + Bounds.Width, Bounds.Top + Bounds.Height } };
	SetLastError(0);
	SCROLL_CHECK(MapWindowPoints(Inner.GetHandle(), F.View.GetHandle(), Edges, 2) || !GetLastError());
	RECT OuterClient{};
	SCROLL_CHECK(GetClientRect(F.View.GetHandle(), &OuterClient));
	SCROLL_CHECK(Edges[0].x >= 0 && Edges[0].y >= 0 && Edges[1].x <= OuterClient.right && Edges[1].y <= OuterClient.bottom);
	SCROLL_CHECK(WriteForm(CaptureForm<TScrollingFixtureForm>(F.Root).GetDocument(), GetBuiltinFormComponents()->GetCatalog()) == Source);
	F.View.SetScrollOffset({ 100000, 110000 });
	const auto Old = F.View.GetScrollOffset();
	F.Far.SetVisible(false);
	const auto Clamped = F.View.GetScrollOffset();
	SCROLL_CHECK(Clamped.X < Old.X && Clamped.Y < Old.Y);
	F.Far.SetVisible(true);
	SCROLL_CHECK(F.View.GetScrollOffset() == Clamped);
	SCROLL_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Inner.ScrollInView(F.Button);
		}));
	F.Clean();
	if (Failures == Before)
		std::puts("SCROLLING_NESTED focus=inside_out source=unchanged visibility=extent clamp=automatic unrelated_descendant=refused");
}

void ScrollingDesignProtocol()
{
	const auto Before = Failures;

	struct TScrollingDesignTag
	{
	};

	TNativeFixtureLease<TScrollingDesignTag> Lease;
	auto Root = MakeComponent<TForm>(TConstructionContext(Lease.Ui(), TConstructionMode::Design()));
	Root->SetGeometry(TFormGeometry{ { 0, 0 }, { 360, 240 } });
	auto& View = Root->Create<TScrollBox>();
	View.Parent = Root.get();
	View.Align = TAlign::Client;
	auto& Paint = Root->Create<TPaintBox>();
	Paint.Parent = &View;
	Paint.SetGeometry(TChildGeometry{ { 600, 700 }, 80, 60 });
	auto& Child = Root->Create<TButton>();
	Child.Parent = &View;
	Child.SetGeometry(TChildGeometry{ { 800, 900 }, 90, 30 });
	unsigned Calls = 0;
	Paint.GetOnPaint().BindRuntime(*Root,
		[&](TComponent&, TPaintEventArgs&)
		{
			++Calls;
		});
	Child.GetOnClick().BindRuntime(*Root,
		[&](TComponent&)
		{
			++Calls;
		});
	Child.GetOnEnter().BindRuntime(*Root,
		[&](TComponent&)
		{
			++Calls;
		});
	const auto Geometry = Paint.GetGeometry();
	RealizeHost(*Root, TDesktopPolicy::Hidden);
	View.ScrollInView(Paint);
	SCROLL_CHECK(View.GetScrollOffset().X > 0 && View.GetScrollOffset().Y > 0);
	const auto Offset = View.GetScrollOffset();
	RECT Client{};
	SCROLL_CHECK(GetClientRect(View.GetHandle(), &Client));
	TPaintedMemoryDc Dc(Client.right, Client.bottom);
	NativeSendMessage(View.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Dc.Get()), PRF_CLIENT);
	NativeSendMessage(Child.GetHandle(), BM_CLICK, 0, 0);
	NativeSendMessage(Child.GetHandle(), WM_SETFOCUS, 0, 0);
	auto Raw = NativeAccessibleRaw(View);
	Microsoft::WRL::ComPtr<IUnknown> Pattern;
	SCROLL_CHECK(Raw->GetPatternProvider(UIA_ScrollPatternId, &Pattern) == S_OK && !Pattern);
	auto ChildRaw = NativeAccessibleRaw(Child);
	SCROLL_CHECK(ChildRaw->GetPatternProvider(UIA_ScrollItemPatternId, &Pattern) == S_OK && !Pattern);
	SCROLL_CHECK(Calls == 0 && Paint.GetGeometry() == Geometry && View.GetScrollOffset() == Offset);
	Root->ReleaseHandle();
	SCROLL_CHECK(!Lease.App().GetLastException() && !Lease.App().GetLastDeferredFailure());
	if (Failures == Before)
		std::puts("SCROLLING_DESIGN navigation=programmatic paint_mouse_focus=application_inert runtime_patterns=absent geometry=authored");
}

void ScrollingBarValues()
{
	const auto Before = Failures;
	TUiContext Ui;
	auto View = MakeComponent<TScrollBox>(TConstructionContext(Ui));
	using V = TControlScrollBarValue;
	SCROLL_CHECK(View->GetHorzScrollBar() == V{} && View->GetVertScrollBar() == V{} && V{}.Tracking && V{}.Increment == 8);
	SCROLL_CHECK(Throws<std::out_of_range>(
		[&]
		{
			View->SetHorzScrollBar(V{ 0, 0, 0, false, true });
		}));
	SCROLL_CHECK(Throws<std::out_of_range>(
		[&]
		{
			View->SetHorzScrollBar(V{ 32768, 0, 0, false, true });
		}));
	SCROLL_CHECK(Throws<std::out_of_range>(
		[&]
		{
			View->SetVertScrollBar(V{ 8, 65536, 0, false, true });
		}));
	SCROLL_CHECK(Throws<std::out_of_range>(
		[&]
		{
			View->SetVertScrollBar(V{ 8, 0, -1, false, true });
		}));
	SCROLL_CHECK(View->GetHorzScrollBar() == V{} && View->GetVertScrollBar() == V{} && View->GetAutoScroll());
	// A range write turns AutoScroll off; turning it on clears both ranges.
	View->SetVertScrollBar(V{ 8, 0, 1200, true, true });
	SCROLL_CHECK(!View->GetAutoScroll() && View->GetVertScrollBar().Range == 1200);
	View->SetHorzScrollBar(V{ 8, 0, 900, true, true });
	View->SetAutoScroll(true);
	SCROLL_CHECK(View->GetAutoScroll() && View->GetHorzScrollBar() == V{} && View->GetVertScrollBar() == V{});
	View->SetVertScrollBar(V{ 16, 4, 0, true, true });
	SCROLL_CHECK(View->GetAutoScroll() && View->GetVertScrollBar() == (V{ 16, 4, 0, true, true }));
	const auto& Type = TScrollBox::StaticClass();
	auto Range = Type.PrepareEdit(*View, std::array{ TPropertyAssignment{ "HorzScrollBar", V{ 8, 0, 500, true, true } } });
	Range.Apply();
	SCROLL_CHECK(Range.WasPublished() && !View->GetAutoScroll() && View->GetHorzScrollBar().Range == 500 &&
		View->GetVertScrollBar() == (V{ 16, 4, 0, true, true }));
	auto Automatic = Type.PrepareEdit(*View, std::array{ TPropertyAssignment{ "AutoScroll", true } });
	Automatic.Apply();
	SCROLL_CHECK(View->GetAutoScroll() && View->GetHorzScrollBar() == V{} && View->GetVertScrollBar() == (V{ 16, 4, 0, true, true }));
	SCROLL_CHECK(Throws<std::exception>(
		[&]
		{
			(void)Type.PrepareEdit(
				*View, std::array{ TPropertyAssignment{ "AutoScroll", true }, TPropertyAssignment{ "VertScrollBar", V{ 8, 0, 10, false, true } } });
		}));
	SCROLL_CHECK(View->GetAutoScroll() && View->GetVertScrollBar() == (V{ 16, 4, 0, true, true }));
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	SCROLL_CHECK(!Form->GetAutoScroll() && Form->GetHorzScrollBar() == V{} && Form->GetVertScrollBar() == V{});
	Form->SetVertScrollBar(V{ 8, 0, 600, false, true });
	SCROLL_CHECK(!Form->GetAutoScroll() && Form->GetVertScrollBar().Range == 600);
	Form->SetAutoScroll(true);
	SCROLL_CHECK(Form->GetAutoScroll() && Form->GetVertScrollBar() == (V{ 8, 0, 0, false, true }));
	if (Failures == Before)
		std::puts(
			"SCROLLING_BAR_VALUES defaults=exact members=validated range_clears_auto=1 auto_clears_ranges=1 prepared=coupled conflict=refused form=1");
}

void ScrollingBarBehavior()
{
	const auto Before = Failures;
	TScrollingFixture F;
	F.Realize();
	const auto W = F.View.GetHandle();
	using V = TControlScrollBarValue;
	const auto Page = [&](int Bar)
	{
		SCROLLINFO I{ sizeof(I), SIF_PAGE };
		SCROLL_CHECK(GetScrollInfo(W, Bar, &I));
		return static_cast<int>(I.nPage);
	};
	const auto Style = [&]
	{
		return static_cast<DWORD>(GetWindowLongPtrW(W, GWL_STYLE));
	};
	// A fresh viewport follows the native thumb on both axes before release.
	SCROLLINFO Thumb{ sizeof(Thumb), SIF_POS };
	Thumb.nPos = 300;
	SetScrollInfo(W, SB_HORZ, &Thumb, FALSE);
	NativeSendMessage(W, WM_HSCROLL, MAKEWPARAM(SB_THUMBTRACK, 300), 0);
	SCROLL_CHECK(F.View.GetScrollOffset() == (TLogicalPoint{ 300, 0 }));
	Thumb.nPos = 70000;
	SetScrollInfo(W, SB_VERT, &Thumb, FALSE);
	NativeSendMessage(W, WM_VSCROLL, MAKEWPARAM(SB_THUMBTRACK, LOWORD(Thumb.nPos)), 0);
	SCROLL_CHECK(F.View.GetScrollOffset() == (TLogicalPoint{ 300, 70000 }));
	F.View.SetScrollOffset({});
	F.View.SetVertScrollBar(V{ 20, 0, 0, true, true });
	NativeSendMessage(W, WM_VSCROLL, SB_LINEDOWN, 0);
	SCROLL_CHECK(F.View.GetScrollOffset().Y == 20);
	NativeSendMessage(W, WM_VSCROLL, SB_LINEUP, 0);
	SCROLL_CHECK(F.View.GetScrollOffset().Y == 0);
	UINT Lines = 0;
	SCROLL_CHECK(SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &Lines, 0));
	NativeSendMessage(W, WM_MOUSEWHEEL, MAKEWPARAM(0, static_cast<WORD>(-WHEEL_DELTA)), 0);
	SCROLL_CHECK(F.View.GetScrollOffset().Y == Detail::ScrollWheelDistance(Lines, Page(SB_VERT), 20));
	F.View.SetScrollOffset({ 0, 0 });
	// Without tracking the content follows the thumb only on release.
	F.View.SetVertScrollBar(V{ 20, 0, 0, false, true });
	Thumb.nPos = 300;
	SetScrollInfo(W, SB_VERT, &Thumb, FALSE);
	NativeSendMessage(W, WM_VSCROLL, MAKEWPARAM(SB_THUMBTRACK, 300), 0);
	SCROLL_CHECK(F.View.GetScrollOffset().Y == 0);
	NativeSendMessage(W, WM_VSCROLL, MAKEWPARAM(SB_THUMBPOSITION, 300), 0);
	SCROLL_CHECK(F.View.GetScrollOffset().Y == 300);
	F.View.SetVertScrollBar(V{ 20, 0, 0, true, true });
	Thumb.nPos = 500;
	SetScrollInfo(W, SB_VERT, &Thumb, FALSE);
	NativeSendMessage(W, WM_VSCROLL, MAKEWPARAM(SB_THUMBTRACK, 500), 0);
	SCROLL_CHECK(F.View.GetScrollOffset().Y == 500);
	// A hidden axis keeps its origin at zero and ignores input and reveal.
	F.View.SetScrollOffset({ 50, 60 });
	F.View.SetHorzScrollBar(V{ 8, 0, 0, false, false });
	SCROLL_CHECK(F.View.GetScrollOffset() == (TLogicalPoint{ 0, 60 }) && !(Style() & WS_HSCROLL) && (Style() & WS_VSCROLL));
	NativeSendMessage(W, WM_HSCROLL, SB_LINEDOWN, 0);
	NativeSendMessage(W, WM_MOUSEHWHEEL, MAKEWPARAM(0, static_cast<WORD>(WHEEL_DELTA)), 0);
	SCROLL_CHECK(F.View.GetScrollOffset().X == 0);
	F.View.ScrollInView(F.Far);
	SCROLL_CHECK(F.View.GetScrollOffset().X == 0 && F.View.GetScrollOffset().Y > 60);
	F.View.SetHorzScrollBar(V{});
	SCROLL_CHECK(Style() & WS_HSCROLL);
	// Margin widens the reveal target for ScrollInView and focus reveal.
	F.View.SetHorzScrollBar(V{ 8, 10, 0, false, true });
	F.View.SetVertScrollBar(V{ 8, 12, 0, false, true });
	F.View.SetScrollOffset({ 70000, 80000 });
	F.View.ScrollInView(F.Button);
	SCROLL_CHECK(F.View.GetScrollOffset() == (TLogicalPoint{ 590, 688 }));
	F.View.SetScrollOffset({ 70000, 80000 });
	NativeSendMessage(F.Button.GetHandle(), WM_SETFOCUS, 0, 0);
	SCROLL_CHECK(F.View.GetScrollOffset() == (TLogicalPoint{ 590, 688 }));
	// An explicit range scrolls only its own axis while AutoScroll is off.
	F.View.SetHorzScrollBar(V{});
	F.View.SetVertScrollBar(V{ 8, 0, 1200, false, true });
	SCROLL_CHECK(!F.View.GetAutoScroll() && !(Style() & WS_HSCROLL) && (Style() & WS_VSCROLL) && F.View.GetScrollOffset().X == 0);
	SCROLL_CHECK(std::abs(F.View.GetScrollExtent().Height - 1200) <= 1);
	F.View.SetAutoScroll(true);
	SCROLL_CHECK(F.View.GetVertScrollBar() == (V{ 8, 0, 0, false, true }) && F.View.GetScrollExtent().Height >= 110000);
	F.Clean();
	if (Failures == Before)
		std::puts(
			"SCROLLING_BAR_BEHAVIOR increment=line_wheel tracking=release_or_drag hidden_axis=suspended margin=reveal_focus range=explicit_axis");
}

bool ScrollPatternAvailabilityRaise(const Detail::TNativeAccessibilityTestAccess::TObservation& O) noexcept
{
	return std::string_view(O.Event) == "property-raise" && O.Result == UIA_IsScrollPatternAvailablePropertyId && O.Part == 0;
}

class TScrollingResizeButton final : public TButton
{
public:
	explicit TScrollingResizeButton(TConstructionKey Key)
		: TButton(Key)
	{
	}

	std::function<void()> OnSize;

protected:
	void Resize(TPixelSize) override
	{
		if (OnSize)
		{
			auto Call = std::move(OnSize);
			OnSize = {};
			Call();
		}
	}
};

class TScrollingResizeProbe final : public TScrollBox
{
public:
	explicit TScrollingResizeProbe(TConstructionKey Key)
		: TScrollBox(Key)
	{
	}

	std::function<void()> OnSize;

protected:
	void Resize(TPixelSize) override
	{
		if (OnSize)
		{
			auto Call = std::move(OnSize);
			OnSize = {};
			Call();
		}
	}
};

void ScrollingFormAutoScroll()
{
	const auto Before = Failures;
	{
		struct TFormScrollTag
		{
		};

		TNativeFixtureLease<TFormScrollTag> Lease;
		auto& Root = *Lease.Host();
		Root.SetGeometry(TFormGeometry{ { 0, 0 }, { 360, 240 } });
		auto& Child = Root.Create<TButton>();
		Child.Parent = &Root;
		Child.SetGeometry(TChildGeometry{ { 600, 700 }, 80, 30 });
		RealizeHost(Root, TDesktopPolicy::Hidden);
		const auto W = Root.GetHandle();
		const auto Authored = *Child.GetNativeBounds();
		const auto Style = [&]
		{
			return static_cast<DWORD>(GetWindowLongPtrW(W, GWL_STYLE));
		};
		const auto Pattern = [&]
		{
			auto Raw = NativeAccessibleRaw(Root);
			Microsoft::WRL::ComPtr<IUnknown> P;
			SCROLL_CHECK(Raw->GetPatternProvider(UIA_ScrollPatternId, &P) == S_OK);
			return static_cast<bool>(P);
		};
		SCROLL_CHECK(!Root.GetAutoScroll() && !(Style() & (WS_HSCROLL | WS_VSCROLL)) && !Pattern());
		TAccessiblePublicationTrace Availability(W, nullptr, ScrollPatternAvailabilityRaise);
		Root.ScrollInView(Child);
		SCROLL_CHECK(Root.GetScrollOffset() == TLogicalPoint{});
		Root.SetAutoScroll(true);
		SCROLL_CHECK((Style() & WS_HSCROLL) && (Style() & WS_VSCROLL) && Pattern());
		SCROLL_CHECK(Availability.Entries().size() == 1);
		Root.ScrollInView(Child);
		const auto B = *Child.GetNativeBounds();
		RECT Client{};
		SCROLL_CHECK(GetClientRect(W, &Client));
		SCROLL_CHECK(Root.GetScrollOffset().X > 0 && Root.GetScrollOffset().Y > 0);
		SCROLL_CHECK(B.Left >= 0 && B.Top >= 0 && B.Left + B.Width <= Client.right && B.Top + B.Height <= Client.bottom);
		NativeSendMessage(W, WM_VSCROLL, SB_TOP, 0);
		SCROLL_CHECK(Root.GetScrollOffset().Y == 0);
		Root.SetAutoScroll(true);
		Root.SetCaption(L"Scrolling form");
		SCROLL_CHECK(Availability.Entries().size() == 1);
		Root.SetAutoScroll(false);
		SCROLL_CHECK(Root.GetScrollOffset() == TLogicalPoint{} && !(Style() & (WS_HSCROLL | WS_VSCROLL)) && !Pattern());
		SCROLL_CHECK(Availability.Entries().size() == 2);
		SCROLL_CHECK(*Child.GetNativeBounds() == Authored && Root.GetHandle() == W);
		SCROLL_CHECK(!Lease.App().GetLastException() && !Lease.App().GetLastDeferredFailure());
	}
	{
		// Content that fits leaves the scroll geometry unchanged across the transition.
		struct TFormFitScrollTag
		{
		};

		TNativeFixtureLease<TFormFitScrollTag> Lease;
		auto& Root = *Lease.Host();
		Root.SetGeometry(TFormGeometry{ { 0, 0 }, { 360, 240 } });
		auto& Child = Root.Create<TButton>();
		Child.Parent = &Root;
		Child.SetGeometry(TChildGeometry{ { 10, 10 }, 80, 30 });
		RealizeHost(Root, TDesktopPolicy::Hidden);
		const auto W = Root.GetHandle();
		const auto Authored = *Child.GetNativeBounds();
		const auto Pattern = [&]
		{
			auto Raw = NativeAccessibleRaw(Root);
			Microsoft::WRL::ComPtr<IUnknown> P;
			SCROLL_CHECK(Raw->GetPatternProvider(UIA_ScrollPatternId, &P) == S_OK);
			return static_cast<bool>(P);
		};
		SCROLL_CHECK(!Pattern());
		TAccessiblePublicationTrace Availability(W, nullptr, ScrollPatternAvailabilityRaise);
		Root.SetAutoScroll(true);
		SCROLL_CHECK(Pattern() && Availability.Entries().size() == 1);
		Root.SetAutoScroll(true);
		SCROLL_CHECK(Availability.Entries().size() == 1);
		Root.SetAutoScroll(false);
		SCROLL_CHECK(!Pattern() && Availability.Entries().size() == 2);
		SCROLL_CHECK(*Child.GetNativeBounds() == Authored && Root.GetScrollOffset() == TLogicalPoint{});
		SCROLL_CHECK(!Lease.App().GetLastException() && !Lease.App().GetLastDeferredFailure());
	}
	{
		struct TFormDesignScrollTag
		{
		};

		TNativeFixtureLease<TFormDesignScrollTag> Lease;
		auto Root = MakeComponent<TForm>(TConstructionContext(Lease.Ui(), TConstructionMode::Design()));
		Root->SetGeometry(TFormGeometry{ { 0, 0 }, { 360, 240 } });
		Root->SetAutoScroll(true);
		auto& Child = Root->Create<TButton>();
		Child.Parent = Root.get();
		Child.SetGeometry(TChildGeometry{ { 800, 900 }, 90, 30 });
		const auto Geometry = Child.GetGeometry();
		RealizeHost(*Root, TDesktopPolicy::Hidden);
		const auto Style = static_cast<DWORD>(GetWindowLongPtrW(Root->GetHandle(), GWL_STYLE));
		SCROLL_CHECK((Style & WS_HSCROLL) && (Style & WS_VSCROLL));
		Root->ScrollInView(Child);
		SCROLL_CHECK(Root->GetScrollOffset().X > 0 && Root->GetScrollOffset().Y > 0 && Child.GetGeometry() == Geometry);
		Root->ReleaseHandle();
		SCROLL_CHECK(!Lease.App().GetLastException() && !Lease.App().GetLastDeferredFailure());
	}
	{
		// A form root whose layout fails after its scroll projection was published keeps its window,
		// stays pending and republishes the complete projection on the next pump.
		struct TBarState
		{
			DWORD Style;
			std::array<SCROLLINFO, 2> Info;
		};

		const auto Bars = [](HWND W)
		{
			TBarState R{ static_cast<DWORD>(GetWindowLongPtrW(W, GWL_STYLE)) & (WS_HSCROLL | WS_VSCROLL), {} };
			for (const int Bar : { SB_HORZ, SB_VERT })
			{
				auto& I = R.Info[Bar];
				I.cbSize = sizeof(I);
				I.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
				SCROLL_CHECK(GetScrollInfo(W, Bar, &I));
			}
			return R;
		};
		const auto Same = [](const TBarState& A, const TBarState& B)
		{
			if (A.Style != B.Style)
				return false;
			for (const int Bar : { SB_HORZ, SB_VERT })
				if (A.Info[Bar].nMin != B.Info[Bar].nMin || A.Info[Bar].nMax != B.Info[Bar].nMax || A.Info[Bar].nPage != B.Info[Bar].nPage ||
					A.Info[Bar].nPos != B.Info[Bar].nPos)
					return false;
			return true;
		};
		// Vertical overflow; the top-aligned button spans the viewport width, so a form resize changes
		// the vertical page and resizes the button inside the form's own layout pass.
		const auto Build = [](TForm& Root, TFormGeometry Geometry) -> TScrollingResizeButton&
		{
			Root.SetGeometry(Geometry);
			Root.SetAutoScroll(true);
			auto& Far = Root.Create<TButton>();
			Far.Parent = &Root;
			Far.SetGeometry(TChildGeometry{ { 10, 700 }, 80, 30 });
			auto& Top = Root.Create<TScrollingResizeButton>();
			Top.Parent = &Root;
			Top.Align = TAlign::Top;
			RealizeHost(Root, TDesktopPolicy::Hidden);
			return Top;
		};
		const TFormGeometry Initial{ { 0, 0 }, { 360, 240 } }, Final{ { 0, 0 }, { 400, 280 } };
		TBarState Fresh{};
		{
			struct TFormFreshScrollTag
			{
			};

			TNativeFixtureLease<TFormFreshScrollTag> Lease;
			Build(*Lease.Host(), Final);
			Fresh = Bars(Lease.Host()->GetHandle());
		}

		struct TFormFailScrollTag
		{
		};

		TNativeFixtureLease<TFormFailScrollTag> Lease;
		auto& Root = *Lease.Host();
		auto& Top = Build(Root, Initial);
		const auto W = Root.GetHandle();
		const auto Published = Bars(W);
		unsigned Receipts = 0;
		Lease.App().GetOnDeferredFailure().BindRuntime(Root,
			[&](std::exception_ptr, TDeferredSource)
			{
				++Receipts;
			});
		Top.OnSize = []
		{
			throw std::runtime_error("Scrolling form placement failure");
		};
		SCROLL_CHECK(Throws<std::runtime_error>(
			[&]
			{
				Root.SetGeometry(Final);
			}));
		SCROLL_CHECK(Root.GetHandle() == W && Root.GetLayoutPending() && Root.GetLayoutStatus() == TLayoutStatus::Failed);
		SCROLL_CHECK(Bars(W).Info[SB_VERT].nPage != Published.Info[SB_VERT].nPage);
		TPumpNoop Noop;
		SCROLL_CHECK(SetWindowSubclass(W, TPumpNoop::Message, 0x7E3, reinterpret_cast<DWORD_PTR>(&Noop)));
		TPumpAccess::WithPump(
			Root,
			+[](TForm& F, Detail::TPumpFrame& Pump, void* Data)
			{
				auto& P = *static_cast<TPumpNoop*>(Data);
				int Quit = 0;
				SCROLL_CHECK(PostMessageW(F.GetHandle(), TPumpNoop::MessageId, 1, 2));
				while (!P.Calls)
					SCROLL_CHECK(TPumpAccess::PumpStep(F, Pump, Quit));
			},
			&Noop);
		SCROLL_CHECK(Root.GetHandle() == W && !Root.GetLayoutPending() && Root.GetLayoutStatus() == TLayoutStatus::Ready && Same(Bars(W), Fresh));
		SCROLL_CHECK(Receipts == 0 && !Lease.App().GetLastException());
	}
	CheckScrollingFrame(false);
	if (Failures == Before)
		std::puts(
			"SCROLLING_FORM default=off runtime=bars_reveal_pattern pattern_event=once_per_transition off_restores=authored failed_layout=same_window_retry design=projected_bars geometry=authored");
}

void ScrollingCompletionOwnership()
{
	const auto Before = Failures;
	for (const bool Supersede : { false, true })
	{
		struct TScrollingCompletionTag
		{
		};

		TNativeFixtureLease<TScrollingCompletionTag> Lease;
		auto& Root = *Lease.Host();
		Root.SetGeometry(TFormGeometry{ { 0, 0 }, { 360, 240 } });
		auto& View = Root.Create<TScrollingResizeProbe>();
		View.Parent = &Root;
		View.Align = TAlign::Client;
		auto& Child = Root.Create<TButton>();
		Child.Parent = &View;
		Child.SetGeometry(TChildGeometry{ { 600, 700 }, 80, 30 });
		RealizeHost(Root, TDesktopPolicy::Hidden);
		unsigned Calls = 0;
		View.OnSize = [&]
		{
			++Calls;
			if (Supersede)
			{
				View.SetBorderStyle(TBorderStyle::Single);
				View.RecreateHandle();
			}
			else
				throw std::runtime_error("Scrolling frame completion failure");
		};
		auto Write = TScrollBox::StaticClass().PrepareEdit(View, std::array{ TPropertyAssignment{ "BorderStyle", std::int64_t{ 0 } } });
		SCROLL_CHECK(Throws<std::exception>(
						 [&]
						 {
							 Write.Apply();
						 }) &&
			Write.WasPublished() && Calls == 1);
		if (Supersede)
		{
			SCROLL_CHECK(View.GetBorderStyle() == TBorderStyle::Single && View.HandleAllocated());
			View.ScrollInView(Child);
			SCROLL_CHECK(View.GetScrollOffset().Y > 0);
		}
		else
		{
			SCROLL_CHECK(View.GetBorderStyle() == TBorderStyle::None && !Detail::TLayoutTestAccess::FailureState(View).Published);
			View.RecreateHandle();
			View.ScrollInView(Child);
			SCROLL_CHECK(View.GetScrollOffset().Y > 0 && View.HandleAllocated());
		}
		SCROLL_CHECK(!Lease.App().GetLastException());
	}
	if (Failures == Before)
		std::puts("SCROLLING_COMPLETION published_source=retained failed_view=retired replacement=preserved recovery=real_recreation");
}

#undef SCROLL_CHECK
