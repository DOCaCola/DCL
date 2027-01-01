namespace Detail
{
	TLogicalBounds LogicalPaintBounds(TPixelBounds Pixels, TDpi Dpi)
	{
		// A logical clip encloses all assigned device pixels, including sub-unit edges.
		const auto Scale = Dpi.GetValue();
		const auto Left = static_cast<std::int64_t>(Pixels.Left) * 96 / Scale;
		const auto Top = static_cast<std::int64_t>(Pixels.Top) * 96 / Scale;
		const auto Right = ((static_cast<std::int64_t>(Pixels.Left) + Pixels.Width) * 96 + Scale - 1) / Scale;
		const auto Bottom = ((static_cast<std::int64_t>(Pixels.Top) + Pixels.Height) * 96 + Scale - 1) / Scale;
		if (Right > INT_MAX || Bottom > INT_MAX)
			throw std::out_of_range("Logical paint clip exceeds the coordinate range.");
		return { static_cast<int>(Left), static_cast<int>(Top), static_cast<int>(Right - Left), static_cast<int>(Bottom - Top) };
	}

	struct TPaintCanvasState
	{
		HDC Dc;
		TComponentRef<TControl> Source;
		TDpi Dpi;
		TLogicalBounds Bounds, Update;
		TNativeFontPool& Fonts;
		const TNativeColorEnvironment& Colors;
		TComponentRef<TWinControl> Parent;
		std::uint64_t ParentNative, ParentGraphics, ParentFont;
		std::uint64_t Geometry, Font, ColorRevision, Caption, ParentRevision;

		TPaintCanvasState(HDC H, TControl& C, TDpi D, TLogicalBounds B, TLogicalBounds U, TNativeFontPool& F, const TNativeColorEnvironment& E)
			: Dc(H)
			, Source(C)
			, Dpi(D)
			, Bounds(B)
			, Update(U)
			, Fonts(F)
			, Colors(E)
			, Parent(*C.Parent_)
			, ParentNative(C.Parent_->NativeGeneration_)
			, ParentGraphics(C.Parent_->NativeState_->Graphics->Revision)
			, ParentFont(C.Parent_->FontRevision_)
			, Geometry(C.GeometryRevision_)
			, Font(C.FontRevision_)
			, ColorRevision(C.ColorRevision_)
			, Caption(C.CaptionRevision_)
			, ParentRevision(C.ParentRevision_)
		{
		}

		TControl& Check() const
		{
			auto* C = Source.Get();
			if (!C)
				throw std::logic_error("Paint source is no longer available.");
			C->GetContext().CheckThread();
			auto* P = Parent.Get();
			if (!P || C->Parent_ != P || P->NativeGeneration_ != ParentNative || P->NativeState_->Graphics->Revision != ParentGraphics ||
				P->FontRevision_ != ParentFont || C->GeometryRevision_ != Geometry || C->FontRevision_ != Font ||
				C->ColorRevision_ != ColorRevision || C->CaptionRevision_ != Caption || C->ParentRevision_ != ParentRevision ||
				P->GetWindowDpi() != std::optional<TDpi>{ Dpi })
				throw std::logic_error("Paint view was superseded.");
			return *C;
		}

		COLORREF Color(const TColorValue& Value, bool Text) const
		{
			Check();
			ValidateColorValue(Value);
			const auto Resolved = std::holds_alternative<TParentColor>(Value)
				? TNativeContentAccess::ResolveKnown(*Parent.Get(), Text, TContentColorDefaults{}, nullptr)
				: Value;
			const auto Result = ResolveNativeColorToken(Resolved, Colors);
			Check();
			return Result;
		}
	};

	class TCanvasDcScope
	{
	public:
		explicit TCanvasDcScope(HDC Dc)
			: Dc_(Dc)
			, Saved_(SaveDC(Dc))
		{
			if (!Saved_)
				NativeError("Save paint DC");
		}

		~TCanvasDcScope() noexcept
		{
			if (!RestoreDC(Dc_, Saved_))
				FatalNativeCleanup();
		}

		TCanvasDcScope(const TCanvasDcScope&) = delete;

	private:
		HDC Dc_;
		int Saved_;
	};

	class TCanvasObject
	{
	public:
		explicit TCanvasObject(HGDIOBJ Value)
			: Value_(Value)
		{
			if (!Value_)
				NativeError("Create paint resource");
		}

		~TCanvasObject() noexcept
		{
			if (!DeleteObject(Value_))
				FatalNativeCleanup();
		}

		HGDIOBJ Get() const noexcept
		{
			return Value_;
		}

		TCanvasObject(const TCanvasObject&) = delete;

	private:
		HGDIOBJ Value_;
	};

	void CanvasSelect(HDC Dc, HGDIOBJ Value)
	{
		const auto Old = SelectObject(Dc, Value);
		if (!Old || Old == HGDI_ERROR)
			NativeError("Select paint resource");
	}

	HPEN CanvasPen(const TPaintCanvasState& S, const TPenValue& Value)
	{
		ValidatePenValue(Value);
		constexpr std::array<DWORD, 7> Styles{ PS_SOLID, PS_DASH, PS_DOT, PS_DASHDOT, PS_DASHDOTDOT, PS_NULL, PS_INSIDEFRAME };
		const auto Style = Styles[static_cast<unsigned>(Value.Style)];
		if (Value.Style == TPenStyle::Clear)
			return CreatePen(PS_NULL, 0, 0);
		if (!Value.Width && Value.Style != TPenStyle::InsideFrame)
			return CreatePen(static_cast<int>(Style), 0, S.Color(Value.Color, true));
		const auto Width = Value.Width ? LogicalToPixels(TLogicalSize{ Value.Width, 0 }, S.Dpi).Width : 1;
		const LOGBRUSH Brush{ BS_SOLID, S.Color(Value.Color, true), 0 };
		return ExtCreatePen(PS_GEOMETRIC | Style, static_cast<DWORD>((std::max)(1, Width)), &Brush, 0, nullptr);
	}

	HBRUSH CanvasBrush(const TPaintCanvasState& S, const TBrushValue& Value)
	{
		ValidateBrushValue(Value);
		const auto Color = S.Color(Value.Color, false);
		if (Value.Style == TBrushStyle::Solid)
			return CreateSolidBrush(Color);
		if (Value.Style == TBrushStyle::Clear)
		{
			const LOGBRUSH Brush{ BS_NULL, 0, 0 };
			return CreateBrushIndirect(&Brush);
		}
		constexpr std::array<int, 6> Hatches{ HS_HORIZONTAL, HS_VERTICAL, HS_FDIAGONAL, HS_BDIAGONAL, HS_CROSS, HS_DIAGCROSS };
		return CreateHatchBrush(Hatches[static_cast<unsigned>(Value.Style) - 2], Color);
	}

	template<class Draw>
	void CanvasShape(TPaintCanvasState& S, TLogicalBounds Bounds, const TPenValue& Pen, const TBrushValue& Brush, Draw&& Work)
	{
		S.Check();
		if (Bounds.Width < 0 || Bounds.Height < 0)
			throw std::invalid_argument("Paint size must be nonnegative.");
		ValidatePenValue(Pen);
		ValidateBrushValue(Brush);
		if (!Bounds.Width || !Bounds.Height)
			return;
		const auto B = LogicalToPixels(Bounds, S.Dpi);
		ValidatePixelBounds(B);
		TCanvasObject P(CanvasPen(S, Pen)), F(CanvasBrush(S, Brush));
		TCanvasDcScope Dc(S.Dc);
		CanvasSelect(S.Dc, P.Get());
		CanvasSelect(S.Dc, F.Get());
		if (!SetROP2(S.Dc, static_cast<int>(Pen.Mode) + 1))
			NativeError("Set paint pen mode");
		if (!Work(B))
			NativeError("Draw paint shape");
	}
}

TLogicalBounds TPaintCanvas::GetBounds() const
{
	State_->Check();
	return State_->Bounds;
}

TLogicalBounds TPaintCanvas::GetUpdateBounds() const
{
	State_->Check();
	return State_->Update;
}

TDpi TPaintCanvas::GetDpi() const
{
	State_->Check();
	return State_->Dpi;
}

void TPaintCanvas::Line(TLogicalPoint From, TLogicalPoint To, const TPenValue& Pen)
{
	State_->Check();
	const auto A = LogicalToPixels(From, State_->Dpi), B = LogicalToPixels(To, State_->Dpi);
	Detail::TCanvasObject P(Detail::CanvasPen(*State_, Pen));
	Detail::TCanvasDcScope Dc(State_->Dc);
	Detail::CanvasSelect(State_->Dc, P.Get());
	if (!SetROP2(State_->Dc, static_cast<int>(Pen.Mode) + 1))
		NativeError("Set line pen mode");
	if (!MoveToEx(State_->Dc, A.X, A.Y, nullptr) || !LineTo(State_->Dc, B.X, B.Y))
		NativeError("Draw paint line");
}

void TPaintCanvas::Rectangle(TLogicalBounds B, const TPenValue& P, const TBrushValue& F)
{
	Detail::CanvasShape(*State_, B, P, F,
		[&](TPixelBounds R)
		{
			return ::Rectangle(State_->Dc, R.Left, R.Top, R.Left + R.Width, R.Top + R.Height);
		});
}

void TPaintCanvas::RoundRectangle(TLogicalBounds B, TLogicalSize Radius, const TPenValue& P, const TBrushValue& F)
{
	if (Radius.Width < 0 || Radius.Height < 0)
		throw std::invalid_argument("Paint radius must be nonnegative.");
	const auto D = LogicalToPixels(Radius, State_->Dpi);
	Detail::CanvasShape(*State_, B, P, F,
		[&](TPixelBounds R)
		{
			return ::RoundRect(State_->Dc, R.Left, R.Top, R.Left + R.Width, R.Top + R.Height, D.Width, D.Height);
		});
}

void TPaintCanvas::Ellipse(TLogicalBounds B, const TPenValue& P, const TBrushValue& F)
{
	Detail::CanvasShape(*State_, B, P, F,
		[&](TPixelBounds R)
		{
			return ::Ellipse(State_->Dc, R.Left, R.Top, R.Left + R.Width, R.Top + R.Height);
		});
}

void TPaintCanvas::Text(TLogicalBounds Bounds, std::wstring_view Text, const TFontValue& Font, const TColorValue& Color)
{
	auto& Source = State_->Check();
	Detail::ValidateFontValue(Font);
	if (Text.size() > INT_MAX || Bounds.Width < 0 || Bounds.Height < 0)
		throw std::out_of_range("Paint text dimensions exceed the native range.");
	const auto Ink = State_->Color(Color, true);
	if (Text.empty() || !Bounds.Width || !Bounds.Height)
		return;
	const auto& Resolved = std::holds_alternative<TParentFont>(Font) ? Detail::TNativeFontAccess::Resolve(*Source.GetParent()) : Font;
	const auto Pin = State_->Fonts.Prepare(Resolved, State_->Dpi);
	Detail::TCanvasDcScope Dc(State_->Dc);
	Detail::CanvasSelect(State_->Dc, Pin->GetHandle());
	if (SetTextColor(State_->Dc, Ink) == CLR_INVALID || !SetBkMode(State_->Dc, TRANSPARENT))
		NativeError("Set paint text colors");
	const auto B = LogicalToPixels(Bounds, State_->Dpi);
	RECT R{ B.Left, B.Top, B.Left + B.Width, B.Top + B.Height };
	if (!DrawTextW(State_->Dc, Text.data(), static_cast<int>(Text.size()), &R, DT_LEFT | DT_TOP | DT_NOPREFIX | DT_WORDBREAK))
		NativeError("Draw paint text");
}

void TPaintCanvas::Image(TLogicalBounds Bounds, const TNativeImageView& View, int Index, bool Transparent)
{
	State_->Check();
	const auto List = View.GetHandle();
	if (Index < 0 || Index >= ImageList_GetImageCount(List))
		throw std::out_of_range("Paint image index is unavailable.");
	if (Bounds.Width < 0 || Bounds.Height < 0)
		throw std::invalid_argument("Paint image size must be nonnegative.");
	if (!Bounds.Width || !Bounds.Height)
		return;
	const auto B = LogicalToPixels(Bounds, State_->Dpi);
	Detail::ValidatePixelBounds(B);
	Detail::TCanvasDcScope Dc(State_->Dc);
	if (!ImageList_DrawEx(List, Index, State_->Dc, B.Left, B.Top, B.Width, B.Height, CLR_NONE, CLR_NONE, Transparent ? ILD_TRANSPARENT : ILD_NORMAL))
		NativeError("Draw paint image");
}
