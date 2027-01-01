DWORD TrendPixel(COLORREF Color) noexcept
{
	return RGB(GetBValue(Color), GetGValue(Color), GetRValue(Color));
}

struct TTrendPixelBuffer
{
	DWORD* Data;
	int Stride;
};

// A graph owns its background, grid and all area fills. Compose those layers once
// in device pixels, then let GDI apply the destination clip in a single transfer.
// Antialiased graphs compose their lines here too, weighting each pixel by the
// share of it that the fill area or the stroke covers.
class TTrendRaster
{
public:
#ifdef DCL_RUNTIME_INSTRUMENTED
	std::size_t PixelBytes() const
	{
		return Pixels_.capacity() * sizeof(DWORD);
	}
#endif
	// Aliased graphs compose only translucent fills, and only where device pixels match logical units.
	static bool ComposesAliased(HDC Dc, const TTrendInks& Inks)
	{
		if (!std::ranges::any_of(Inks.Series,
				[](const TSeriesInk& S)
				{
					return S.Filled && S.Opacity < 100;
				}))
			return false;
		return GetDeviceCaps(Dc, TECHNOLOGY) == DT_RASDISPLAY && GetMapMode(Dc) == MM_TEXT && GetGraphicsMode(Dc) == GM_COMPATIBLE &&
			GetLayout(Dc) == 0;
	}

	// Repair columns are relative to the plot and disjoint. An empty span draws the full clipped plot.
	using TColumns = std::span<const std::pair<int, int>>;

	void Begin(const RECT& Area, const TTrendInks& Inks, bool Reference, TTrendPixelBuffer Target, TColumns Columns)
	{
		Area_ = Area;
		Width_ = Area.right - Area.left;
		Columns_ = Columns;
		Background_ = TrendPixel(Inks.Background);
		Grid_ = TrendPixel(Inks.Grid);
		FirstFill_ = !Reference;
		if (Target.Data)
		{
			Stride_ = Target.Stride;
			Data_ = Target.Data;
			PaintRect(Area_, Background_);
		}
		else
		{
			Stride_ = Width_;
			Pixels_.assign(static_cast<std::size_t>(Width_) * (Area.bottom - Area.top), Background_);
			Data_ = Pixels_.data();
		}
	}

	void GridLine(const RECT& Line)
	{
		RECT R{};
		if (IntersectRect(&R, &Line, &Area_))
			PaintRect(R, Grid_);
	}

	void DrawReference(
		Detail::TCustomPaintBitmap& Bitmap, const RECT& Bounds, const TReferenceInk& Reference, TDpi Dpi, bool ClientCoordinates = false)
	{
		if (Reference.Label.empty())
		{
			RECT Line{};
			const auto BoundsOfLine = Reference.LineBounds(Bounds, Dpi);
			if (IntersectRect(&Line, &BoundsOfLine, &Area_))
				PaintRect(Line, TrendPixel(Reference.Line));
			return;
		}
		const auto Dc = Bitmap.GetDc();
		const Detail::TNativeDcState Saved(Dc);
		if (!ClientCoordinates)
			SetViewportOrgEx(Dc, -Area_.left, -Area_.top, nullptr);
		IntersectClipRect(Dc, Area_.left, Area_.top, Area_.right, Area_.bottom);
		Reference.Draw(Dc, Bounds, Dpi);
		GdiFlush(); // The area-fill pass reads the pixels written by GDI.
	}

	void Fill(std::span<const POINT> Polygon, const TSeriesInk& Ink)
	{
		const auto Curve = Polygon.first(Polygon.size() - 2);
		const unsigned Alpha = MulDiv(Ink.Opacity, 256, 100);
		const DWORD Source = TrendPixel(Ink.Fill);
		const DWORD Paper = Blend(Background_, Source, Alpha);
		const DWORD Grid = Blend(Grid_, Source, Alpha);
		for (std::size_t I = 1; I < Curve.size(); ++I)
		{
			const POINT A = Curve[I - 1], B = Curve[I];
			const int Dx = B.x - A.x, Dy = B.y - A.y;
			const auto Right = std::min(B.x, Area_.right);
			for (auto X = std::max(A.x, Area_.left); X < Right; ++X)
			{
				// The native polygon includes its left boundary and excludes its right one.
				const auto Rise = static_cast<std::int64_t>(X - A.x) * Dy;
				const auto Top = std::max(Area_.top, A.y + static_cast<LONG>(Rise / Dx) + (Dy > 0));
				for (auto Y = Top; Y < Area_.bottom; ++Y)
				{
					auto& P = *At(X, Y);
					P = FirstFill_ ? (P == Background_ ? Paper : Grid) : Blend(P, Source, Alpha);
				}
			}
		}
		FirstFill_ = false;
	}

	void SmoothFill(std::span<const POINT> Polygon, const TSeriesInk& Ink)
	{
		const auto Curve = Polygon.first(Polygon.size() - 2);
		Pieces_.clear();
		Alpha_ = MulDiv(Ink.Opacity, 256, 100);
		Source_ = TrendPixel(Ink.Fill);
		Paper_ = Blend(Background_, Source_, Alpha_);
		GridPaper_ = Blend(Grid_, Source_, Alpha_);
		LONG Column = Area_.left;
		for (std::size_t I = 1; I < Curve.size(); ++I)
		{
			const auto A = Vertex(Curve, I - 1), B = Vertex(Curve, I);
			// A vertical step encloses no area. The line covers it.
			if (B.X <= A.X)
				continue;
			const float Slope = (B.Y - A.Y) / (B.X - A.X);
			const auto Right = std::min(static_cast<LONG>(std::ceil(B.X)), Area_.right);
			ForColumns(std::max(static_cast<LONG>(std::floor(A.X)), Area_.left), Right,
				[&](LONG LeftColumn, LONG End)
				{
					for (auto X = LeftColumn; X < End; ++X)
					{
						if (X != Column)
						{
							FillColumn(Column);
							Column = X;
						}
						const float Left = std::max(A.X, static_cast<float>(X)), Next = std::min(B.X, static_cast<float>(X + 1));
						Pieces_.push_back({ Next - Left, A.Y + (Left - A.X) * Slope, A.Y + (Next - A.X) * Slope });
					}
				});
		}
		FillColumn(Column);
		FirstFill_ = false;
	}

	// Strokes have round joins and flat ends. Dashes repeat three line widths drawn, one skipped.
	void SmoothLine(std::span<const POINT> Run, const TSeriesInk& Ink)
	{
		Vertices_.clear();
		Segments_.clear();
		float Travel = 0;
		for (std::size_t I = 0; I < Run.size(); ++I)
		{
			Vertices_.push_back(Vertex(Run, I));
			if (I == 0)
				continue;
			const auto A = Vertices_[I - 1], B = Vertices_[I];
			const float Dx = B.X - A.X, Dy = B.Y - A.Y;
			const float Length = std::sqrt(Dx * Dx + Dy * Dy);
			Segments_.push_back({ Length ? Dx / Length : 0, Length ? Dy / Length : 0, Length, Travel });
			Travel += Length;
		}
		TStroke Stroke{ Ink.Width / 2.f, static_cast<float>(Ink.Width), Ink.Dashed, Vertices_.size() - 1 };
		const float Reach = Stroke.Half + .5f;
		const DWORD Source = TrendPixel(Ink.Line);
		const auto Right = std::min(static_cast<LONG>(std::ceil(Vertices_.back().X + Reach)), Area_.right);
		std::size_t First = 0;
		ForColumns(std::max(static_cast<LONG>(std::floor(Vertices_.front().X - Reach)), Area_.left), Right,
			[&](LONG Left, LONG End)
			{
				for (auto X = Left; X < End; ++X)
				{
					const float Low = X - Reach, High = X + 1 + Reach;
					while (First + 1 < Stroke.Segments && Vertices_[First + 1].X < Low)
						++First;
					auto Last = First;
					float Top = FLT_MAX, Bottom = -FLT_MAX;
					for (; Last < Stroke.Segments && Vertices_[Last].X <= High; ++Last)
					{
						const auto A = Vertices_[Last], B = Vertices_[Last + 1];
						const auto At = [&](float Edge)
						{
							return B.X > A.X ? A.Y + (std::clamp(Edge, A.X, B.X) - A.X) * (B.Y - A.Y) / (B.X - A.X) : A.Y;
						};
						const float From = B.X > A.X ? At(Low) : A.Y, To = B.X > A.X ? At(High) : B.Y;
						Top = std::min({ Top, From, To });
						Bottom = std::max({ Bottom, From, To });
					}
					const auto Below = std::min(static_cast<LONG>(std::ceil(Bottom + Reach)), Area_.bottom);
					for (auto Y = std::max(static_cast<LONG>(std::floor(Top - Reach)), Area_.top); Y < Below; ++Y)
					{
						float Cover = 0;
						for (auto S = First; S < Last; ++S)
							Cover = std::max(Cover, Coverage(Stroke, S, X + .5f, Y + .5f));
						if (Cover > 0)
						{
							auto& P = *At(X, Y);
							P = Blend(P, Source, static_cast<unsigned>(Cover * 256 + .5f));
						}
					}
				}
			});
	}

	void Present(HDC Dc, const Detail::TCustomPaintBitmap* Bitmap) const
	{
		if (IsRectEmpty(&Area_))
			return;
		if (Bitmap)
		{
			if (!BitBlt(Dc, Area_.left, Area_.top, Width_, Area_.bottom - Area_.top, Bitmap->GetDc(), 0, 0, SRCCOPY))
				throw std::system_error(GetLastError(), std::system_category(), "Present trend reference and fills");
			return;
		}
		PresentPixels(Dc, Area_, Data_);
	}

	static void PresentPixels(HDC Dc, const RECT& Area, const DWORD* Pixels)
	{
		const auto Width = Area.right - Area.left, Height = Area.bottom - Area.top;
		BITMAPINFO Info{};
		Info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
		Info.bmiHeader.biWidth = Width;
		Info.bmiHeader.biHeight = -Height;
		Info.bmiHeader.biPlanes = 1;
		Info.bmiHeader.biBitCount = 32;
		if (StretchDIBits(Dc, Area.left, Area.top, Width, Height, 0, 0, Width, Height, Pixels, &Info, DIB_RGB_COLORS, SRCCOPY) == GDI_ERROR)
			throw std::system_error(GetLastError(), std::system_category(), "Present trend plot");
	}

private:
	template<class Paint>
	void ForColumns(LONG Left, LONG Right, Paint&& Draw) const
	{
		if (Left >= Right)
			return;
		if (Columns_.empty())
		{
			Draw(Left, Right);
			return;
		}
		const auto First = std::ranges::upper_bound(Columns_, Left - Area_.left, {}, &std::pair<int, int>::second);
		for (auto I = First; I != Columns_.end() && Area_.left + I->first < Right; ++I)
			Draw(std::max(Left, Area_.left + I->first), std::min(Right, Area_.left + I->second));
	}

	void PaintRect(const RECT& R, DWORD Color)
	{
		ForColumns(R.left, R.right,
			[&](LONG Left, LONG Right)
			{
				for (auto Y = R.top; Y < R.bottom; ++Y)
					std::fill_n(At(Left, Y), Right - Left, Color);
			});
	}

	TColumns Columns_;

	struct TVertex
	{
		float X, Y;
	};

	// The part of a fill column between two x positions, with the curve's height at both.
	struct TPiece
	{
		float Width, From, To;

		// Area of the pixel row starting at Top that lies below the curve, in pixels.
		float Coverage(float Top) const noexcept
		{
			// Integral of the covered height clamped to the row, as a function of the row bottom minus the curve.
			const auto Integral = [](float U)
			{
				return U <= 0 ? 0.f : U < 1 ? U * U / 2 : U - .5f;
			};
			const float A = Top + 1 - From, B = Top + 1 - To;
			if (std::abs(B - A) < 1e-4f)
				return Width * std::clamp(A, 0.f, 1.f);
			return Width * (Integral(B) - Integral(A)) / (B - A);
		}
	};

	struct TStroke
	{
		float Half, Width;
		bool Dashed;
		std::size_t Segments;
	};

	struct TSegment
	{
		float UnitX, UnitY, Length, Start;
	};

	// Samples lie on pixel centers. A run's first sample and the step past its last one
	// lie on pixel edges, so line and fill cover the outer sample columns completely.
	static TVertex Vertex(std::span<const POINT> Run, std::size_t I) noexcept
	{
		const float Inner = I > 0 && I + 1 < Run.size() ? .5f : 0.f;
		return { Run[I].x + Inner, Run[I].y + .5f };
	}

	// Rows the curve crosses get their exact covered area. Rows below it are covered across the column span.
	void FillColumn(LONG X)
	{
		if (Pieces_.empty())
			return;
		float Span = 0, Top = FLT_MAX, Bottom = -FLT_MAX;
		for (const auto& P : Pieces_)
		{
			Span += P.Width;
			Top = std::min({ Top, P.From, P.To });
			Bottom = std::max({ Bottom, P.From, P.To });
		}
		const auto Edge = std::clamp(static_cast<LONG>(std::floor(Top)), Area_.top, Area_.bottom);
		const auto Body = std::clamp(static_cast<LONG>(std::floor(Bottom)) + 1, Edge, Area_.bottom);
		for (auto Y = Edge; Y < Body; ++Y)
		{
			float Share = 0;
			for (const auto& P : Pieces_)
				Share += P.Coverage(static_cast<float>(Y));
			auto& Target = *At(X, Y);
			Target = Blend(Target, Source_, static_cast<unsigned>(std::min(Share, 1.f) * Alpha_ + .5f));
		}
		const bool Whole = Span > 1 - 1e-4f;
		const auto Alpha = Whole ? Alpha_ : static_cast<unsigned>(Span * Alpha_ + .5f);
		for (auto Y = Body; Y < Area_.bottom; ++Y)
		{
			auto& P = *At(X, Y);
			P = FirstFill_ && Whole ? (P == Background_ ? Paper_ : GridPaper_) : Blend(P, Source_, Alpha);
		}
		Pieces_.clear();
	}

	// Coverage of the pixel centered at (X, Y) by one segment, from its distance to the stroke edge.
	float Coverage(const TStroke& Stroke, std::size_t S, float X, float Y) const noexcept
	{
		const auto A = Vertices_[S], B = Vertices_[S + 1];
		const auto& Segment = Segments_[S];
		const float X0 = X - A.X, Y0 = Y - A.Y, Length = Segment.Length;
		const float Along = X0 * Segment.UnitX + Y0 * Segment.UnitY;
		float Distance;
		if (Along < 0 || !Length)
			Distance = std::sqrt(X0 * X0 + Y0 * Y0);
		else if (Along > Length)
			Distance = std::sqrt((X - B.X) * (X - B.X) + (Y - B.Y) * (Y - B.Y));
		else
			Distance = std::abs(Y0 * Segment.UnitX - X0 * Segment.UnitY);
		float Cover = std::clamp(Stroke.Half + .5f - Distance, 0.f, 1.f);
		if (S == 0)
			Cover = std::min(Cover, std::clamp(Along + .5f, 0.f, 1.f));
		if (S + 1 == Stroke.Segments)
			Cover = std::min(Cover, std::clamp(Length - Along + .5f, 0.f, 1.f));
		if (Stroke.Dashed && Cover > 0)
		{
			const float Period = 4 * Stroke.Width, Drawn = 3 * Stroke.Width;
			const float Phase = std::fmod(Segment.Start + std::clamp(Along, 0.f, Length), Period);
			const float Dash = Phase < Drawn ? std::min(Phase, Drawn - Phase) + .5f : .5f - std::min(Phase - Drawn, Period - Phase);
			Cover = std::min(Cover, std::clamp(Dash, 0.f, 1.f));
		}
		return Cover;
	}

	static DWORD Blend(DWORD Dest, DWORD Source, unsigned Alpha) noexcept
	{
		const auto Mix = [&](DWORD Mask)
		{
			return (((Dest & Mask) * (256 - Alpha) + (Source & Mask) * Alpha) >> 8) & Mask;
		};
		return Mix(0xff00ff) | Mix(0x00ff00);
	}

	DWORD* At(LONG X, LONG Y)
	{
		return Data_ + static_cast<std::size_t>(Y - Area_.top) * Stride_ + (X - Area_.left);
	}

	std::vector<DWORD> Pixels_;
	std::vector<TPiece> Pieces_;
	std::vector<TVertex> Vertices_;
	std::vector<TSegment> Segments_;
	RECT Area_{};
	DWORD* Data_ = nullptr;
	LONG Width_ = 0, Stride_ = 0;
	DWORD Background_ = 0, Grid_ = 0, Source_ = 0, Paper_ = 0, GridPaper_ = 0;
	unsigned Alpha_ = 0;
	bool FirstFill_ = true;
};
