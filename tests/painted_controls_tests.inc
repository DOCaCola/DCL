#define GRAPHIC_CHECK(E)                                                                                                                             \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool GraphicOk = static_cast<bool>(E);                                                                                                 \
		CHECK(GraphicOk);                                                                                                                            \
		if (!GraphicOk)                                                                                                                              \
		{                                                                                                                                            \
			std::fprintf(stderr, "PAINTED_OPERAND line=%d expression=%s\n", __LINE__, #E);                                                           \
			throw TScenarioFailure{};                                                                                                                \
		}                                                                                                                                            \
	}                                                                                                                                                \
	while (false)

struct TPaintedFixture
{
	struct TTag
	{
	};

	TNativeFixtureLease<TTag> Lease;
	TForm& Root = *Lease.Host();

	explicit TPaintedFixture(std::string_view Expected = {})
		: Lease(Expected)
	{
		Root.SetGeometry(TFormGeometry{ { 100, 100 }, { 240, 180 } });
		Root.SetBackgroundColor(TRgbColor{ 17, 31, 47 });
	}

	void Realize()
	{
		RealizeHost(Root, TDesktopPolicy::Hidden);
	}

	void Print(TPaintedMemoryDc& Dc, LPARAM Flags = PRF_CLIENT)
	{
		NativeSendMessage(Root.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Dc.Get()), Flags);
	}

	void Send(UINT Message, WPARAM W, TPixelPoint Point)
	{
		NativeSendMessage(Root.GetHandle(), Message, W, MAKELPARAM(Point.X, Point.Y));
	}

	void Clean()
	{
		GRAPHIC_CHECK(!GetCapture() && !Lease.App().GetLastException() && !Lease.App().GetLastDeferredFailure());
	}
};

TPixelPoint GraphicInside(const TControl& C)
{
	const auto B = C.GetNativeBounds();
	GRAPHIC_CHECK(B && B->Width > 4 && B->Height > 4);
	return { B->Left + B->Width / 2, B->Top + B->Height / 2 };
}

void PaintedControlModel()
{
	TPaintedFixture F;
	auto& Paint = F.Root.Create<TPaintBox>();
	auto& Bevel = F.Root.Create<TBevel>();
	GRAPHIC_CHECK(!dynamic_cast<TWinControl*>(&Paint) && !dynamic_cast<TWinControl*>(&Bevel));
	GRAPHIC_CHECK(!TGraphicControl::StaticClass().CanConstruct());
	GRAPHIC_CHECK(TGraphicControl::StaticClass().GetVisualCapabilities().Windowless);
	GRAPHIC_CHECK(Paint.GetGeometry() == TControlGeometry(TChildGeometry{ { 0, 0 }, 105, 105 }));
	GRAPHIC_CHECK(Bevel.GetGeometry() == TControlGeometry(TChildGeometry{ { 0, 0 }, 50, 50 }));
	GRAPHIC_CHECK(Paint.GetBackgroundColor() == TColorValue{ TParentColor{} } && Paint.GetTextColor() == TColorValue{ TParentColor{} });
	GRAPHIC_CHECK(Bevel.GetShape() == TBevelShape::Box && Bevel.GetStyle() == TBevelStyle::Lowered);
	for (const auto* Type : { &TPaintBox::StaticClass(), &TBevel::StaticClass() })
	{
		GRAPHIC_CHECK(Type->FindProperty("Padding") && Type->FindProperty("Margins") && Type->FindProperty("AlignWithMargins"));
		GRAPHIC_CHECK(Type->FindProperty("MaxWidth") && Type->FindProperty("Anchors") && Type->FindProperty("Hint"));
		GRAPHIC_CHECK(!Type->FindEvent("OnEnter") && !Type->FindEvent("OnKeyDown"));
		for (const auto* Name : { "OnClick", "OnDblClick", "OnMouseDown", "OnMouseUp", "OnMouseMove", "OnMouseEnter", "OnMouseLeave" })
			GRAPHIC_CHECK(Type->FindEvent(Name));
	}
	GRAPHIC_CHECK(TPaintBox::StaticClass().FindEvent("OnPaint")->GetSignature() == TEvent<TPaintEventArgs&>::Signature());
	GRAPHIC_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Bevel.SetShape(static_cast<TBevelShape>(7));
		}));
	GRAPHIC_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Bevel.SetStyle(static_cast<TBevelStyle>(2));
		}));
	auto Stale = TBevel::StaticClass().PrepareEdit(Bevel, std::array{ TPropertyAssignment{ "Shape", std::int64_t{ 1 } } });
	Bevel.SetStyle(TBevelStyle::Raised);
	GRAPHIC_CHECK(!Stale.IsCurrent());
	auto ShapeEdit = TBevel::StaticClass().PrepareEdit(Bevel, std::array{ TPropertyAssignment{ "Shape", std::int64_t{ 6 } } });
	ShapeEdit.Apply();
	auto StyleEdit = TBevel::StaticClass().PrepareEdit(Bevel, std::array{ TPropertyAssignment{ "Style", std::int64_t{ 0 } } });
	StyleEdit.Apply();
	GRAPHIC_CHECK(Bevel.GetShape() == TBevelShape::Spacer && Bevel.GetStyle() == TBevelStyle::Lowered);
	Paint.Parent = &F.Root;
	Bevel.Parent = &F.Root;
	F.Realize();
	GRAPHIC_CHECK(GetWindow(F.Root.GetHandle(), GW_CHILD) == nullptr);
	GRAPHIC_CHECK(Paint.GetNativeBounds() && Bevel.GetNativeBounds());
	const auto Logical = Paint.GetGeometry();
	GRAPHIC_CHECK(
		Paint.GetNativeBounds() == std::optional<TPixelBounds>{ LogicalToPixels(TLogicalBounds{ 0, 0, 105, 105 }, *F.Root.GetWindowDpi()) });
	Detail::TFormTestAccess::QueueProjectionAtCurrentDpi(F.Root);
	CompleteThemeNotification(F.Root);
	GRAPHIC_CHECK(Paint.GetGeometry() == Logical);
	Paint.SetMinWidth(140);
	Paint.SetMinHeight(120);
	const auto Minimum = LogicalToPixels(TLogicalSize{ 140, 120 }, *F.Root.GetWindowDpi());
	GRAPHIC_CHECK(Paint.GetMinWidth() == 140 && Paint.GetMinHeight() == 120 && Paint.GetGeometry() == Logical);
	Paint.SetAlign(TAlign::Top);
	GRAPHIC_CHECK(Paint.GetAlign() == TAlign::Top && Paint.GetGeometry() == Logical);
	GRAPHIC_CHECK(Paint.GetNativeBounds()->Width >= Minimum.Width && Paint.GetNativeBounds()->Height >= Minimum.Height);
	Paint.SetAlign(TAlign::None);
	F.Clean();
	std::puts("PAINTED_MODEL windowless=2 properties=15,15 typed_paint=1 layout_projection=actual_parent_dpi focus_events=absent native_children=0");
}

void PaintedComposition()
{
	TPaintedFixture F;
	F.Realize();
	RECT Client{};
	GRAPHIC_CHECK(GetClientRect(F.Root.GetHandle(), &Client));
	const TPixelPoint Outside{ Client.right, Client.bottom };
	TPaintedMemoryDc Before(Outside.X + 1, Outside.Y + 1), After(Outside.X + 1, Outside.Y + 1), Layer(Outside.X + 1, Outside.Y + 1);
	constexpr COLORREF Sentinel = RGB(211, 43, 91), Ink = RGB(23, 107, 199);
	Before.Fill(Sentinel);
	NativeSendMessage(F.Root.GetHandle(), WM_ERASEBKGND, reinterpret_cast<WPARAM>(Before.Get()), 0);
	F.Print(Before);
	auto& Paint = F.Root.Create<TPaintBox>();
	Paint.Parent = &F.Root;
	Paint.SetGeometry(TChildGeometry{ { 10, 10 }, 60, 50 });
	unsigned Calls = 0;
	Paint.GetOnPaint().BindRuntime(F.Root,
		[&](TComponent& Sender, TPaintEventArgs& A)
		{
			++Calls;
			GRAPHIC_CHECK(&Sender == &Paint && A.Canvas.GetDpi() == *F.Root.GetWindowDpi());
			GRAPHIC_CHECK(A.UpdateBounds == A.Canvas.GetUpdateBounds());
			const auto PixelCanvas = LogicalToPixels(A.Canvas.GetBounds(), A.Canvas.GetDpi());
			GRAPHIC_CHECK(PixelCanvas.Width >= Paint.GetNativeBounds()->Width && PixelCanvas.Height >= Paint.GetNativeBounds()->Height);
			A.Canvas.Rectangle({ -100, -100, 500, 500 }, TPenValue{ TRgbColor{ 0, 0, 0 }, 0, TPenStyle::Clear, TPenMode::Copy },
				TBrushValue{ TRgbColor{ 23, 107, 199 }, TBrushStyle::Solid });
		});
	Layer.Fill(Sentinel);
	F.Print(Layer);
	GRAPHIC_CHECK(Calls == 1);
	const auto B = *Paint.GetNativeBounds();
	const auto P = GraphicInside(Paint);
	GRAPHIC_CHECK(Layer.Pixel(P.X, P.Y) == Ink && Layer.Pixel(B.Left - 1, B.Top - 1) == Before.Pixel(B.Left - 1, B.Top - 1));
	GRAPHIC_CHECK(Layer.Pixel(Outside.X, Outside.Y) == Sentinel);
	auto& Top = F.Root.Create<TPaintBox>();
	Top.Parent = &F.Root;
	Top.SetGeometry(Paint.GetGeometry());
	Top.GetOnPaint().BindRuntime(F.Root,
		[&](TComponent&, TPaintEventArgs& A)
		{
			A.Canvas.Rectangle(A.Canvas.GetBounds(), TPenValue{ TRgbColor{ 0, 0, 0 }, 0, TPenStyle::Clear, TPenMode::Copy },
				TBrushValue{ TRgbColor{ 90, 180, 30 }, TBrushStyle::Solid });
		});
	Layer.Fill(Sentinel);
	F.Print(Layer);
	GRAPHIC_CHECK(Layer.Pixel(P.X, P.Y) == RGB(90, 180, 30));
	Top.Visible = false;
	Layer.Fill(Sentinel);
	F.Print(Layer);
	GRAPHIC_CHECK(Layer.Pixel(P.X, P.Y) == Ink);
	Layer.Fill(Sentinel);
	const auto Saved = SaveDC(Layer.Get());
	GRAPHIC_CHECK(Saved);
	GRAPHIC_CHECK(IntersectClipRect(Layer.Get(), P.X, P.Y, B.Left + B.Width, B.Top + B.Height) != ERROR);
	F.Print(Layer);
	GRAPHIC_CHECK(RestoreDC(Layer.Get(), Saved));
	GRAPHIC_CHECK(Layer.Pixel(P.X, P.Y) == Ink && Layer.Pixel(B.Left + 1, B.Top + 1) == Sentinel);
	auto& Native = F.Root.Create<TPanel>();
	Native.Parent = &F.Root;
	Native.SetGeometry(Paint.GetGeometry());
	Native.Realize();
	Layer.Fill(Sentinel);
	const auto Prior = Calls;
	F.Print(Layer);
	GRAPHIC_CHECK(Calls == Prior && Layer.Pixel(P.X, P.Y) == Before.Pixel(P.X, P.Y));
	Native.Visible = false;
	Layer.Fill(Sentinel);
	F.Print(Layer);
	GRAPHIC_CHECK(Layer.Pixel(P.X, P.Y) == Ink);
	F.Root.Erase(Native);
	F.Root.Erase(Top);
	F.Root.Erase(Paint);
	After.Fill(Sentinel);
	NativeSendMessage(F.Root.GetHandle(), WM_ERASEBKGND, reinterpret_cast<WPARAM>(After.Get()), 0);
	F.Print(After);
	GRAPHIC_CHECK(Before.Equals(After));
	F.Clean();
	std::puts(
		"PAINTED_COMPOSITION memory_only=1 clip=child,client graphic_order=back_to_front native_sibling=excluded no_graphics_original_path=byte_exact");
}

void PaintedCanvasOperations()
{
	TPaintedFixture F;
	auto& Paint = F.Root.Create<TPaintBox>();
	Paint.Parent = &F.Root;
	Paint.SetGeometry(TChildGeometry{ { 10, 10 }, 80, 70 });
	unsigned Calls = 0;
	TPaintedMemoryDc Dc(400, 300);
	Paint.GetOnPaint().BindRuntime(F.Root,
		[&](TComponent&, TPaintEventArgs& A)
		{
			++Calls;
			const TPenValue Pen{ TRgbColor{ 5, 15, 25 }, 1, TPenStyle::Solid, TPenMode::Copy };
			const TBrushValue Brush{ TRgbColor{ 60, 70, 80 }, TBrushStyle::Solid };
			A.Canvas.Line({ 0, 0 }, { 10, 10 }, Pen);
			A.Canvas.Rectangle({ 10, 10, 20, 20 }, Pen, Brush);
			A.Canvas.RoundRectangle({ 35, 10, 20, 20 }, { 4, 4 }, Pen, Brush);
			A.Canvas.Ellipse({ 10, 35, 20, 20 }, Pen, Brush);
			A.Canvas.Text({ 35, 35, 40, 25 }, L"paint", TParentFont{}, TParentColor{});
			GRAPHIC_CHECK(Throws<std::invalid_argument>(
				[&]
				{
					A.Canvas.Rectangle({ 0, 0, -1, 2 }, Pen, Brush);
				}));
			GRAPHIC_CHECK(Throws<std::invalid_argument>(
				[&]
				{
					A.Canvas.RoundRectangle({ 0, 0, 2, 2 }, { -1, 2 }, Pen, Brush);
				}));
			auto Bad = Pen;
			Bad.Width = -1;
			GRAPHIC_CHECK(Throws<std::out_of_range>(
				[&]
				{
					A.Canvas.Line({ 0, 0 }, { 1, 1 }, Bad);
				}));
			Paint.Invalidate();
			GRAPHIC_CHECK(A.Canvas.GetBounds().Width > 0);
			F.Print(Dc);
			GRAPHIC_CHECK(Calls == 1);
		});
	F.Realize();
	Dc.Fill(RGB(0, 0, 0));
	F.Print(Dc);
	GRAPHIC_CHECK(Calls == 1);
	F.Clean();
	std::puts(
		"PAINTED_CANVAS operations=line,rectangle,round_rectangle,ellipse,text strict_values=1 pure_invalidate=continues recursive_paint=guarded native_pending_update=deferred_visible");
}

void PaintedInvalidationVisible()
{
	TPaintedFixture F;
	auto& Paint = F.Root.Create<TPaintBox>();
	Paint.Parent = &F.Root;
	Paint.SetGeometry(TChildGeometry{ { 10, 10 }, 80, 70 });
	// Finish the initial show before counting calls during the explicit print.
	ShowHost(F.Root);
	GRAPHIC_CHECK(UpdateWindow(F.Root.GetHandle()));
	GRAPHIC_CHECK(!GetUpdateRect(F.Root.GetHandle(), nullptr, FALSE));
	unsigned Calls = 0;
	TPaintedMemoryDc Dc(400, 300);
	Paint.GetOnPaint().BindRuntime(F.Root,
		[&](TComponent&, TPaintEventArgs& A)
		{
			++Calls;
			const TPenValue Pen{ TRgbColor{ 5, 15, 25 }, 1, TPenStyle::Solid, TPenMode::Copy };
			const TBrushValue Brush{ TRgbColor{ 60, 70, 80 }, TBrushStyle::Solid };
			A.Canvas.Line({ 0, 0 }, { 10, 10 }, Pen);
			A.Canvas.Rectangle({ 10, 10, 20, 20 }, Pen, Brush);
			A.Canvas.RoundRectangle({ 35, 10, 20, 20 }, { 4, 4 }, Pen, Brush);
			A.Canvas.Ellipse({ 10, 35, 20, 20 }, Pen, Brush);
			A.Canvas.Text({ 35, 35, 40, 25 }, L"paint", TParentFont{}, TParentColor{});
			GRAPHIC_CHECK(Throws<std::invalid_argument>(
				[&]
				{
					A.Canvas.Rectangle({ 0, 0, -1, 2 }, Pen, Brush);
				}));
			GRAPHIC_CHECK(Throws<std::invalid_argument>(
				[&]
				{
					A.Canvas.RoundRectangle({ 0, 0, 2, 2 }, { -1, 2 }, Pen, Brush);
				}));
			auto Bad = Pen;
			Bad.Width = -1;
			GRAPHIC_CHECK(Throws<std::out_of_range>(
				[&]
				{
					A.Canvas.Line({ 0, 0 }, { 1, 1 }, Bad);
				}));
			Paint.Invalidate();
			GRAPHIC_CHECK(A.Canvas.GetBounds().Width > 0);
			F.Print(Dc);
			GRAPHIC_CHECK(Calls == 1);
			NativeSendMessage(F.Root.GetHandle(), WM_PAINT, 0, 0);
			GRAPHIC_CHECK(Calls == 1 && A.Canvas.GetBounds().Width > 0);
		});
	Dc.Fill(RGB(0, 0, 0));
	F.Print(Dc);
	GRAPHIC_CHECK(Calls == 1);
	GRAPHIC_CHECK(GetUpdateRect(F.Root.GetHandle(), nullptr, FALSE));
	F.Clean();
	std::puts(
		"PAINTED_INVALIDATION_VISIBLE operations=line,rectangle,round_rectangle,ellipse,text strict_values=1 pure_invalidate=continues recursive_paint=guarded deferred_invalidation=retained");
}

void PaintedInput()
{
	TPaintedFixture F;
	auto& Paint = F.Root.Create<TPaintBox>();
	Paint.Parent = &F.Root;
	Paint.SetGeometry(TChildGeometry{ { 10, 10 }, 70, 60 });
	std::vector<std::string> Trace;
	TPixelPoint Local{};
	Paint.GetOnMouseDown().BindRuntime(F.Root,
		[&](TComponent& S, const TMouseEventArgs& A)
		{
			GRAPHIC_CHECK(&S == &Paint);
			Trace.emplace_back("down");
			Local = A.ClientPosition;
		});
	Paint.GetOnClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			Trace.emplace_back("click");
		});
	Paint.GetOnMouseUp().BindRuntime(F.Root,
		[&](TComponent&, const TMouseEventArgs& A)
		{
			Trace.emplace_back("up");
			Local = A.ClientPosition;
		});
	Paint.GetOnDblClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			Trace.emplace_back("double");
		});
	Paint.GetOnMouseEnter().BindRuntime(F.Root,
		[&](TComponent&)
		{
			Trace.emplace_back("enter");
		});
	Paint.GetOnMouseMove().BindRuntime(F.Root,
		[&](TComponent&, const TMouseMoveArgs& A)
		{
			Trace.emplace_back("move");
			Local = A.ClientPosition;
		});
	Paint.GetOnMouseLeave().BindRuntime(F.Root,
		[&](TComponent&)
		{
			Trace.emplace_back("leave");
		});
	unsigned ParentCalls = 0;
	F.Root.GetOnClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++ParentCalls;
		});
	F.Realize();
	const auto Point = GraphicInside(Paint);
	const auto B = *Paint.GetNativeBounds();
	const auto Focus = GetFocus();
	F.Send(WM_LBUTTONDOWN, MK_LBUTTON, Point);
	GRAPHIC_CHECK(GetCapture() == F.Root.GetHandle());
	F.Send(WM_LBUTTONUP, 0, Point);
	GRAPHIC_CHECK((Trace == std::vector<std::string>{ "down", "click", "up" }) && !GetCapture() && !ParentCalls && GetFocus() == Focus);
	GRAPHIC_CHECK((Local == TPixelPoint{ Point.X - B.Left, Point.Y - B.Top }));
	Trace.clear();
	F.Send(WM_LBUTTONDBLCLK, MK_LBUTTON, Point);
	F.Send(WM_LBUTTONUP, 0, Point);
	GRAPHIC_CHECK((Trace == std::vector<std::string>{ "double", "down", "up" }));
	Trace.clear();
	F.Send(WM_MOUSEMOVE, 0, Point);
	F.Send(WM_MOUSEMOVE, 0, Point);
	F.Send(WM_MOUSELEAVE, 0, {});
	GRAPHIC_CHECK((Trace == std::vector<std::string>{ "enter", "move", "move", "leave" }));
	Trace.clear();
	F.Send(WM_LBUTTONDOWN, MK_LBUTTON, Point);
	F.Send(WM_MOUSEMOVE, MK_LBUTTON, { -7, -9 });
	F.Send(WM_LBUTTONUP, 0, { -7, -9 });
	GRAPHIC_CHECK((Trace == std::vector<std::string>{ "down", "move", "up" }) && !GetCapture());
	GRAPHIC_CHECK((Local == TPixelPoint{ -7 - B.Left, -9 - B.Top }));
	for (const auto Message : { WM_CANCELMODE, WM_CAPTURECHANGED })
	{
		Trace.clear();
		F.Send(WM_LBUTTONDOWN, MK_LBUTTON, Point);
		if (Message == WM_CAPTURECHANGED)
		{
			auto& Other = F.Root.Create<TPanel>();
			Other.Parent = &F.Root;
			Other.SetGeometry(TChildGeometry{ { 110, 10 }, 70, 60 });
			Other.Realize();
			SetCapture(Other.GetHandle());
			GRAPHIC_CHECK(GetCapture() == Other.GetHandle());
		}
		else
			F.Send(Message, 0, {});
		F.Send(WM_LBUTTONUP, 0, Point);
		GRAPHIC_CHECK((Trace == std::vector<std::string>{ "down", "up" }));
		if (GetCapture())
			GRAPHIC_CHECK(ReleaseCapture());
	}
	Trace.clear();
	SetCapture(F.Root.GetHandle());
	GRAPHIC_CHECK(GetCapture() == F.Root.GetHandle());
	F.Send(WM_LBUTTONDOWN, MK_LBUTTON, Point);
	F.Send(WM_LBUTTONUP, 0, Point);
	GRAPHIC_CHECK((Trace == std::vector<std::string>{ "down", "up" }) && GetCapture() == F.Root.GetHandle());
	GRAPHIC_CHECK(ReleaseCapture());
	F.Clean();
	std::puts(
		"PAINTED_INPUT logical_sender=1 local_signed_pixels=1 capture=parent_owned foreign_capture=preserved cancel=retired parent_click=0 focus=unchanged");
}

void PaintedRetirement()
{
	for (unsigned Mutation = 0; Mutation < 6; ++Mutation)
	{
		TPaintedFixture F;
		auto& Paint = F.Root.Create<TPaintBox>();
		Paint.Parent = &F.Root;
		Paint.SetGeometry(TChildGeometry{ { 10, 10 }, 70, 60 });
		auto& Other = F.Root.Create<TPanel>();
		Other.Parent = &F.Root;
		Other.SetGeometry(TChildGeometry{ { 110, 10 }, 70, 60 });
		unsigned Down = 0, Click = 0, Up = 0;
		Paint.GetOnClick().BindRuntime(F.Root,
			[&](TComponent&)
			{
				++Click;
			});
		Paint.GetOnMouseUp().BindRuntime(F.Root,
			[&](TComponent&, const TMouseEventArgs&)
			{
				++Up;
			});
		Paint.GetOnMouseDown().BindRuntime(F.Root,
			[&](TComponent&, const TMouseEventArgs&)
			{
				++Down;
				switch (Mutation)
				{
					case 0:
						F.Root.Erase(Paint);
						break;
					case 1:
						Paint.Parent = &Other;
						break;
					case 2:
						Paint.Enabled = false;
						break;
					case 3:
						Paint.Visible = false;
						break;
					case 4:
						Paint.Parent = nullptr;
						break;
					case 5:
						F.Root.ReleaseHandle();
						break;
				}
			});
		F.Realize();
		const auto Point = GraphicInside(Paint);
		F.Send(WM_LBUTTONDOWN, MK_LBUTTON, Point);
		GRAPHIC_CHECK(Down == 1 && Click == 0 && Up == 0 && !GetCapture());
		if (Mutation != 5)
			F.Send(WM_LBUTTONUP, 0, Point);
		GRAPHIC_CHECK(Click == 0);
		F.Clean();
	}
	{
		TPaintedFixture F;
		auto& Paint = F.Root.Create<TPaintBox>();
		Paint.Parent = &F.Root;
		unsigned Down = 0, Click = 0, Up = 0;
		bool Nested = false;
		F.Realize();
		const auto Point = GraphicInside(Paint);
		Paint.GetOnClick().BindRuntime(F.Root,
			[&](TComponent&)
			{
				++Click;
			});
		Paint.GetOnMouseUp().BindRuntime(F.Root,
			[&](TComponent&, const TMouseEventArgs&)
			{
				++Up;
			});
		Paint.GetOnMouseDown().BindRuntime(F.Root,
			[&](TComponent&, const TMouseEventArgs&)
			{
				++Down;
				if (Nested)
					return;
				Nested = true;
				F.Send(WM_LBUTTONDOWN, MK_LBUTTON, Point);
				F.Send(WM_LBUTTONUP, 0, Point);
			});
		F.Send(WM_LBUTTONDOWN, MK_LBUTTON, Point);
		GRAPHIC_CHECK(Down == 2 && Click == 1 && Up == 1 && !GetCapture());
		F.Clean();
	}
	for (unsigned Mutation = 0; Mutation < 5; ++Mutation)
	{
		TPaintedFixture F;
		auto& Paint = F.Root.Create<TPaintBox>();
		Paint.Parent = &F.Root;
		auto& Other = F.Root.Create<TBevel>();
		Other.Parent = &F.Root;
		Other.SetGeometry(TChildGeometry{ { 180, 120 }, 40, 40 });
		bool Stale = false;
		unsigned Calls = 0;
		Paint.GetOnPaint().BindRuntime(F.Root,
			[&](TComponent&, TPaintEventArgs& A)
			{
				++Calls;
				switch (Mutation)
				{
					case 0:
						F.Root.Erase(Paint);
						break;
					case 1:
						Paint.Visible = false;
						break;
					case 2:
						Paint.SetGeometry(TChildGeometry{ { 20, 20 }, 50, 50 });
						break;
					case 3:
						Paint.Parent = nullptr;
						break;
					case 4:
						F.Root.ReorderControls(std::array{ TComponentRef<TControl>(Other), TComponentRef<TControl>(Paint) });
						break;
				}
				Stale = Throws<std::logic_error>(
					[&]
					{
						(void)A.Canvas.GetBounds();
					});
			});
		F.Realize();
		TPaintedMemoryDc Dc(400, 300);
		Dc.Fill(RGB(0, 0, 0));
		F.Print(Dc);
		GRAPHIC_CHECK(Calls == 1 && Stale);
		F.Clean();
	}
	std::puts("PAINTED_RETIREMENT input_mutations=6 nested_input=1 paint_mutations=5 weak_lifetime=1 stale_canvas=refused capture_leaks=0");
}

void PaintedFailuresAndDesign()
{
	{
		TPaintedFixture F("painted callback failure");
		auto& Paint = F.Root.Create<TPaintBox>();
		Paint.Parent = &F.Root;
		Paint.GetOnPaint().BindRuntime(F.Root,
			[](TComponent&, TPaintEventArgs&)
			{
				throw std::runtime_error("painted callback failure");
			});
		F.Realize();
		TPaintedMemoryDc Dc(400, 300);
		Dc.Fill(RGB(0, 0, 0));
		F.Print(Dc);
		GRAPHIC_CHECK(F.Lease.App().GetLastException() && !GetCapture());
	}
	TPaintedFixture F;
	auto Design = MakeComponent<TForm>(TConstructionContext(F.Lease.Ui(), TConstructionMode::Design()));
	Design->Visible = false;
	auto& Paint = Design->Create<TPaintBox>();
	Paint.Parent = Design.get();
	Paint.Visible = false;
	unsigned Calls = 0;
	Paint.GetOnPaint().BindRuntime(*Design,
		[&](TComponent&, TPaintEventArgs&)
		{
			++Calls;
		});
	Paint.GetOnClick().BindRuntime(*Design,
		[&](TComponent&)
		{
			++Calls;
		});
	RealizeHost(*Design, TDesktopPolicy::Hidden);
	TPaintedMemoryDc Dc(800, 600);
	Dc.Fill(RGB(0, 0, 0));
	NativeSendMessage(Design->GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Dc.Get()), PRF_CLIENT);
	const auto P = GraphicInside(Paint);
	NativeSendMessage(Design->GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(P.X, P.Y));
	NativeSendMessage(Design->GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(P.X, P.Y));
	GRAPHIC_CHECK(!Calls && !GetCapture());
	Design->ReleaseHandle();
	F.Clean();
	std::puts("PAINTED_FAILURE_DESIGN exception=existing_application_boundary design_paint_event=0 design_input=0 hidden_design_graphic=represented");
}

void PaintedDesignAttachment()
{
	TPaintedFixture F;
	auto& Surface = F.Root.Create<TDesignSurface>();
	Surface.Parent = &F.Root;
	Surface.SetGeometry(TChildGeometry{ { 0, 0 }, 220, 160 });
	F.Realize();
	auto Design = MakeComponent<TForm>(TConstructionContext(F.Lease.Ui(), TConstructionMode::Design()));
	Design->SetGeometry(TFormGeometry{ { 0, 0 }, { 200, 140 } });
	auto& Panel = Design->Create<TPanel>();
	Panel.Parent = Design.get();
	Panel.SetGeometry(TChildGeometry{ { 80, 0 }, 100, 120 });
	auto& Button = Design->Create<TButton>();
	Button.Parent = &Panel;
	auto& Paint = Design->Create<TPaintBox>();
	Paint.Parent = Design.get();
	Paint.SetGeometry(TChildGeometry{ { 0, 0 }, 60, 60 });
	auto& Bevel = Design->Create<TBevel>();
	Bevel.Parent = &Panel;
	auto& Orphan = Design->Create<TPaintBox>();
	GRAPHIC_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Surface.Attach(*Design);
		}));
	GRAPHIC_CHECK(!Surface.GetAttachedForm() && !Design->HandleAllocated());
	Orphan.Parent = Design.get();
	auto Outside = MakeComponent<TForm>(TConstructionContext(F.Lease.Ui(), TConstructionMode::Design()));
	auto& Foreign = Outside->Create<TPaintBox>();
	GRAPHIC_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Foreign.Parent = Design.get();
		}));
	GRAPHIC_CHECK(!Foreign.GetParent() && !Surface.GetAttachedForm() && !Design->HandleAllocated());
	unsigned Calls = 0;
	Paint.GetOnPaint().BindRuntime(*Design,
		[&](TComponent&, TPaintEventArgs&)
		{
			++Calls;
		});
	Surface.Attach(*Design);
	Surface.RefreshView();
	const auto First = Surface.GetViewGeneration();
	GRAPHIC_CHECK(Surface.GetAttachedForm().Get() == Design.get() && Surface.IsViewActive());
	GRAPHIC_CHECK(Design->HandleAllocated() && Panel.HandleAllocated() && Button.HandleAllocated());
	GRAPHIC_CHECK(GetWindow(Design->GetHandle(), GW_CHILD) == Panel.GetHandle());
	GRAPHIC_CHECK(!GetWindow(Panel.GetHandle(), GW_HWNDNEXT));
	GRAPHIC_CHECK(GetWindow(Panel.GetHandle(), GW_CHILD) == Button.GetHandle());
	GRAPHIC_CHECK(!GetWindow(Button.GetHandle(), GW_HWNDNEXT));
	GRAPHIC_CHECK(Paint.GetNativeBounds() && Bevel.GetNativeBounds());
	TPaintedMemoryDc Dc(400, 300);
	Dc.Fill(RGB(0, 0, 0));
	NativeSendMessage(Design->GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Dc.Get()), PRF_CLIENT);
	GRAPHIC_CHECK(Calls == 0);
	Surface.SuspendView();
	GRAPHIC_CHECK(!Surface.IsViewActive() && !Design->HandleAllocated());
	GRAPHIC_CHECK(!Panel.HandleAllocated() && !Button.HandleAllocated() && !Paint.GetNativeBounds());
	Surface.RefreshView();
	GRAPHIC_CHECK(Surface.IsViewActive() && Surface.GetViewGeneration() > First);
	GRAPHIC_CHECK(Paint.GetNativeBounds() && Bevel.GetNativeBounds() && Calls == 0);
	Surface.Detach();
	GRAPHIC_CHECK(!Surface.GetAttachedForm() && !Design->HandleAllocated());
	F.Clean();
	std::puts(
		"PAINTED_DESIGN_ATTACH mixed_graph=1 windowless_hwnds=0 orphan_refused=1 outside_child_refused=1 suspend_refresh_detach=1 application_paint=0");
}

void PaintedAccessibility()
{
	using Microsoft::WRL::ComPtr;
	TPaintedFixture F;
	auto& Paint = F.Root.Create<TPaintBox>();
	Paint.Parent = &F.Root;
	Paint.Caption = L"&Canvas";
	Paint.SetGeometry(TChildGeometry{ { 10, 10 }, 70, 60 });
	auto& Bevel = F.Root.Create<TBevel>();
	Bevel.Parent = &F.Root;
	Bevel.SetGeometry(TChildGeometry{ { 90, 10 }, 50, 60 });
	auto& Panel = F.Root.Create<TPanel>();
	Panel.Parent = &F.Root;
	Panel.SetGeometry(TChildGeometry{ { 150, 10 }, 60, 70 });
	F.Realize();
	auto Raw = NativeAccessibleRaw(F.Root);
	ComPtr<IRawElementProviderFragment> Root;
	GRAPHIC_CHECK(Raw.As(&Root) == S_OK && Root);
	ComPtr<IRawElementProviderFragment> First, Same, Second, Third, Back;
	GRAPHIC_CHECK(Root->Navigate(NavigateDirection_FirstChild, &First) == S_OK && First);
	GRAPHIC_CHECK(Root->Navigate(NavigateDirection_FirstChild, &Same) == S_OK && Same.Get() == First.Get());
	GRAPHIC_CHECK(First->Navigate(NavigateDirection_NextSibling, &Second) == S_OK && Second);
	GRAPHIC_CHECK(Second->Navigate(NavigateDirection_NextSibling, &Third) == S_OK && !Third);
	GRAPHIC_CHECK(Root->Navigate(NavigateDirection_LastChild, &Third) == S_OK && Third.Get() == Second.Get());
	GRAPHIC_CHECK(Second->Navigate(NavigateDirection_PreviousSibling, &Back) == S_OK && Back.Get() == First.Get());
	ComPtr<IRawElementProviderSimple> PaintRaw, BevelRaw, Host;
	GRAPHIC_CHECK(First.As(&PaintRaw) == S_OK && Second.As(&BevelRaw) == S_OK);
	ToolbarInteger(*PaintRaw.Get(), UIA_ControlTypePropertyId, UIA_PaneControlTypeId);
	ToolbarInteger(*BevelRaw.Get(), UIA_ControlTypePropertyId, UIA_SeparatorControlTypeId);
	GRAPHIC_CHECK(PaintRaw->get_HostRawElementProvider(&Host) == S_OK && !Host);
	const auto Focus = GetFocus();
	GRAPHIC_CHECK(First->SetFocus() == UIA_E_INVALIDOPERATION && GetFocus() == Focus);
	VARIANT Value{};
	GRAPHIC_CHECK(PaintRaw->GetPropertyValue(UIA_NativeWindowHandlePropertyId, &Value) == S_OK && Value.vt == VT_I4 && Value.lVal == 0);
	VariantClear(&Value);
	GRAPHIC_CHECK(PaintRaw->GetPropertyValue(UIA_IsKeyboardFocusablePropertyId, &Value) == S_OK && Value.vt == VT_BOOL && !Value.boolVal);
	VariantClear(&Value);
	ComPtr<IUnknown> Pattern;
	GRAPHIC_CHECK(PaintRaw->GetPatternProvider(UIA_InvokePatternId, &Pattern) == S_OK && !Pattern);
	const auto* Peer = Detail::TAccessibilityAccess::Peer(Paint);
	GRAPHIC_CHECK(Peer);
	const auto Snapshot = Peer->Read(0);
	const auto Bounds = *Paint.GetNativeBounds();
	POINT Origin{ Bounds.Left, Bounds.Top };
	GRAPHIC_CHECK(ClientToScreen(F.Root.GetHandle(), &Origin));
	GRAPHIC_CHECK(Snapshot.Role == TAccessibleRole::Pane && Snapshot.Name == L"Canvas" && !Snapshot.Focusable && !Snapshot.Focused);
	GRAPHIC_CHECK(Snapshot.Bounds.X == Origin.x && Snapshot.Bounds.Y == Origin.y && Snapshot.Bounds.Width == Bounds.Width &&
		Snapshot.Bounds.Height == Bounds.Height);
	Paint.Enabled = false;
	GRAPHIC_CHECK(!Peer->Read(0).Enabled);
	Paint.Enabled = true;
	Paint.Visible = false;
	GRAPHIC_CHECK(!Peer->Read(0).Visible && Peer->Read(0).Offscreen);
	Paint.Visible = true;
	Paint.Parent = &Panel;
	GRAPHIC_CHECK(First->SetFocus() == UIA_E_ELEMENTNOTAVAILABLE);
	UiaRect Retired{};
	GRAPHIC_CHECK(First->get_BoundingRectangle(&Retired) == UIA_E_ELEMENTNOTAVAILABLE);
	auto PanelRaw = NativeAccessibleRaw(Panel);
	ComPtr<IRawElementProviderFragment> PanelTree, Replacement;
	GRAPHIC_CHECK(PanelRaw.As(&PanelTree) == S_OK && PanelTree->Navigate(NavigateDirection_FirstChild, &Replacement) == S_OK && Replacement);
	GRAPHIC_CHECK(Replacement.Get() != First.Get() && Replacement->SetFocus() == UIA_E_INVALIDOPERATION);
	Paint.Parent = &F.Root;
	GRAPHIC_CHECK(Replacement->SetFocus() == UIA_E_ELEMENTNOTAVAILABLE && First->SetFocus() == UIA_E_ELEMENTNOTAVAILABLE);
	F.Root.Erase(Paint);
	GRAPHIC_CHECK(First->SetFocus() == UIA_E_ELEMENTNOTAVAILABLE);
	F.Root.ReleaseHandle();
	GRAPHIC_CHECK(Second->SetFocus() == UIA_E_ELEMENTNOTAVAILABLE);
	F.Realize();
	auto RecreatedRaw = NativeAccessibleRaw(F.Root);
	ComPtr<IRawElementProviderFragment> RecreatedTree, RecreatedBevel;
	GRAPHIC_CHECK(
		RecreatedRaw.As(&RecreatedTree) == S_OK && RecreatedTree->Navigate(NavigateDirection_FirstChild, &RecreatedBevel) == S_OK && RecreatedBevel);
	GRAPHIC_CHECK(RecreatedBevel.Get() != Second.Get() && Second->SetFocus() == UIA_E_ELEMENTNOTAVAILABLE);
	F.Clean();
	std::puts(
		"PAINTED_UIA roles=pane,separator children=graphic_fragment native_children=system_route native_handle=0 focus=refused bounds=parent_relative reparent_dispose_recreate=retired");
}

void PaintedContainerComposition()
{
	TPaintedFixture F;
	auto& Panel = F.Root.Create<TPanel>();
	Panel.Parent = &F.Root;
	Panel.SetGeometry(TChildGeometry{ { 0, 0 }, 100, 100 });
	auto& Group = F.Root.Create<TGroupBox>();
	Group.Parent = &F.Root;
	Group.SetGeometry(TChildGeometry{ { 110, 0 }, 100, 100 });
	auto& Pages = F.Root.Create<TPageControl>();
	Pages.Parent = &F.Root;
	Pages.SetGeometry(TChildGeometry{ { 0, 110 }, 220, 150 });
	auto& Page = Pages.AddPage(L"Painted page");
	std::array<TWinControl*, 3> Parents{ &Panel, &Group, &Page };
	std::array<unsigned, 3> Calls{};
	for (std::size_t I = 0; I < Parents.size(); ++I)
	{
		auto& Paint = F.Root.Create<TPaintBox>();
		Paint.Parent = Parents[I];
		Paint.SetGeometry(TChildGeometry{ { 10, 25 }, 30, 25 });
		Paint.GetOnPaint().BindRuntime(F.Root,
			[&, I](TComponent&, TPaintEventArgs& A)
			{
				++Calls[I];
				A.Canvas.Rectangle(A.Canvas.GetBounds(), TPenValue{ TRgbColor{ 0, 0, 0 }, 0, TPenStyle::Clear, TPenMode::Copy },
					TBrushValue{ TRgbColor{ 70, 140, 210 }, TBrushStyle::Solid });
			});
	}
	F.Realize();
	TPaintedMemoryDc Dc(800, 600);
	for (std::size_t I = 0; I < Parents.size(); ++I)
	{
		Dc.Fill(RGB(0, 0, 0));
		NativeSendMessage(Parents[I]->GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Dc.Get()), PRF_CLIENT);
		const auto Position = LogicalToPixels(TLogicalPoint{ 20, 35 }, *Parents[I]->GetWindowDpi());
		GRAPHIC_CHECK(Calls[I] == 1 && Dc.Pixel(Position.X, Position.Y) == RGB(70, 140, 210));
	}
	F.Clean();
	std::puts("PAINTED_CONTAINERS parents=panel,groupbox,tabsheet common_subclass_path=1 owned_memory=1 per_parent_callbacks=1");
}

void PaintedPreparedImage()
{
	TPaintedFixture F;
	auto& Images = F.Root.Create<TImageList>();
	GRAPHIC_CHECK(Images.AddPng(std::as_bytes(std::span(PngFixtures::Rgba))) == 0);
	auto& Paint = F.Root.Create<TPaintBox>();
	Paint.Parent = &F.Root;
	F.Realize();
	const auto View = Images.AcquireNativeView(*F.Root.GetWindowDpi());
	const auto Handle = View.GetHandle();
	unsigned Calls = 0;
	Paint.GetOnPaint().BindRuntime(F.Root,
		[&](TComponent&, TPaintEventArgs& A)
		{
			++Calls;
			A.Canvas.Image({ 0, 0, 16, 16 }, View, 0);
			GRAPHIC_CHECK(Throws<std::out_of_range>(
				[&]
				{
					A.Canvas.Image({ 0, 0, 16, 16 }, View, 1);
				}));
		});
	TPaintedMemoryDc Dc(800, 600);
	Dc.Fill(RGB(0, 0, 0));
	F.Print(Dc);
	GRAPHIC_CHECK(Calls == 1 && View.GetHandle() == Handle);
	const auto Before = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
	for (unsigned I = 0; I < 8; ++I)
		F.Print(Dc);
	const auto After = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
	GRAPHIC_CHECK(Calls == 9 && Before && After == Before);
	F.Clean();
	std::puts("PAINTED_IMAGE prepared_view=retained bad_index=refused repeated_paint=8 gdi_objects=balanced");
}

void PaintedControls()
{
	PaintedControlModel();
	PaintedComposition();
	PaintedCanvasOperations();
	PaintedInput();
	PaintedRetirement();
	PaintedFailuresAndDesign();
	PaintedDesignAttachment();
	PaintedAccessibility();
	PaintedContainerComposition();
	PaintedPreparedImage();
}

#undef GRAPHIC_CHECK
