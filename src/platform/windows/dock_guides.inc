namespace Detail
{
	namespace
	{
		// Guide geometry in 96-based units. A site indicator frames one button; the
		// five-way indicator is a cross of five buttons.
		constexpr int DockGuideButton = 32;
		constexpr int DockGuideIndicator = 40;
		constexpr int DockGuideIndicatorInset = 4;
		constexpr int DockGuideCross = 112;
		constexpr int DockGuideInset = 8;
		// Guides are drawn at this many samples per pixel and axis; the share of
		// covered samples gives each pixel its alpha, which smooths the edges.
		constexpr LONG DockGuideSamples = 4;
		// Samples of this color are not covered by the guide, and the same color as a DIB pixel.
		constexpr COLORREF DockGuideKey = RGB(255, 0, 254);
		constexpr std::uint32_t DockGuideKeyPixel = 0xFF00FE;
		constexpr DWORD DockGuideStyle = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;

		RECT DockGuideSquare(LONG Left, LONG Top, LONG Size)
		{
			return { Left, Top, Left + Size, Top + Size };
		}

		// The tool a pane cross docks beside: the pane's active tool, or another one
		// when the dragged tool is the active tool.
		TControl* DockGuideNeighbour(const TDockPaneView& View, const TControl& Source)
		{
			auto* Active = View.Tools[View.Active].Get();
			if (Active != &Source)
				return Active;
			for (const auto& Tool : View.Tools)
				if (Tool.Get() != &Source)
					return Tool.Get();
			return nullptr;
		}

		TDockGuideChoice DockGuideChoiceOf(TDockGuidePart Part, TControl* Neighbour)
		{
			switch (Part)
			{
				case TDockGuidePart::SiteLeft:
					return { TAlign::Left, nullptr };
				case TDockGuidePart::SiteTop:
					return { TAlign::Top, nullptr };
				case TDockGuidePart::SiteRight:
					return { TAlign::Right, nullptr };
				case TDockGuidePart::SiteBottom:
					return { TAlign::Bottom, nullptr };
				case TDockGuidePart::PaneLeft:
					return { TAlign::Left, Neighbour };
				case TDockGuidePart::PaneTop:
					return { TAlign::Top, Neighbour };
				case TDockGuidePart::PaneRight:
					return { TAlign::Right, Neighbour };
				case TDockGuidePart::PaneBottom:
					return { TAlign::Bottom, Neighbour };
				default:
					return { TAlign::Client, Neighbour };
			}
		}

		// Maps a point of a 96-based design grid with its origin at Origin to pixels.
		POINT DockGuidePoint(POINT Origin, LONG X, LONG Y, TDpi Dpi)
		{
			return { Origin.x + DockPixels(X, Dpi), Origin.y + DockPixels(Y, Dpi) };
		}

		// The five-way indicator: a cross whose inner corners are cut diagonally.
		void PaintDockGuideCross(HDC Dc, RECT Cross, TDpi Dpi, const TDockPalette& Palette)
		{
			constexpr std::array<POINT, 16> Outline{ { { 36, 0 }, { 75, 0 }, { 75, 26 }, { 85, 36 }, { 111, 36 }, { 111, 75 }, { 85, 75 }, { 75, 85 },
				{ 75, 111 }, { 36, 111 }, { 36, 85 }, { 26, 75 }, { 0, 75 }, { 0, 36 }, { 26, 36 }, { 36, 26 } } };
			std::array<POINT, 16> Points{};
			const POINT Origin{ Cross.left, Cross.top };
			for (std::size_t I = 0; I < Outline.size(); ++I)
				Points[I] = DockGuidePoint(Origin, Outline[I].x, Outline[I].y, Dpi);
			SetDCBrushColor(Dc, Palette.Target.Background);
			SetDCPenColor(Dc, Palette.Target.Border);
			const auto Brush = SelectObject(Dc, GetStockObject(DC_BRUSH));
			const auto Pen = SelectObject(Dc, GetStockObject(DC_PEN));
			Polygon(Dc, Points.data(), static_cast<int>(Points.size()));
			SelectObject(Dc, Pen);
			SelectObject(Dc, Brush);
		}

		// A guide button shows a small window: a title bar and sides around its core,
		// on the side the tool would take, with an arrow toward that side.
		void PaintDockGuideButton(HDC Dc, RECT Button, TAlign Side, TDpi Dpi, const TDockPalette& Palette)
		{
			DockFill(Dc, Button, Palette.Target.ButtonBackground);
			SetDCBrushColor(Dc, Palette.Target.ButtonBorder);
			FrameRect(Dc, &Button, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
			const POINT Origin{ Button.left, Button.top };
			// Inclusive 96-based pixel bounds of the window for each side.
			RECT Window{ 4, 4, 27, 27 };
			if (Side == TAlign::Left)
				Window.right = 15;
			else if (Side == TAlign::Right)
				Window.left = 16;
			else if (Side == TAlign::Top)
				Window.bottom = 15;
			else if (Side == TAlign::Bottom)
				Window.top = 16;
			const auto Box = [&](LONG Left, LONG Top, LONG Right, LONG Bottom)
			{
				const auto From = DockGuidePoint(Origin, Left, Top, Dpi);
				const auto To = DockGuidePoint(Origin, Right + 1, Bottom + 1, Dpi);
				return RECT{ From.x, From.y, To.x, To.y };
			};
			const auto Ink = Palette.Target.GlyphBorder;
			DockFill(Dc, Box(Window.left, Window.top, Window.right, Window.top + 2), Ink);
			DockFill(Dc, Box(Window.left, Window.top + 3, Window.left, Window.bottom), Ink);
			DockFill(Dc, Box(Window.right, Window.top + 3, Window.right, Window.bottom), Ink);
			DockFill(Dc, Box(Window.left, Window.bottom, Window.right, Window.bottom), Ink);
			DockFill(Dc, Box(Window.left + 1, Window.top + 3, Window.right - 1, Window.bottom - 1), Palette.Target.GlyphBackground);
			if (Side == TAlign::Client)
				return;
			// The arrow points down on a bottom button; the other sides mirror or transpose it.
			constexpr std::array<POINT, 3> Down{ { { 12, 6 }, { 20, 6 }, { 16, 10 } } };
			std::array<POINT, 3> Arrow{};
			for (std::size_t I = 0; I < Down.size(); ++I)
			{
				const LONG X = Down[I].x;
				const LONG Y = Down[I].y;
				POINT Grid{ X, Y };
				if (Side == TAlign::Top)
					Grid = { X, DockGuideButton - Y };
				else if (Side == TAlign::Right)
					Grid = { Y, X };
				else if (Side == TAlign::Left)
					Grid = { DockGuideButton - Y, X };
				Arrow[I] = DockGuidePoint(Origin, Grid.x, Grid.y, Dpi);
			}
			SetDCBrushColor(Dc, Palette.Target.GlyphArrow);
			const auto Brush = SelectObject(Dc, GetStockObject(DC_BRUSH));
			const auto Pen = SelectObject(Dc, GetStockObject(NULL_PEN));
			Polygon(Dc, Arrow.data(), static_cast<int>(Arrow.size()));
			SelectObject(Dc, Pen);
			SelectObject(Dc, Brush);
		}

		// The side a framed guide button shows.
		TAlign DockGuideSide(TDockGuideShape Shape)
		{
			switch (Shape)
			{
				case TDockGuideShape::Left:
					return TAlign::Left;
				case TDockGuideShape::Top:
					return TAlign::Top;
				case TDockGuideShape::Right:
					return TAlign::Right;
				case TDockGuideShape::Bottom:
					return TAlign::Bottom;
				default:
					return TAlign::Client;
			}
		}

		// Draws a guide's shape filling Face: the cross with its unframed buttons, or
		// one button framed by an indicator square.
		void PaintDockGuide(HDC Dc, RECT Face, TDockGuideShape Shape, TDpi Dpi)
		{
			const auto& Palette = DockPalette();
			if (Shape == TDockGuideShape::Cross || Shape == TDockGuideShape::CrossWithoutCenter)
			{
				PaintDockGuideCross(Dc, Face, Dpi, Palette);
				const auto Button = [&](int Left, int Top, TAlign Side)
				{
					const RECT Bounds = DockGuideSquare(DockPixels(Left, Dpi), DockPixels(Top, Dpi), DockPixels(DockGuideButton, Dpi));
					PaintDockGuideButton(Dc, Bounds, Side, Dpi, Palette);
				};
				if (Shape == TDockGuideShape::Cross)
					Button(40, 40, TAlign::Client);
				Button(4, 40, TAlign::Left);
				Button(40, 4, TAlign::Top);
				Button(76, 40, TAlign::Right);
				Button(40, 76, TAlign::Bottom);
				return;
			}
			const LONG Line = DockPixels(1, Dpi);
			const LONG Inset = DockPixels(DockGuideIndicatorInset, Dpi);
			DockFill(Dc, Face, Palette.Target.Border);
			RECT Inner = Face;
			InflateRect(&Inner, -Line, -Line);
			DockFill(Dc, Inner, Palette.Target.Background);
			InflateRect(&Face, -Inset, -Inset);
			PaintDockGuideButton(Dc, Face, DockGuideSide(Shape), Dpi, Palette);
		}

		// A top-down 32-bit DIB section.
		TDockBitmap DockGuideBitmap(LONG Width, LONG Height, std::uint32_t*& Pixels)
		{
			BITMAPINFO Info{};
			Info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
			Info.bmiHeader.biWidth = Width;
			Info.bmiHeader.biHeight = -Height;
			Info.bmiHeader.biPlanes = 1;
			Info.bmiHeader.biBitCount = 32;
			Info.bmiHeader.biCompression = BI_RGB;
			void* Bits = nullptr;
			TDockBitmap Bitmap(CreateDIBSection(nullptr, &Info, DIB_RGB_COLORS, &Bits, nullptr, 0), &DeleteObject);
			if (!Bitmap)
				NativeError("Dock guide image");
			Pixels = static_cast<std::uint32_t*>(Bits);
			return Bitmap;
		}

		// One premultiplied pixel from a block of samples: the covered samples give
		// the alpha, and their colors averaged over the whole block give the color.
		std::uint32_t DockGuidePixel(const std::uint32_t* Block, LONG Stride)
		{
			constexpr std::uint32_t Count = DockGuideSamples * DockGuideSamples;
			std::uint32_t Covered = 0;
			std::uint32_t Red = 0;
			std::uint32_t Green = 0;
			std::uint32_t Blue = 0;
			for (LONG Y = 0; Y < DockGuideSamples; ++Y)
			{
				for (LONG X = 0; X < DockGuideSamples; ++X)
				{
					const std::uint32_t Sample = Block[Y * Stride + X] & 0xFFFFFFu;
					if (Sample == DockGuideKeyPixel)
						continue;
					++Covered;
					Red += (Sample >> 16) & 255u;
					Green += (Sample >> 8) & 255u;
					Blue += Sample & 255u;
				}
			}
			return (Covered * 255u / Count) << 24 | (Red / Count) << 16 | (Green / Count) << 8 | Blue / Count;
		}

		// The image of a guide window with premultiplied per-pixel alpha. The outline
		// is a half-transparent fill.
		TDockBitmap DockGuideImage(const TDockGuideLook& Look)
		{
			std::uint32_t* Pixels = nullptr;
			auto Image = DockGuideBitmap(Look.Width, Look.Height, Pixels);
			const std::size_t Size = static_cast<std::size_t>(Look.Width) * Look.Height;
			if (Look.Shape == TDockGuideShape::Outline)
			{
				constexpr std::uint32_t Alpha = 128;
				const auto Color = DockPalette().Outline;
				const std::uint32_t Red = GetRValue(Color) * Alpha / 255u;
				const std::uint32_t Green = GetGValue(Color) * Alpha / 255u;
				const std::uint32_t Blue = GetBValue(Color) * Alpha / 255u;
				std::fill_n(Pixels, Size, Alpha << 24 | Red << 16 | Green << 8 | Blue);
				return Image;
			}
			const LONG Width = Look.Width * DockGuideSamples;
			const LONG Height = Look.Height * DockGuideSamples;
			std::uint32_t* Samples = nullptr;
			const auto Sampled = DockGuideBitmap(Width, Height, Samples);
			const TDockDc Dc(CreateCompatibleDC(nullptr), &DeleteDC);
			if (!Dc)
				NativeError("Dock guide drawing");
			const auto Previous = SelectObject(Dc.get(), Sampled.get());
			const RECT Face{ 0, 0, Width, Height };
			DockFill(Dc.get(), Face, DockGuideKey);
			PaintDockGuide(Dc.get(), Face, Look.Shape, TDpi(Look.Dpi * DockGuideSamples));
			SelectObject(Dc.get(), Previous);
			GdiFlush();
			for (LONG Y = 0; Y < Look.Height; ++Y)
				for (LONG X = 0; X < Look.Width; ++X)
					Pixels[Y * Look.Width + X] = DockGuidePixel(Samples + Y * DockGuideSamples * Width + X * DockGuideSamples, Width);
			return Image;
		}

		// Draws a guide window with a new look at Position.
		void RenderDockGuide(TDockGuideLayer& Layer, const TDockGuideLook& Look, POINT Position)
		{
			auto Image = DockGuideImage(Look);
			const TDockDc Dc(CreateCompatibleDC(nullptr), &DeleteDC);
			if (!Dc)
				NativeError("Dock guide drawing");
			const auto Previous = SelectObject(Dc.get(), Image.get());
			SIZE Size{ Look.Width, Look.Height };
			POINT Origin{};
			BLENDFUNCTION Blend{ AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
			const BOOL Updated = UpdateLayeredWindow(Layer.Window, nullptr, &Position, &Size, Dc.get(), &Origin, 0, &Blend, ULW_ALPHA);
			SelectObject(Dc.get(), Previous);
			if (!Updated)
				NativeError("Draw dock guide");
			if (Layer.Image)
				DeleteObject(Layer.Image);
			Layer.Image = Image.release();
			Layer.Look = Look;
		}

		void DestroyDockGuideLayer(TDockGuideLayer& Layer)
		{
			if (Layer.Window && !DestroyWindow(Layer.Window))
				NativeError("Destroy dock guide window");
			if (Layer.Image)
				DeleteObject(Layer.Image);
			Layer = {};
		}
	} // namespace

	TDockGuides::~TDockGuides()
	{
		try
		{
			Clear();
		}
		catch (...)
		{
			FatalNativeCleanup();
		}
	}

	std::optional<TDockGuideChoice> TDockGuides::Track(TWinControl& Site, TControl& Source, POINT Screen)
	{
		Buttons.clear();
		Cross = {};
		CenterGuide = true;
		SiteRoot = GetAncestor(Site.GetHandle(), GA_ROOT);
		Dpi = *Site.GetWindowDpi();
		const LONG Indicator = DockPixels(DockGuideIndicator, Dpi);
		const LONG Inset = DockPixels(DockGuideInset, Dpi);
		RECT SiteRect{};
		GetWindowRect(Site.GetHandle(), &SiteRect);
		const LONG MidX = SiteRect.left + (SiteRect.right - SiteRect.left) / 2;
		const LONG MidY = SiteRect.top + (SiteRect.bottom - SiteRect.top) / 2;
		const auto& Panes = TDockingAccess::State(Site).Panes;
		// The document area takes guides for its four sides; it holds no tools.
		auto* DocumentArea = TDockingAccess::SiteDocument(Site);
		const bool Occupied = std::ranges::any_of(Panes,
								  [&](const TDockPaneView& View)
								  {
									  return DockGuideNeighbour(View, Source) != nullptr;
								  }) ||
			DocumentArea;
		TControl* Neighbour = nullptr;
		std::optional<POINT> Center;
		if (Occupied)
		{
			Buttons.push_back({ TDockGuidePart::SiteLeft, DockGuideSquare(SiteRect.left + Inset, MidY - Indicator / 2, Indicator) });
			Buttons.push_back({ TDockGuidePart::SiteTop, DockGuideSquare(MidX - Indicator / 2, SiteRect.top + Inset, Indicator) });
			Buttons.push_back({ TDockGuidePart::SiteRight, DockGuideSquare(SiteRect.right - Inset - Indicator, MidY - Indicator / 2, Indicator) });
			Buttons.push_back({ TDockGuidePart::SiteBottom, DockGuideSquare(MidX - Indicator / 2, SiteRect.bottom - Inset - Indicator, Indicator) });
			for (const auto& View : Panes)
			{
				RECT Bounds = View.Bounds;
				MapWindowPoints(Site.GetHandle(), nullptr, reinterpret_cast<POINT*>(&Bounds), 2);
				if (!PtInRect(&Bounds, Screen))
					continue;
				Neighbour = DockGuideNeighbour(View, Source);
				if (Neighbour)
					Center = POINT{ Bounds.left + (Bounds.right - Bounds.left) / 2, Bounds.top + (Bounds.bottom - Bounds.top) / 2 };
			}
			RECT Document = TDockingAccess::State(Site).Document;
			MapWindowPoints(Site.GetHandle(), nullptr, reinterpret_cast<POINT*>(&Document), 2);
			if (DocumentArea && PtInRect(&Document, Screen))
			{
				Neighbour = DocumentArea;
				CenterGuide = false;
				Center = POINT{ Document.left + (Document.right - Document.left) / 2, Document.top + (Document.bottom - Document.top) / 2 };
			}
		}
		else
			Center = POINT{ MidX, MidY };
		if (Center && !Occupied)
		{
			// An empty site offers a single framed center button.
			Buttons.push_back({ TDockGuidePart::PaneCenter, DockGuideSquare(Center->x - Indicator / 2, Center->y - Indicator / 2, Indicator) });
		}
		else if (Center)
		{
			const LONG Size = DockPixels(DockGuideCross, Dpi);
			Cross = DockGuideSquare(Center->x - Size / 2, Center->y - Size / 2, Size);
			const auto AddButton = [&](TDockGuidePart Part, int Left, int Top)
			{
				const RECT Bounds =
					DockGuideSquare(Cross.left + DockPixels(Left, Dpi), Cross.top + DockPixels(Top, Dpi), DockPixels(DockGuideButton, Dpi));
				Buttons.push_back({ Part, Bounds });
			};
			if (CenterGuide)
				AddButton(TDockGuidePart::PaneCenter, 40, 40);
			AddButton(TDockGuidePart::PaneLeft, 4, 40);
			AddButton(TDockGuidePart::PaneTop, 40, 4);
			AddButton(TDockGuidePart::PaneRight, 76, 40);
			AddButton(TDockGuidePart::PaneBottom, 40, 76);
		}
		// Site guides come first, so they win where a small pane's cross overlaps them.
		for (const auto& Button : Buttons)
			if (PtInRect(&Button.Bounds, Screen))
				return DockGuideChoiceOf(Button.Part, Neighbour);
		return std::nullopt;
	}

	// Shows the guides of the last Track: the four site guides in their own
	// windows and the pane cross, or the single center button of an empty site,
	// in another. A window is drawn again only when its look changes and moved
	// only when its position changes.
	void TDockGuides::Present(TNativeSession& Session, HWND Root)
	{
		Create(Session, Root);
		const bool Visible = IsWindowVisible(SiteRoot) != FALSE;
		constexpr std::array<TDockGuidePart, 4> SiteParts{ TDockGuidePart::SiteLeft, TDockGuidePart::SiteTop, TDockGuidePart::SiteRight,
			TDockGuidePart::SiteBottom };
		constexpr std::array<TDockGuideShape, 4> SiteShapes{ TDockGuideShape::Left, TDockGuideShape::Top, TDockGuideShape::Right,
			TDockGuideShape::Bottom };
		for (std::size_t I = 0; I < SiteParts.size(); ++I)
		{
			const auto Button = std::ranges::find(Buttons, SiteParts[I], &TDockGuideButton::Part);
			const RECT* Bounds = Button != Buttons.end() ? &Button->Bounds : nullptr;
			if (Place(SiteLayers[I], Bounds, SiteShapes[I], Visible))
				++Updates;
		}
		if (!IsRectEmpty(&Cross))
		{
			const auto Shape = CenterGuide ? TDockGuideShape::Cross : TDockGuideShape::CrossWithoutCenter;
			if (Place(CrossLayer, &Cross, Shape, Visible))
				++Updates;
			return;
		}
		const auto Center = std::ranges::find(Buttons, TDockGuidePart::PaneCenter, &TDockGuideButton::Part);
		const RECT* Bounds = Center != Buttons.end() ? &Center->Bounds : nullptr;
		if (Place(CrossLayer, Bounds, TDockGuideShape::Center, Visible))
			++Updates;
	}

	void TDockGuides::Withdraw()
	{
		Buttons.clear();
		Cross = {};
		for (auto& Layer : SiteLayers)
			Place(Layer, nullptr, TDockGuideShape::Left, false);
		Place(CrossLayer, nullptr, TDockGuideShape::Cross, false);
	}

	void TDockGuides::Outline(TNativeSession& Session, HWND Root, const RECT* Screen)
	{
		if (Screen && !IsRectEmpty(Screen))
			Create(Session, Root);
		Place(OutlineLayer, Screen, TDockGuideShape::Outline, IsWindowVisible(Root) != FALSE);
	}

	void TDockGuides::Clear()
	{
		Buttons.clear();
		Cross = {};
		for (auto& Layer : SiteLayers)
			DestroyDockGuideLayer(Layer);
		DestroyDockGuideLayer(CrossLayer);
		DestroyDockGuideLayer(OutlineLayer);
	}

	// Creates the windows on first use. The outline is owned by the root of the
	// dragged tool and the guides by the outline, so the guides stay above it; the
	// site guides are created last and lie above the cross.
	void TDockGuides::Create(TNativeSession& Session, HWND Root)
	{
		if (OutlineLayer.Window)
			return;
		const auto& Class = Session.AuxiliaryWindowClass(TDockGuides::WindowProc, TWindowClassKind::DockGuide);
		const auto Make = [&](TDockGuideLayer& Layer, HWND Owner)
		{
			Layer.Window = CreateWindowExW(DockGuideStyle, Class.Name(), L"", WS_POPUP, 0, 0, 0, 0, Owner, nullptr, Class.Module(), &Layer);
			if (!Layer.Window)
				NativeError("Create dock guide window");
		};
		Make(OutlineLayer, Root);
		Make(CrossLayer, OutlineLayer.Window);
		for (auto& Layer : SiteLayers)
			Make(Layer, OutlineLayer.Window);
	}

	// Puts a guide window at Bounds with the given shape, or hides it when Bounds
	// is absent or empty. Returns whether the window was drawn or moved.
	bool TDockGuides::Place(TDockGuideLayer& Layer, const RECT* Bounds, TDockGuideShape Shape, bool Visible)
	{
		const bool Present = Bounds && !IsRectEmpty(Bounds);
		bool Changed = false;
		if (Present)
		{
			const TDockGuideLook Look{ Shape, Bounds->right - Bounds->left, Bounds->bottom - Bounds->top, Dpi.GetValue() };
			if (Look != Layer.Look)
			{
				RenderDockGuide(Layer, Look, { Bounds->left, Bounds->top });
				Changed = true;
			}
			else if (Bounds->left != Layer.Bounds.left || Bounds->top != Layer.Bounds.top)
			{
				if (!SetWindowPos(Layer.Window, nullptr, Bounds->left, Bounds->top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE))
					NativeError("Move dock guide");
				Changed = true;
			}
			Layer.Bounds = *Bounds;
		}
		const bool Show = Present && Visible;
		if (Show != Layer.Shown)
		{
			const UINT Showing = Show ? SWP_SHOWWINDOW : SWP_HIDEWINDOW;
			if (!SetWindowPos(Layer.Window, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | Showing))
				NativeError("Show dock guide");
			Layer.Shown = Show;
		}
		return Changed;
	}

	LRESULT CALLBACK TDockGuides::WindowProc(HWND W, UINT Message, WPARAM Word, LPARAM Data)
	{
		if (Message == WM_NCCREATE)
		{
			auto* Create = reinterpret_cast<CREATESTRUCTW*>(Data);
			SetWindowLongPtrW(W, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(Create->lpCreateParams));
		}
		auto* Layer = reinterpret_cast<TDockGuideLayer*>(GetWindowLongPtrW(W, GWLP_USERDATA));
		if (!Layer)
			return DefWindowProcW(W, Message, Word, Data);
		switch (Message)
		{
			case WM_CLOSE:
				return 0;
			case WM_NCDESTROY:
				Layer->Window = nullptr;
				SetWindowLongPtrW(W, GWLP_USERDATA, 0);
				break;
			case WM_MOUSEACTIVATE:
				return MA_NOACTIVATE;
			case WM_NCHITTEST:
				return HTTRANSPARENT;
			case WM_PRINTCLIENT:
			{
				// Blends the guide's image over the target as the desktop composes it.
				const auto Target = reinterpret_cast<HDC>(Word);
				const auto Source = CreateCompatibleDC(Target);
				const auto Previous = SelectObject(Source, Layer->Image);
				const BLENDFUNCTION Blend{ AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
				GdiAlphaBlend(Target, 0, 0, Layer->Look.Width, Layer->Look.Height, Source, 0, 0, Layer->Look.Width, Layer->Look.Height, Blend);
				SelectObject(Source, Previous);
				DeleteDC(Source);
				return 0;
			}
		}
		return DefWindowProcW(W, Message, Word, Data);
	}
} // namespace Detail
