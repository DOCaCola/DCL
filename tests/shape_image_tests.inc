#define PICTURE_CHECK(E)                                                                                                                             \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool Passed = static_cast<bool>(E);                                                                                                    \
		CHECK(Passed);                                                                                                                               \
		if (!Passed)                                                                                                                                 \
		{                                                                                                                                            \
			std::fprintf(stderr, "SHAPE_IMAGE_OPERAND line=%d expression=%s%c", __LINE__, #E, 10);                                                   \
			throw TScenarioFailure{};                                                                                                                \
		}                                                                                                                                            \
	}                                                                                                                                                \
	while (false)

void ShapeImageRuntime()
{
	TPaintedFixture F;
	auto& Shape = F.Root.Create<TShape>();
	Shape.Parent = &F.Root;
	auto& Image = F.Root.Create<TImage>();
	Image.Parent = &F.Root;
	PICTURE_CHECK(Shape.GetShape() == TShapeKind::Rectangle && Shape.GetPen() == TPenValue{} && Shape.GetBrush() == TBrushValue{});
	PICTURE_CHECK(!Image.GetPicture().GetCount() && !Image.GetAutoSize() && !Image.GetTransparent());
	for (const auto* Type : { &TShape::StaticClass(), &TImage::StaticClass() })
	{
		PICTURE_CHECK((Type->FindEvent("OnPaint") != nullptr) == (Type == &TShape::StaticClass()) && !Type->FindEvent("OnKeyDown"));
		PICTURE_CHECK(Type->GetVisualCapabilities().Visual && Type->GetVisualCapabilities().Windowless);
	}
	const auto Pixels = DclShapeImageTests::Pixels();
	const TImageCollection TooMany(std::array{ Pixels.GetAsset(0), Pixels.GetAsset(0) });
	PICTURE_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Image.SetPicture(TooMany);
		}));
	PICTURE_CHECK(!Image.GetPicture().GetCount());
	const auto Before = Shape.GetPen();
	auto Bad = Before;
	Bad.Width = -1;
	PICTURE_CHECK(Throws<std::out_of_range>(
					  [&]
					  {
						  Shape.SetPen(Bad);
					  }) &&
		Shape.GetPen() == Before);
	auto Stale = TShape::StaticClass().PrepareEdit(
		Shape, std::array{ TPropertyAssignment{ "Pen", TPenValue{ TRgbColor{ 10, 20, 30 }, 2, TPenStyle::Solid, TPenMode::Copy } } });
	Shape.SetShape(TShapeKind::Ellipse);
	PICTURE_CHECK(!Stale.IsCurrent());
	Shape.SetGeometry(TChildGeometry{ { 10, 50 }, 80, 60 });
	Shape.SetBrush(TBrushValue{ TRgbColor{ 30, 90, 150 }, TBrushStyle::Solid });
	Image.SetGeometry(TChildGeometry{ { 20, 10 }, 10000, 20 });
	Image.SetStretch(true);
	Image.SetPicture(Pixels);
	PICTURE_CHECK(Image.GetPicture() == Pixels && Image.GetStretch());
	Image.SetGeometry(TChildGeometry{ { 20, 10 }, 40, 20 });
	Image.SetPicture(Pixels);
	F.Realize();
	TPaintedMemoryDc Dc(400, 300);
	Dc.Fill(RGB(0, 0, 0));
	F.Print(Dc);
	const auto IB = *Image.GetNativeBounds(), SB = *Shape.GetNativeBounds();
	PICTURE_CHECK(Dc.Pixel(IB.Left + IB.Width / 8, IB.Top + IB.Height / 2) == RGB(255, 0, 0) &&
		Dc.Pixel(IB.Left + IB.Width * 7 / 8, IB.Top + IB.Height / 2) == RGB(0, 255, 0));
	PICTURE_CHECK(Dc.Pixel(SB.Left + SB.Width / 2, SB.Top + SB.Height / 2) == RGB(30, 90, 150));
	int Clicks = 0, Paints = 0;
	Shape.GetOnShapeClick().BindRuntime(Shape,
		[&](TComponent&)
		{
			++Clicks;
		});
	Shape.GetOnPaint().BindRuntime(Shape,
		[&](TComponent&, TPaintEventArgs&)
		{
			++Paints;
		});
	Shape.SetShape(TShapeKind::Star);
	F.Print(Dc);
	const auto Click = [&](int X, int Y)
	{
		auto Pos = MAKELPARAM(SB.Left + X, SB.Top + Y);
		NativeSendMessage(F.Root.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, Pos);
		NativeSendMessage(F.Root.GetHandle(), WM_LBUTTONUP, 0, Pos);
	};
	PICTURE_CHECK(Paints > 0);
	PICTURE_CHECK(!Shape.PtInShape({ 1, 1 }));
	PICTURE_CHECK(Shape.PtInShape({ SB.Width / 2, SB.Height / 2 }));
	Click(1, 1);
	Click(SB.Width / 2, SB.Height / 2);
	PICTURE_CHECK(Clicks == 1);
	Shape.GetOnPaint().Clear();
	Shape.GetOnShapeClick().Clear();
	for (int Kind = 0; Kind < 6; ++Kind)
	{
		Shape.SetShape(static_cast<TShapeKind>(Kind));
		F.Print(Dc);
		PICTURE_CHECK(Dc.Pixel(SB.Left + SB.Width / 2, SB.Top + SB.Height / 2) == RGB(30, 90, 150));
		const auto Gutter = LogicalToPixels(TLogicalSize{ 4, 0 }, *F.Root.GetWindowDpi()).Width;
		const bool Centered = Kind == 1 || Kind == 3 || Kind == 5;
		PICTURE_CHECK(Dc.Pixel(SB.Left + Gutter, SB.Top + SB.Height / 2) == (Centered ? RGB(17, 31, 47) : RGB(30, 90, 150)));
	}
	PICTURE_CHECK(!GetWindow(F.Root.GetHandle(), GW_CHILD));
	const auto Geometry = Image.GetGeometry();
	Image.SetAutoSize(true);
	const auto Bounds = *Image.GetNativeBounds();
	PICTURE_CHECK(Bounds.Width == LogicalToPixels(TLogicalSize{ 2, 1 }, *F.Root.GetWindowDpi()).Width);
	PICTURE_CHECK(Image.GetGeometry() == Geometry);
	Image.SetAlign(TAlign::Client);
	PICTURE_CHECK(Image.GetNativeBounds()->Width > Bounds.Width && Image.GetGeometry() == Geometry);
	Image.SetAlign(TAlign::None);
	PICTURE_CHECK(Image.GetNativeBounds()->Width == Bounds.Width && Image.GetGeometry() == Geometry);
	Image.SetMinWidth(3);
	Image.SetMinHeight(2);
	const auto Minimum = LogicalToPixels(TLogicalSize{ 3, 2 }, *F.Root.GetWindowDpi());
	PICTURE_CHECK(
		Image.GetNativeBounds()->Width == Minimum.Width && Image.GetNativeBounds()->Height == Minimum.Height && Image.GetGeometry() == Geometry);
	Image.SetMinWidth(0);
	Image.SetMinHeight(0);
	PICTURE_CHECK(Image.GetNativeBounds()->Width == Bounds.Width && Image.GetGeometry() == Geometry);
	Image.SetAutoSize(false);
	PICTURE_CHECK(Image.GetNativeBounds()->Width == IB.Width);
	Image.SetGeometry(TChildGeometry{ { 20, 10 }, 40, 40 });
	Image.SetProportional(true);
	Image.SetCenter(true);
	F.Print(Dc);
	const auto Fit = *Image.GetNativeBounds();
	PICTURE_CHECK(Dc.Pixel(Fit.Left + Fit.Width / 2, Fit.Top + 1) == RGB(17, 31, 47));
	PICTURE_CHECK(Dc.Pixel(Fit.Left + Fit.Width / 8, Fit.Top + Fit.Height / 2) == RGB(255, 0, 0));
	auto Obsolete = TImage::StaticClass().PrepareEdit(Image, std::array{ TPropertyAssignment{ "Center", false } });
	Image.SetTransparent(true);
	PICTURE_CHECK(!Obsolete.IsCurrent());
	auto ParentStale = TImage::StaticClass().PrepareEdit(Image, std::array{ TPropertyAssignment{ "Center", false } });
	Image.Parent = nullptr;
	Image.Parent = &F.Root;
	PICTURE_CHECK(!ParentStale.IsCurrent());
	auto GeometryStale = TImage::StaticClass().PrepareEdit(Image, std::array{ TPropertyAssignment{ "Center", false } });
	const auto SourceGeometry = Image.GetGeometry();
	Image.SetGeometry(TChildGeometry{ { 20, 10 }, 41, 40 });
	Image.SetGeometry(SourceGeometry);
	PICTURE_CHECK(!GeometryStale.IsCurrent());
	auto Replacement = TImage::StaticClass().PrepareEdit(
		Image, std::array{ TPropertyAssignment{ "Picture", TImageCollection{} }, TPropertyAssignment{ "Stretch", false } });
	Replacement.Apply();
	PICTURE_CHECK(!Image.GetPicture().GetCount() && !Image.GetStretch());
	const auto Peer = Detail::TAccessibilityAccess::Create(Image);
	PICTURE_CHECK(Peer);
	const auto ImagePeer = Peer->Read(0);
	PICTURE_CHECK(ImagePeer.Role == TAccessibleRole::Image && !ImagePeer.Focusable && !ImagePeer.Patterns.Contains(TAccessiblePattern::Invoke));
	Image.SetProportional(false);
	Image.SetCenter(false);
	Image.SetStretch(true);
	Image.SetGeometry(TChildGeometry{ { 20, 10 }, 40, 20 });
	const std::array<std::byte, 6> ColorBytes{ std::byte{ 0 }, std::byte{ 0 }, std::byte{ 255 }, std::byte{ 0 }, std::byte{ 255 }, std::byte{ 0 } };
	const std::array<std::byte, 1> Mask{ std::byte{ 0x80 } };
	Image.SetPicture(TImageCollection(
		std::array{ TImageAsset(TImageEntry(TBitmapImageView{ 2, 1, TBitmapAlphaMode::Opaque, ColorBytes, std::span<const std::byte>(Mask) })) }));
	Image.SetTransparent(false);
	F.Print(Dc);
	const auto MaskBounds = *Image.GetNativeBounds();
	PICTURE_CHECK(Dc.Pixel(MaskBounds.Left + MaskBounds.Width / 8, MaskBounds.Top + MaskBounds.Height / 2) == RGB(255, 0, 0));
	Image.SetTransparent(true);
	F.Print(Dc);
	PICTURE_CHECK(Dc.Pixel(MaskBounds.Left + MaskBounds.Width / 8, MaskBounds.Top + MaskBounds.Height / 2) == RGB(17, 31, 47));
	PICTURE_CHECK(Dc.Pixel(MaskBounds.Left + MaskBounds.Width * 7 / 8, MaskBounds.Top + MaskBounds.Height / 2) == RGB(0, 255, 0));
	std::array<std::byte, 24> Blue{};
	for (std::size_t I = 0; I < Blue.size(); I += 3)
		Blue[I] = std::byte{ 255 };
	const TImageAsset Variants(
		std::array{ Pixels.GetAsset(0).GetVariant(0), TImageEntry(TBitmapImageView{ 4, 2, TBitmapAlphaMode::Opaque, Blue, {} }) });
	Image.SetPicture(TImageCollection(std::array{ Variants }));
	F.Print(Dc);
	PICTURE_CHECK(Dc.Pixel(MaskBounds.Left + MaskBounds.Width / 2, MaskBounds.Top + MaskBounds.Height / 2) == RGB(0, 0, 255));
	Image.SetAutoSize(true);
	PICTURE_CHECK(Image.GetNativeBounds()->Width == LogicalToPixels(TLogicalSize{ 2, 1 }, *F.Root.GetWindowDpi()).Width);
	Image.SetAutoSize(false);
	TPaintedMemoryDc AlphaBefore(400, 300), AlphaAfter(400, 300);
	for (const auto& Asset : std::array{ ImageFixture::NativeCollection().GetAsset(0), ImageFixture::NativeCollection().GetAsset(1) })
	{
		Image.SetPicture(TImageCollection(std::array{ Asset }));
		Image.SetTransparent(false);
		AlphaBefore.Fill(RGB(7, 8, 9));
		F.Print(AlphaBefore);
		Image.SetTransparent(true);
		AlphaAfter.Fill(RGB(7, 8, 9));
		F.Print(AlphaAfter);
		PICTURE_CHECK(AlphaBefore.Equals(AlphaAfter));
	}
	Image.SetPicture(Pixels);
	F.Print(Dc);
	const auto Resources = Detail::TImageTestAccess::Counts();
	const auto BeforeHandles = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
	for (int I = 0; I < 8; ++I)
		F.Print(Dc);
	PICTURE_CHECK(GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS) == BeforeHandles);
	const auto AfterResources = Detail::TImageTestAccess::Counts();
	for (std::size_t I = 0; I < Resources.Resources.size(); ++I)
		PICTURE_CHECK(Resources.Resources[I].Created == AfterResources.Resources[I].Created &&
			Resources.Resources[I].Released == AfterResources.Resources[I].Released);
	Image.SetGeometry(TChildGeometry{ { 20, 10 }, 2, 1 });
	F.Print(Dc);
	const auto Small = *Image.GetNativeBounds();
	PICTURE_CHECK(Dc.Pixel(Small.Left, Small.Top) == RGB(255, 0, 0) && Dc.Pixel(Small.Left + Small.Width - 1, Small.Top) == RGB(0, 255, 0));
	Image.SetVisible(false);
	const auto Counts = []
	{
		return Detail::TImageTestAccess::Counts().Resources;
	};
	const auto Start = Counts();
	const auto Png = [](const auto& Bytes)
	{
		return TImageCollection(std::array{ TImageAsset(TImageEntry(TPngImageView{ 16, 16, std::as_bytes(std::span(Bytes)) })) });
	};
	const auto Good = Png(PngFixtures::Rgba);
	Image.SetPicture(Good);
	PICTURE_CHECK(Throws<TImageError>(
		[&]
		{
			Image.SetPicture(Png(PngFixtures::BadStream));
		}));
	PICTURE_CHECK(Image.GetPicture() == Good);
	Image.SetGeometry(TChildGeometry{ { 20, 10 }, 10000, 20 });
	F.Print(Dc);
	PICTURE_CHECK(Counts()[3].Created == Start[3].Created && Counts()[5].Created == Start[5].Created);
	Image.SetVisible(true);
	Image.SetGeometry(TChildGeometry{ { 20, 10 }, 16, 16 });
	F.Print(Dc);
	const auto First = Counts();
	PICTURE_CHECK(First[3].Created == Start[3].Created + 1 && First[5].Created == Start[5].Created + 1);
	for (int Step = 1; Step <= 3; ++Step)
	{
		for (int Skip = 1; Skip <= 4; ++Skip)
			Image.SetGeometry(TChildGeometry{ { 20, 10 }, 40 + Step * 10 + Skip, 40 });
		F.Print(Dc);
		Image.SetGeometry(TChildGeometry{ { 20 + Step, 10 }, 44 + Step * 10, 40 });
		F.Root.SetGeometry(TFormGeometry{ { 100, 100 }, { 240 + Step, 180 } });
		F.Print(Dc);
		const auto Now = Counts();
		const bool Native = *F.Root.GetWindowDpi() == TDpi(96);
		PICTURE_CHECK(Now[3].Created == First[3].Created + !Native);
		PICTURE_CHECK(Now[5].Created == First[5].Created + Step + !Native);
	}
	AlphaBefore.Fill(RGB(7, 8, 9));
	F.Print(AlphaBefore);
	Image.SetPicture(Png(PngFixtures::ManyChunks()));
	AlphaAfter.Fill(RGB(7, 8, 9));
	F.Print(AlphaAfter);
	PICTURE_CHECK(AlphaBefore.Equals(AlphaAfter));
	F.Clean();
	std::puts(
		"SHAPE_IMAGE_RUNTIME classes=2 properties=16,19 picture_limit=1 prepared_values=atomic stretch=actual autosize=layout_projection image_role=nonfocusable native_children=0");
}

#undef PICTURE_CHECK
