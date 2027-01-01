#include "picture_bitmap.inc"

namespace Detail
{
	namespace
	{
		constexpr std::array<std::string_view, 3> ShapeMembers{ "Shape", "Pen", "Brush" };
		constexpr std::array<std::string_view, 6> PictureMembers{ "Picture", "Stretch", "Center", "Proportional", "Transparent", "AutoSize" };

		void ValidateShapeValues(std::span<const TPropertyValue> V)
		{
			const auto Kind = std::get<std::int64_t>(V[0]);
			if (Kind < 0 || Kind > static_cast<int>(TShapeKind::Polygon))
				throw std::invalid_argument("Unknown shape geometry.");
			ValidatePenValue(std::get<TPenValue>(V[1]));
			ValidateBrushValue(std::get<TBrushValue>(V[2]));
		}

		void ValidatePictureValues(std::span<const TPropertyValue> V)
		{
			const auto& Picture = std::get<TImageCollection>(V[0]);
			if (Picture.GetCount() > 1)
				throw std::invalid_argument("Picture permits zero or one image asset.");
			for (std::size_t I = 1; I < V.size(); ++I)
				(void)std::get<bool>(V[I]);
			if (Picture.GetCount())
				for (std::size_t I = 0; I < Picture.GetAsset(0).GetVariantCount(); ++I)
					if (const auto& Entry = Picture.GetAsset(0).GetVariant(I); Entry.GetKind() == TImageKind::Png)
						TImageAccess::VerifiedPng(Entry);
		}

		std::array<TPropertyValue, 3> ShapeValues(const TShape& C)
		{
			return { std::int64_t{ static_cast<int>(C.GetShape()) }, C.GetPen(), C.GetBrush() };
		}

		std::array<TPropertyValue, 6> PictureValues(const TImage& C)
		{
			return { C.GetPicture(), C.GetStretch(), C.GetCenter(), C.GetProportional(), C.GetTransparent(), C.GetAutoSize() };
		}

		void ApplyGraphicWrite(std::unique_ptr<TPreparedPropertyWrite> Write)
		{
			if (!Write->IsCurrent())
				throw std::logic_error("Graphic property candidate was superseded.");
			Write->Publish();
			Write->Complete();
		}
	}

	struct TGraphicAccess::TShapeWrite final : TPreparedPropertyWrite
	{
		TPropertyReceiver<TShape> Target;
		std::uint64_t Revision;
		TShapeKind Shape;
		TPenValue Pen;
		TBrushValue Brush;

		TShapeWrite(TShape& C, std::span<const TPropertyValue> V)
			: Target(C)
			, Revision(C.StyleRevision_)
			, Shape(static_cast<TShapeKind>(std::get<std::int64_t>(V[0])))
			, Pen(std::get<TPenValue>(V[1]))
			, Brush(std::get<TBrushValue>(V[2]))
		{
			C.CheckMutable();
			ValidateShapeValues(V);
			if (Revision == UINT64_MAX)
				throw std::overflow_error("Shape revision exhausted.");
		}

		bool IsCurrent() const override
		{
			return Target.Model() && Target.Model()->StyleRevision_ == Revision;
		}

		void Publish() noexcept override
		{
			auto& C = *Target.Model();
			C.Shape_ = Shape;
			C.Pen_ = Pen;
			C.Brush_ = Brush;
			++C.StyleRevision_;
		}

		void Complete() override
		{
			if (auto* C = Target.Get())
				TGraphicAccess::Changed(*C);
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TGraphicAccess::PrepareShapeValues(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TShapeWrite>(DescriptorReceiver<TShape>(C), V);
	}

	void TGraphicAccess::ApplyShapeValues(TShape& C, std::span<const TPropertyValue> V)
	{
		TDispatchScope Scope(C.GetContext());
		C.CheckMutable();
		ValidateShapeValues(V);
		const auto Before = ShapeValues(C);
		if (std::get<std::int64_t>(Before[0]) == std::get<std::int64_t>(V[0]) && std::get<TPenValue>(Before[1]) == std::get<TPenValue>(V[1]) &&
			std::get<TBrushValue>(Before[2]) == std::get<TBrushValue>(V[2]))
			return;
		ApplyGraphicWrite(PrepareShapeValues(C, Before, V));
	}
}

TShape::TShape(TConstructionKey Key)
	: TGraphicControl(Key, TAccessibleRole::Pane)
	, PaintEvent_(*this)
	, Points_(*this)
	, ShapeClick_(*this)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 65, 65 });
}

TShape::~TShape() noexcept = default;

TShapeKind TShape::GetShape() const
{
	GetContext().CheckThread();
	return Shape_;
}

TPenValue TShape::GetPen() const
{
	GetContext().CheckThread();
	return Pen_;
}

TBrushValue TShape::GetBrush() const
{
	GetContext().CheckThread();
	return Brush_;
}

void TShape::SetShape(TShapeKind V)
{
	auto Values = Detail::ShapeValues(*this);
	Values[0] = std::int64_t{ static_cast<int>(V) };
	Detail::TGraphicAccess::ApplyShapeValues(*this, Values);
}

void TShape::SetPen(const TPenValue& V)
{
	auto Values = Detail::ShapeValues(*this);
	Values[1] = V;
	Detail::TGraphicAccess::ApplyShapeValues(*this, Values);
}

void TShape::SetBrush(const TBrushValue& V)
{
	auto Values = Detail::ShapeValues(*this);
	Values[2] = V;
	Detail::TGraphicAccess::ApplyShapeValues(*this, Values);
}

namespace Detail
{
	namespace
	{
		struct TShapeOutline
		{
			TShapeKind Kind;
			TPixelBounds Box;
			int Radius;
			std::vector<POINT> Vertices;
			bool Winding = false;

			BOOL Draw(HDC Dc) const
			{
				const int X = Box.Left, Y = Box.Top, Right = X + Box.Width, Bottom = Y + Box.Height;
				switch (Kind)
				{
					case TShapeKind::Square:
					case TShapeKind::Rectangle:
						return ::Rectangle(Dc, X, Y, Right, Bottom);
					case TShapeKind::Circle:
					case TShapeKind::Ellipse:
						return ::Ellipse(Dc, X, Y, Right, Bottom);
					case TShapeKind::RoundSquare:
					case TShapeKind::RoundRect:
						return ::RoundRect(Dc, X, Y, Right, Bottom, Radius, Radius);
					default:
						if (Vertices.size() < 3)
							return TRUE;
						if (!SetPolyFillMode(Dc, Winding ? WINDING : ALTERNATE))
							NativeError("Set polygon fill mode");
						return ::Polygon(Dc, Vertices.data(), static_cast<int>(Vertices.size()));
				}
			}
		};

		TShapeOutline ShapeOutline(TShape& Shape, TLogicalBounds B, TDpi Dpi)
		{
			const auto Kind = Shape.GetShape();
			const int Pen = Shape.GetPen().Width;
			B.Left = B.Top = Pen / 2;
			B.Width = std::max(0, B.Width - std::max(0, Pen - 1));
			B.Height = std::max(0, B.Height - std::max(0, Pen - 1));
			const int Side = std::min(B.Width, B.Height);
			if (Kind == TShapeKind::Square || Kind == TShapeKind::RoundSquare || Kind == TShapeKind::Circle || Kind == TShapeKind::SquaredDiamond)
			{
				B.Left += (B.Width - Side) / 2;
				B.Top += (B.Height - Side) / 2;
				B.Width = B.Height = Side;
			}
			const auto Box = LogicalToPixels(B, Dpi);
			TShapeOutline O{ Kind, Box, LogicalToPixels(TLogicalSize{ Side / 4, Side / 4 }, Dpi).Width };
			if (Kind <= TShapeKind::Circle || !Box.Width || !Box.Height)
				return O;
			const LONG L = Box.Left, T = Box.Top, R = L + Box.Width - 1, D = T + Box.Height - 1;
			const LONG X = L + Box.Width / 2, Y = T + Box.Height / 2;
			switch (Kind)
			{
				case TShapeKind::Diamond:
				case TShapeKind::SquaredDiamond:
					O.Vertices = { { X, T }, { R, Y }, { X, D }, { L, Y } };
					break;
				case TShapeKind::Triangle:
					O.Vertices = { { X, T }, { R, D }, { L, D } };
					break;
				case TShapeKind::TriangleDown:
					O.Vertices = { { X, D }, { R, T }, { L, T } };
					break;
				case TShapeKind::TriangleLeft:
					O.Vertices = { { L, Y }, { R, T }, { R, D } };
					break;
				case TShapeKind::TriangleRight:
					O.Vertices = { { R, Y }, { L, T }, { L, D } };
					break;
				case TShapeKind::Star:
				case TShapeKind::StarDown:
				{
					const double Step = std::numbers::pi / 5;
					const double Outer = std::min((R - L) / (2 * std::sin(2 * Step)), (D - T) / (1 + std::cos(Step)));
					const double Inner = Outer * std::cos(2 * Step) / std::cos(Step);
					const double Sign = Kind == TShapeKind::Star ? -1.0 : 1.0;
					const double CenterY = (T + 0.5 * (D - T)) - Sign * Outer * (1 - std::cos(Step)) / 2;
					for (int I = 0; I < 10; ++I)
					{
						const double Radius = I % 2 ? Inner : Outer;
						O.Vertices.push_back({ std::lround(L + 0.5 * (R - L) + Radius * std::sin(I * Step)),
							std::lround(CenterY + Sign * Radius * std::cos(I * Step)) });
					}
					break;
				}
				case TShapeKind::Polygon:
				{
					if (Shape.GetMode() == TCreationMode::Design)
					{
						O.Vertices = { { L, T }, { R, T }, { R, D }, { L, D } };
					}
					else if (Shape.IsApplicationReady())
					{
						TShapePoints Args{ B };
						ApplicationCallback(
							[&]
							{
								Shape.GetOnShapePoints().Invoke(Args);
							});
						if (Args.Points.size() > INT_MAX)
							throw std::length_error("Too many polygon vertices.");
						for (const auto P : Args.Points)
						{
							const auto Pixel = LogicalToPixels(P, Dpi);
							O.Vertices.push_back({ Pixel.X, Pixel.Y });
						}
						O.Winding = Args.Winding;
					}
					break;
				}
			}
			return O;
		}
	}
}

void TShape::Paint(TPaintCanvas& Canvas)
{
	const auto B = Canvas.GetBounds();
	const TComponentRef<TShape> Self(*this);
	const auto Outline = Detail::ShapeOutline(*this, B, Canvas.GetDpi());
	if (!Self)
		return;
	Detail::CanvasShape(*Canvas.State_, B, Pen_, Brush_,
		[&](TPixelBounds)
		{
			return Outline.Draw(Canvas.State_->Dc);
		});
	if (GetMode() == TCreationMode::Runtime && IsApplicationReady())
	{
		TPaintEventArgs Args{ Canvas, Canvas.GetUpdateBounds() };
		PaintEvent_.Invoke(Args);
	}
}

bool TShape::PtInShape(TPixelPoint Point)
{
	const auto B = GetNativeBounds();
	if (!B || Point.X < 0 || Point.Y < 0 || Point.X >= B->Width || Point.Y >= B->Height)
		return false;
	const auto Dpi = *GetParent()->GetWindowDpi();
	const auto Width = LogicalToPixels(TLogicalSize{ Pen_.Width, 0 }, Dpi).Width;
	const auto Outline = Detail::ShapeOutline(*this, Detail::LogicalPaintBounds({ 0, 0, B->Width, B->Height }, Dpi), Dpi);

	struct TMask
	{
		HDC Dc = CreateCompatibleDC(nullptr);

		~TMask()
		{
			if (Dc)
				DeleteDC(Dc);
		}
	} Mask;

	if (!Mask.Dc)
		NativeError("Create shape hit-test DC");
	Detail::TCanvasObject Stroke(CreatePen(PS_SOLID, Width, RGB(0, 0, 0)));
	Detail::TCanvasObject Pixel(CreateBitmap(1, 1, 1, 1, nullptr));
	Detail::TCanvasDcScope Saved(Mask.Dc);
	Detail::CanvasSelect(Mask.Dc, Pixel.Get());
	Detail::CanvasSelect(Mask.Dc, Stroke.Get());
	Detail::CanvasSelect(Mask.Dc, GetStockObject(BLACK_BRUSH));
	if (!PatBlt(Mask.Dc, 0, 0, 1, 1, WHITENESS) || !SetViewportOrgEx(Mask.Dc, -Point.X, -Point.Y, nullptr) || !Outline.Draw(Mask.Dc))
		NativeError("Draw shape hit-test mask");
	return GetPixel(Mask.Dc, Point.X, Point.Y) == RGB(0, 0, 0);
}

const TClassIdentity& TShape::StaticIdentity()
{
	static const TClassIdentity Identity("TShape", &TGraphicControl::StaticIdentity(),
		[]
		{
			auto Traits = TGraphicControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 65, 65 };
			Traits.InputEvents |= Dcl::Detail::InputClick | Dcl::Detail::InputDoubleClick | Dcl::Detail::InputMouseDown | Dcl::Detail::InputMouseUp |
				Dcl::Detail::InputMouseMove | Dcl::Detail::InputMouseEnter | Dcl::Detail::InputMouseLeave;
			return Traits;
		}());
	return Identity;
}

const TClassDescriptor& TShape::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		const auto Receiver = [](TComponent& C)
		{
			(void)Detail::DescriptorReceiver<TShape>(C);
		};
		const TPropertyChoice Choices[]{ { std::int64_t{ 0 }, L"Rectangle" }, { std::int64_t{ 1 }, L"Square" },
			{ std::int64_t{ 2 }, L"RoundRectangle", L"Round rectangle" }, { std::int64_t{ 3 }, L"RoundSquare", L"Round square" },
			{ std::int64_t{ 4 }, L"Ellipse" }, { std::int64_t{ 5 }, L"Circle" }, { std::int64_t{ 6 }, L"SquaredDiamond", L"Squared diamond" },
			{ std::int64_t{ 7 }, L"Diamond" }, { std::int64_t{ 8 }, L"Triangle" }, { std::int64_t{ 9 }, L"TriangleLeft", L"Triangle left" },
			{ std::int64_t{ 10 }, L"TriangleRight", L"Triangle right" }, { std::int64_t{ 11 }, L"TriangleDown", L"Triangle down" },
			{ std::int64_t{ 12 }, L"Star" }, { std::int64_t{ 13 }, L"StarDown", L"Star down" }, { std::int64_t{ 14 }, L"Polygon" } };
		const std::array Properties{ TPropertyDescriptor(
										 "Shape", TValueKind::Integer,
										 [](const TComponent& C) -> TPropertyValue
										 {
											 return std::int64_t{ static_cast<int>(Detail::DescriptorReceiver<TShape>(C).GetShape()) };
										 },
										 [](TComponent& C, const TPropertyValue& V)
										 {
											 Detail::DescriptorReceiver<TShape>(C).SetShape(static_cast<TShapeKind>(std::get<std::int64_t>(V)));
										 },
										 nullptr, TPropertyRole::PersistentValue,
										 [](const TPropertyValue& V)
										 {
											 const auto N = std::get<std::int64_t>(V);
											 if (N < 0 || N > static_cast<int>(TShapeKind::Polygon))
												 throw std::invalid_argument("Unknown shape geometry.");
										 },
										 nullptr, Receiver, L"Rectangle, centered square, rounded geometry or ellipse.", Choices)
										 .WithCategory(TPropertyCategory::Appearance),
			MakeProperty<TShape, TPenValue, &TShape::GetPen, &TShape::SetPen>(
				"Pen", nullptr, TPropertyRole::PersistentValue, nullptr, L"Stroke color, logical width, pattern and raster operation.")
				.WithCategory(TPropertyCategory::Appearance)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Pen)),
			MakeProperty<TShape, TBrushValue, &TShape::GetBrush, &TShape::SetBrush>(
				"Brush", nullptr, TPropertyRole::PersistentValue, nullptr, L"Fill color and hatch pattern.")
				.WithCategory(TPropertyCategory::Appearance)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Brush)) };
		const std::array<TPropertyAssignment, 4> Defaults{ { { "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 65, 65 } } },
			{ "Shape", std::int64_t{ 0 } }, { "Pen", TPenValue{} }, { "Brush", TBrushValue{} } } };
		const std::array Groups{ TPropertyGroupDescriptor(
			"ShapeStyle", Detail::ShapeMembers, Detail::ValidateShapeValues,
			[](TComponent& C, std::span<const TPropertyValue> V)
			{
				Detail::TGraphicAccess::ApplyShapeValues(Detail::DescriptorReceiver<TShape>(C), V);
			},
			Receiver, nullptr, TPropertyGroupLoadPhase::Ordinary, Detail::TGraphicAccess::PrepareShapeValues) };
		return TClassDescriptor(StaticIdentity(), &TGraphicControl::StaticClass(), std::vector(Properties.begin(), Properties.end()),
			Detail::ControlInputEvents<TShape,
				Detail::InputClick | Detail::InputDoubleClick | Detail::InputMouseDown | Detail::InputMouseUp | Detail::InputMouseMove |
					Detail::InputMouseEnter | Detail::InputMouseLeave>(
				std::array{ MakeEvent<TShape, &TShape::GetOnPaint>("OnPaint", L"Paint over the shape.").WithCategory(TPropertyCategory::Appearance),
					MakeEvent<TShape, &TShape::GetOnShapePoints>("OnShapePoints", L"Supply polygon vertices in logical units and its fill rule.")
						.WithCategory(TPropertyCategory::Behavior),
					MakeEvent<TShape, &TShape::GetOnShapeClick>("OnShapeClick", L"Click within the drawn outline.")
						.WithCategory(TPropertyCategory::Action) }),
			TClassConstruction::Concrete, std::vector(Defaults.begin(), Defaults.end()), std::vector(Groups.begin(), Groups.end()));
	}();
	return Type;
}

const TClassIdentity& TShape::GetClassIdentity() const
{
	return StaticIdentity();
}

namespace Detail
{
	void ValidateSingleIcon(const TImageCollection& V)
	{
		if (V.GetCount() > 1)
			throw std::invalid_argument("Icon permits zero or one image asset.");
	}

	HICON CreateAssetIcon(const TImageAsset& Asset, TDpi Dpi, TPixelSize Size)
	{
		auto View = TImageAccess::PictureView(Asset, Dpi, Size, true, std::make_shared<TImageProjectionBudget>());
		auto Icon = ImageList_GetIcon(View.GetHandle(), 0, ILD_TRANSPARENT);
		if (!Icon)
			NativeError("Create image asset icon");
		return Icon;
	}

	TNativeImageView TImageAccess::PictureView(
		const TImageAsset& Asset, TDpi Dpi, TPixelSize Pixels, bool Transparent, const std::shared_ptr<TImageProjectionBudget>& Budget)
	{
		CheckProjectionSize(Pixels);
		const auto& Entry = SelectImageVariant(Asset, Pixels);
		TImageProjectionReservation Decode(Budget, SourceRasterBytes(Entry));
		TImageRaster Raster;
		{
			TImageProjectionReservation Work(Budget, Entry.GetKind() == TImageKind::Png ? 2ull * Entry.GetHeight() + 7 : 0);
			Raster = SourceRaster(Entry);
		}
		Decode.SetMeasuredBytes(RasterBytes(Raster));
		if (!Transparent && Entry.GetKind() == TImageKind::Bitmap)
		{
			const auto Count = static_cast<std::size_t>(Raster.Data.Size.Width) * Raster.Data.Size.Height;
			const auto Channels = Raster.Data.Depth / 8;
			for (std::size_t I = 0; I < Count; ++I)
			{
				if (Raster.Alpha == TBitmapAlphaMode::Premultiplied)
					for (unsigned C = 0; C < 3; ++C)
						Raster.Data.Pixels[I * Channels + C] = static_cast<std::byte>(
							ImageStraight(PngByte(Raster.Data.Pixels[I * Channels + C]), PngByte(Raster.Data.Pixels[I * Channels + 3])));
				if (Channels == 4)
					Raster.Data.Pixels[I * Channels + 3] = std::byte{ 255 };
			}
			Raster.Alpha = TBitmapAlphaMode::Opaque;
			std::fill(Raster.Mask.begin(), Raster.Mask.end(), std::byte{ 0 });
		}
		auto Frame = std::make_shared<TProjectedImageRaster>(Budget, ImagePixelBytes(Pixels, 32, 1),
			TImageProjectionInfo{ { Entry.GetWidth(), Entry.GetHeight() }, Pixels, Entry.GetKind(), Entry.GetDestinationDependentPixelCount() });
		TImageProjectionReservation Scale(Budget, ScalingWorkBytes(Raster.Data.Size, Pixels));
		Frame->Raster = ConsumerRaster(std::move(Raster), TImageColorDepth::Color32, Pixels);
		Frame->Storage.SetMeasuredBytes(RasterBytes(Frame->Raster));
		auto Projection = Create(TImageProjectionReservation(Budget, ImagePixelBytes(Pixels, 32, 1)), Pixels, TImageColorDepth::Color32, 1);
		TImageProjectionReservation NativeWork(Budget, NativeBitmapWorkBytes(Pixels, Frame->Raster.Data.Depth));
		auto Bitmap = ImageBitmaps(Frame->Raster);
		ImageResult(ImageList_Add(Projection->Handle, Bitmap.Bitmap, Bitmap.Mask) == 0, "Prepare Picture native image");
		MeasureProjection(*Projection, ImagePixelBytes(Pixels, 32, 1));
		Projection->Rasters.push_back(std::move(Frame));
		ValidateProjection(*Projection);
		return TNativeImageView(std::move(Projection), Dpi);
	}

	struct TPictureState
	{
		std::optional<TImageEntry> Entry;
		std::shared_ptr<const TPictureBitmap> View, Decoded;
		TLogicalBounds Destination{};
		TDpi Dpi{ 96 };
		TPixelBounds Bounds{};
	};

	namespace
	{
		TLogicalSize CanonicalPictureSize(const TImageCollection& Picture)
		{
			const auto& Entry = Picture.GetAsset(0).GetVariant(0);
			return { Entry.GetWidth(), Entry.GetHeight() };
		}

		std::optional<TLogicalSize> AutomaticPictureSize(const TImageCollection& Picture, bool AutoSize, TAlign Align, int MinWidth, int MinHeight)
		{
			if (!AutoSize || Align != TAlign::None || !Picture.GetCount())
				return {};
			auto Size = CanonicalPictureSize(Picture);
			Size.Width = std::max(Size.Width, MinWidth);
			Size.Height = std::max(Size.Height, MinHeight);
			return Size;
		}

		TLogicalBounds PictureDestination(TLogicalSize Image, TLogicalSize Client, bool Stretch, bool Proportional, bool Center)
		{
			auto W = Image.Width, H = Image.Height;
			if (Stretch || (Proportional && (W > Client.Width || H > Client.Height)))
			{
				if (Proportional && W > 0 && H > 0)
				{
					if (W > H)
					{
						W = Client.Width;
						H = static_cast<int>(static_cast<std::int64_t>(W) * Image.Height / Image.Width);
					}
					else
					{
						H = Client.Height;
						W = static_cast<int>(static_cast<std::int64_t>(H) * Image.Width / Image.Height);
					}
					if (H > Client.Height)
					{
						H = Client.Height;
						W = static_cast<int>(static_cast<std::int64_t>(H) * Image.Width / Image.Height);
					}
					if (W > Client.Width)
					{
						W = Client.Width;
						H = static_cast<int>(static_cast<std::int64_t>(W) * Image.Height / Image.Width);
					}
				}
				else
				{
					W = Client.Width;
					H = Client.Height;
				}
			}
			return { Center ? (Client.Width - W) / 2 : 0, Center ? (Client.Height - H) / 2 : 0, W, H };
		}

		std::shared_ptr<TPictureState> PreparePictureState(const TImageCollection& Picture, bool Stretch, bool Proportional, bool Center,
			TPixelBounds Bounds, TDpi Dpi, const TPictureState* Previous)
		{
			auto State = Previous ? std::make_shared<TPictureState>(*Previous) : std::make_shared<TPictureState>();
			State->Dpi = Dpi;
			State->Bounds = Bounds;
			if (!Picture.GetCount())
				return State;
			State->Destination = PictureDestination(
				CanonicalPictureSize(Picture), PixelsToLogical(TPixelSize{ Bounds.Width, Bounds.Height }, Dpi), Stretch, Proportional, Center);
			return State;
		}

		void PaintPicture(TPictureState& State, const TImageAsset& Asset, bool Transparent, HDC Dc)
		{
			const auto Bounds = LogicalToPixels(State.Destination, State.Dpi);
			const TPixelSize Pixels{ Bounds.Width, Bounds.Height };
			if (!Pixels.Width || !Pixels.Height)
				return;
			if (!State.View || State.View->Size != Pixels)
			{
				const auto& Entry = SelectImageVariant(Asset, Pixels);
				const TPixelSize Size{ Entry.GetWidth(), Entry.GetHeight() };
				// A fixed preview needs only the target. On a second painted size retain
				// the decoded variant so live resizing no longer decodes its PNG.
				const bool Reuse = State.Entry == Entry;
				auto Decoded = Reuse ? State.Decoded : nullptr;
				if (!Decoded && (Reuse || Size == Pixels))
					Decoded = PictureBitmap(Entry, Transparent, Size);
				std::shared_ptr<const TPictureBitmap> View;
				if (!Decoded)
					View = PictureBitmap(Entry, Transparent, Pixels);
				else if (Size == Pixels)
					View = Decoded;
				else
				{
					auto Target = std::make_shared<TPictureBitmap>(Pixels);
					const auto Stride = static_cast<std::size_t>(Size.Width) * 4;
					ImageScaling::ScaleRows(Size, Pixels, Target->Pixels,
						[&](int Y)
						{
							return Decoded->Pixels.subspan(Stride * Y, Stride);
						});
					View = std::move(Target);
				}
				State.Entry = Entry;
				State.Decoded = std::move(Decoded);
				State.View = std::move(View);
			}
			State.View->Draw(Dc, Bounds);
		}
	}
}

namespace Detail
{
	struct TGraphicAccess::TPictureWrite final : TPreparedPropertyWrite
	{
		TPropertyReceiver<TImage> Target;
		const TLayoutAccess::TWriteGuard LayoutGuard;
		const std::uint64_t Revision;
		const TControlGeometry Geometry;
		const int MinWidth, MinHeight;
		const TAlign Align;
		const TComponentRef<TWinControl> Parent;
		const std::optional<TPixelBounds> NativeBounds;
		const std::optional<TDpi> ParentDpi;
		TImageCollection Picture;
		bool Stretch, Center, Proportional, Transparent, AutoSize;
		std::shared_ptr<TPictureState> Prepared;

		TPictureWrite(TImage& C, std::span<const TPropertyValue> V)
			: Target(C)
			, LayoutGuard(C)
			, Revision(C.PictureRevision_)
			, Geometry(C.GetGeometry())
			, MinWidth(C.GetMinWidth())
			, MinHeight(C.GetMinHeight())
			, Align(C.GetAlign())
			, Parent(C.GetParent() ? TComponentRef<TWinControl>(*C.GetParent()) : TComponentRef<TWinControl>{})
			, NativeBounds(C.GetNativeBounds())
			, ParentDpi(C.GetParent() ? C.GetParent()->GetWindowDpi() : std::optional<TDpi>{})
			, Picture(std::get<TImageCollection>(V[0]))
			, Stretch(std::get<bool>(V[1]))
			, Center(std::get<bool>(V[2]))
			, Proportional(std::get<bool>(V[3]))
			, Transparent(std::get<bool>(V[4]))
			, AutoSize(std::get<bool>(V[5]))
		{
			C.CheckMutable();
			ValidatePictureValues(V);
			if (Revision == UINT64_MAX)
				throw std::overflow_error("Picture revision exhausted.");
			const auto Dpi = ParentDpi.value_or(TDpi{ 96 });
			const auto& Child = std::get<TChildGeometry>(Geometry);
			const auto Authored =
				LogicalToPixels(TLogicalBounds{ Child.Position.X, Child.Position.Y, Child.Width.value_or(0), Child.Height.value_or(0) }, Dpi);
			auto Bounds = Align == TAlign::None ? Authored : NativeBounds.value_or(Authored);
			if (const auto Size = AutomaticPictureSize(Picture, AutoSize, Align, MinWidth, MinHeight))
			{
				const auto Pixels = LogicalToPixels(*Size, Dpi);
				Bounds.Width = Pixels.Width;
				Bounds.Height = Pixels.Height;
			}
			Prepared = PreparePictureState(Picture, Stretch, Proportional, Center, Bounds, Dpi,
				Picture == C.Picture_ && Transparent == C.Transparent_ ? C.PictureState_.get() : nullptr);
		}

		bool IsCurrent() const override
		{
			const auto* C = Target.Model();
			return C && LayoutGuard.Current() && C->PictureRevision_ == Revision && C->GetGeometry() == Geometry && C->GetParent() == Parent.Get() &&
				C->GetMinWidth() == MinWidth && C->GetMinHeight() == MinHeight && C->GetAlign() == Align && C->GetNativeBounds() == NativeBounds &&
				(!Parent || Parent.Get()->GetWindowDpi() == ParentDpi);
		}

		void Publish() noexcept override
		{
			auto& C = *Target.Model();
			std::swap(C.Picture_, Picture);
			C.PictureState_.swap(Prepared);
			C.Stretch_ = Stretch;
			C.Center_ = Center;
			C.Proportional_ = Proportional;
			C.Transparent_ = Transparent;
			C.AutoSize_ = AutoSize;
			++C.PictureRevision_;
		}

		void Complete() override
		{
			if (auto* C = Target.Get())
			{
				TLayoutAccess::CompleteGeometry(*C, C->GeometryRevision_);
				if (Target)
					TGraphicAccess::Changed(*Target.Get());
			}
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TGraphicAccess::PreparePictureValues(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TPictureWrite>(DescriptorReceiver<TImage>(C), V);
	}

	void TGraphicAccess::ApplyPictureValues(TImage& C, std::span<const TPropertyValue> V)
	{
		TDispatchScope Scope(C.GetContext());
		C.CheckMutable();
		const auto Before = PictureValues(C);
		ValidatePictureValues(V);
		if (std::get<TImageCollection>(Before[0]) == std::get<TImageCollection>(V[0]) && std::get<bool>(Before[1]) == std::get<bool>(V[1]) &&
			std::get<bool>(Before[2]) == std::get<bool>(V[2]) && std::get<bool>(Before[3]) == std::get<bool>(V[3]) &&
			std::get<bool>(Before[4]) == std::get<bool>(V[4]) && std::get<bool>(Before[5]) == std::get<bool>(V[5]))
			return;
		ApplyGraphicWrite(PreparePictureValues(C, Before, V));
	}

	void TGraphicAccess::ProjectPicture(TImage& C, TPixelBounds Bounds, TDpi Dpi)
	{
		if (C.PictureState_->Bounds.Width == Bounds.Width && C.PictureState_->Bounds.Height == Bounds.Height && C.PictureState_->Dpi == Dpi)
			return;
		auto Prepared = PreparePictureState(C.Picture_, C.Stretch_, C.Proportional_, C.Center_, Bounds, Dpi, C.PictureState_.get());
		C.PictureState_.swap(Prepared);
	}
}

TImage::TImage(TConstructionKey Key)
	: TGraphicControl(Key, TAccessibleRole::Image)
	, PictureState_(std::make_shared<Detail::TPictureState>())
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 105, 105 });
}

TImage::~TImage() noexcept = default;

void TImage::PrepareControlDisposal() noexcept
{
	PictureState_.reset();
}

TImageCollection TImage::GetPicture() const
{
	GetContext().CheckThread();
	return Picture_;
}

void TImage::SetPicture(const TImageCollection& V)
{
	auto Values = Detail::PictureValues(*this);
	Values[0] = V;
	Detail::TGraphicAccess::ApplyPictureValues(*this, Values);
}

std::optional<TLogicalSize> TImage::GetAutomaticSize() const
{
	return Detail::AutomaticPictureSize(Picture_, AutoSize_, GetAlign(), GetMinWidth(), GetMinHeight());
}

void TImage::ApplyNativePixelBounds(TPixelBounds Bounds)
{
	const auto Dpi = Detail::TLayoutAccess::ProjectionDpi(*this);
	if (!Dpi)
		throw std::logic_error("Picture projection requires parent DPI.");
	Detail::TGraphicAccess::ProjectPicture(*this, Bounds, *Dpi);
	TGraphicControl::ApplyNativePixelBounds(Bounds);
}

void TImage::Paint(TPaintCanvas& Canvas)
{
	if (!Picture_.GetCount())
		return;
	const auto Prepared = PictureState_;
	if (Prepared->Dpi != Canvas.GetDpi())
		throw std::logic_error("Picture projection is not current.");
	Detail::PaintPicture(*Prepared, Picture_.GetAsset(0), Transparent_, Canvas.State_->Dc);
}

bool TImage::GetStretch() const
{
	GetContext().CheckThread();
	return Stretch_;
}

void TImage::SetStretch(bool V)
{
	auto Values = Detail::PictureValues(*this);
	Values[1] = V;
	Detail::TGraphicAccess::ApplyPictureValues(*this, Values);
}

bool TImage::GetCenter() const
{
	GetContext().CheckThread();
	return Center_;
}

void TImage::SetCenter(bool V)
{
	auto Values = Detail::PictureValues(*this);
	Values[2] = V;
	Detail::TGraphicAccess::ApplyPictureValues(*this, Values);
}

bool TImage::GetProportional() const
{
	GetContext().CheckThread();
	return Proportional_;
}

void TImage::SetProportional(bool V)
{
	auto Values = Detail::PictureValues(*this);
	Values[3] = V;
	Detail::TGraphicAccess::ApplyPictureValues(*this, Values);
}

bool TImage::GetTransparent() const
{
	GetContext().CheckThread();
	return Transparent_;
}

void TImage::SetTransparent(bool V)
{
	auto Values = Detail::PictureValues(*this);
	Values[4] = V;
	Detail::TGraphicAccess::ApplyPictureValues(*this, Values);
}

bool TImage::GetAutoSize() const
{
	GetContext().CheckThread();
	return AutoSize_;
}

void TImage::SetAutoSize(bool V)
{
	auto Values = Detail::PictureValues(*this);
	Values[5] = V;
	Detail::TGraphicAccess::ApplyPictureValues(*this, Values);
}

const TClassIdentity& TImage::StaticIdentity()
{
	static const TClassIdentity Identity("TImage", &TGraphicControl::StaticIdentity(),
		[]
		{
			auto Traits = TGraphicControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 105, 105 };
			Traits.InputEvents |= Dcl::Detail::InputClick | Dcl::Detail::InputDoubleClick | Dcl::Detail::InputMouseDown | Dcl::Detail::InputMouseUp |
				Dcl::Detail::InputMouseMove | Dcl::Detail::InputMouseEnter | Dcl::Detail::InputMouseLeave;
			return Traits;
		}());
	return Identity;
}

const TClassDescriptor& TImage::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		const auto Receiver = [](TComponent& C)
		{
			(void)Detail::DescriptorReceiver<TImage>(C);
		};
		const std::array Properties{ MakeProperty<TImage, TImageCollection, &TImage::GetPicture, &TImage::SetPicture>(
										 "Picture", nullptr, TPropertyRole::PersistentValue,
										 [](const TPropertyValue& V)
										 {
											 if (std::get<TImageCollection>(V).GetCount() > 1)
												 throw std::invalid_argument("Picture permits zero or one image asset.");
										 },
										 L"Zero or one image asset, with exact source variants.")
										 .WithCategory(TPropertyCategory::Appearance)
										 .WithWireFormat(TPropertyWireFormat::SingleImage)
										 .WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Picture)),
			MakeProperty<TImage, bool, &TImage::GetStretch, &TImage::SetStretch>(
				"Stretch", nullptr, TPropertyRole::PersistentValue, nullptr, L"Scale the picture to the client area.")
				.WithCategory(TPropertyCategory::Appearance),
			MakeProperty<TImage, bool, &TImage::GetCenter, &TImage::SetCenter>(
				"Center", nullptr, TPropertyRole::PersistentValue, nullptr, L"Center the destination rectangle inside the client area.")
				.WithCategory(TPropertyCategory::Appearance),
			MakeProperty<TImage, bool, &TImage::GetProportional, &TImage::SetProportional>(
				"Proportional", nullptr, TPropertyRole::PersistentValue, nullptr, L"Preserve the source aspect ratio when fitting or shrinking.")
				.WithCategory(TPropertyCategory::Appearance),
			MakeProperty<TImage, bool, &TImage::GetTransparent, &TImage::SetTransparent>("Transparent", nullptr, TPropertyRole::PersistentValue,
				nullptr, L"Honor bitmap alpha and masks; icon masks and PNG alpha always remain active.")
				.WithCategory(TPropertyCategory::Appearance),
			MakeProperty<TImage, bool, &TImage::GetAutoSize, &TImage::SetAutoSize>("AutoSize", nullptr, TPropertyRole::PersistentValue, nullptr,
				L"Measure the unaligned control from the canonical picture while preserving authored geometry.")
				.WithCategory(TPropertyCategory::Layout) };

		const std::array<TPropertyAssignment, 7> Defaults{ { { "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 105, 105 } } },
			{ "Picture", TImageCollection{} }, { "Stretch", false }, { "Center", false }, { "Proportional", false }, { "Transparent", false },
			{ "AutoSize", false } } };
		const std::array Groups{ TPropertyGroupDescriptor(
			"PictureData", Detail::PictureMembers, Detail::ValidatePictureValues,
			[](TComponent& C, std::span<const TPropertyValue> V)
			{
				Detail::TGraphicAccess::ApplyPictureValues(Detail::DescriptorReceiver<TImage>(C), V);
			},
			Receiver, nullptr, TPropertyGroupLoadPhase::BeforeOwnership, Detail::TGraphicAccess::PreparePictureValues) };
		return TClassDescriptor(StaticIdentity(), &TGraphicControl::StaticClass(), std::vector(Properties.begin(), Properties.end()),
			Detail::ControlInputEvents<TImage,
				Detail::InputClick | Detail::InputDoubleClick | Detail::InputMouseDown | Detail::InputMouseUp | Detail::InputMouseMove |
					Detail::InputMouseEnter | Detail::InputMouseLeave>(),
			TClassConstruction::Concrete, std::vector(Defaults.begin(), Defaults.end()), std::vector(Groups.begin(), Groups.end()));
	}();
	return Type;
}

const TClassIdentity& TImage::GetClassIdentity() const
{
	return StaticIdentity();
}

void TCompiledFormWrites::ShapeStyle(TShape& Control, std::int64_t Shape, const TPenValue& Pen, const TBrushValue& Brush)
{
	using namespace Detail;
	const std::array<TPropertyValue, 3> Values{ Shape, Pen, Brush };
	TGraphicAccess::ApplyShapeValues(Control, Values);
}

void TCompiledFormWrites::PictureData(
	TImage& Control, const TImageCollection& Picture, bool Stretch, bool Center, bool Proportional, bool Transparent, bool AutoSize)
{
	using namespace Detail;
	const std::array<TPropertyValue, 6> Values{ Picture, Stretch, Center, Proportional, Transparent, AutoSize };
	TGraphicAccess::ApplyPictureValues(Control, Values);
}
