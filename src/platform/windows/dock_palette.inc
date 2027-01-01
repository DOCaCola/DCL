namespace Detail
{
	// The colors of the managed dock chrome for one color scheme. Another scheme
	// is another instance of this table.
	struct TDockPalette
	{
		struct TCaption
		{
			COLORREF Background;
			COLORREF Text;
			COLORREF Grip;
			COLORREF Button;
		};

		struct TButton
		{
			COLORREF Background;
			COLORREF Border;
			COLORREF Glyph;
		};

		struct TTab
		{
			COLORREF Background;
			COLORREF Text;
		};

		struct TStripTab
		{
			COLORREF Background;
			COLORREF Border;
			COLORREF Text;
		};

		// The drop guides: the indicator frames and the window icons on their buttons.
		struct TTarget
		{
			COLORREF Background;
			COLORREF Border;
			COLORREF ButtonBackground;
			COLORREF ButtonBorder;
			COLORREF GlyphBackground;
			COLORREF GlyphArrow;
			COLORREF GlyphBorder;
		};

		// The colors of menus and toolbars painted flat, by the command bar keys
		// of the theme: the menu bar and its top-level item under the pointer;
		// dropdowns at rest, under the pointer and disabled; toolbars, and their
		// buttons checked, checked under the pointer and held down.
		struct TCommandBar
		{
			struct TMenuDefault
			{
				COLORREF Text;
			};

			struct TMenuTopLevelHeaderHovered
			{
				COLORREF Background;

				COLORREF Text;
			};

			struct TMenuPopupDefault
			{
				COLORREF Arrow;
				COLORREF BackgroundTop;
				COLORREF BackgroundBottom;
				COLORREF Border;
				COLORREF Checkmark;
				COLORREF CheckmarkBackground;
				COLORREF IconBackground;
			};

			struct TMenuPopupHovered
			{
				COLORREF Arrow;
				COLORREF Checkmark;
				COLORREF CheckmarkBackground;
				COLORREF ItemBackground;
			};

			struct TMenuPopupDisabled
			{
				COLORREF Text;
			};

			struct TToolbarDefault
			{
				COLORREF Background;
				COLORREF Border;
				COLORREF Grip;
				COLORREF OverflowButtonBackground;
				COLORREF Separator;
				COLORREF SeparatorAccent;
			};

			struct TToolbarButtonChecked
			{
				COLORREF Background;
				COLORREF Border;
			};

			struct TToolbarButtonCheckedHovered
			{
				COLORREF Border;
			};

			struct TToolbarButtonPressed
			{
				COLORREF Background;
				COLORREF Border;
			};

			TMenuDefault MenuDefault;
			TMenuTopLevelHeaderHovered MenuTopLevelHeaderHovered;
			TMenuPopupDefault MenuPopupDefault;
			TMenuPopupHovered MenuPopupHovered;
			TMenuPopupDisabled MenuPopupDisabled;
			TToolbarDefault ToolbarDefault;
			TToolbarButtonChecked ToolbarButtonChecked;
			TToolbarButtonCheckedHovered ToolbarButtonCheckedHovered;
			TToolbarButtonPressed ToolbarButtonPressed;
		};

		// A search field in a docked tool.
		struct TSearchField
		{
			COLORREF Background;
			COLORREF Border;
			COLORREF Text;
			COLORREF Hint;
		};

		// The site behind its panes, the sizer gaps and the tab strips.
		COLORREF Background;
		// Pane captions while the focus is inside one of the pane's tools, and otherwise.
		TCaption CaptionActive;
		TCaption CaptionInactive;
		TButton ButtonActiveHovered;
		TButton ButtonInactiveHovered;
		TButton ButtonPressed;
		// Tool tabs: the selected tab in the active pane and in other panes, the
		// text of unselected tabs, and an unselected tab under the pointer.
		TTab TabSelectedActive;
		TTab TabSelectedInactive;
		COLORREF TabUnselectedText;
		TTab TabUnselectedHovered;
		// The frame around each pane: beside its caption and tool, under a tool
		// without tabs, and above unselected tabs and around the selected one.
		COLORREF PaneBorder;
		TStripTab StripDefault;
		TStripTab StripHovered;
		TTarget Target;
		// The translucent rectangle a dock drag would give the tool.
		COLORREF Outline;
		// Search fields in docked tools: the field without focus, under the
		// pointer, with the focus and disabled; the button under the pointer and
		// held down; the search and clear glyphs without and with the focus, and
		// the disabled glyph.
		TSearchField SearchUnfocused;
		TSearchField SearchHovered;
		TSearchField SearchFocused;
		TSearchField SearchDisabled;
		TButton SearchButtonHovered;
		TButton SearchButtonPressed;
		COLORREF SearchGlyph;
		COLORREF ClearGlyph;
		COLORREF SearchGlyphFocused;
		COLORREF ClearGlyphFocused;
		COLORREF SearchGlyphDisabled;
		TCommandBar CommandBar;
	};

	// The Visual Studio 2015 Light colors, taken from the theme's environment
	// keys for the dock chrome and command bars and from its search control keys
	// for search fields.
	constexpr TDockPalette DockLightPalette{ .Background = RGB(0xEE, 0xEE, 0xF2),
		.CaptionActive = { .Background = RGB(0x00, 0x7A, 0xCC),
			.Text = RGB(0xFF, 0xFF, 0xFF),
			.Grip = RGB(0x59, 0xA8, 0xDE),
			.Button = RGB(0xFF, 0xFF, 0xFF) },
		.CaptionInactive = { .Background = RGB(0xEE, 0xEE, 0xF2),
			.Text = RGB(0x44, 0x44, 0x44),
			.Grip = RGB(0x99, 0x99, 0x99),
			.Button = RGB(0x1E, 0x1E, 0x1E) },
		.ButtonActiveHovered = { .Background = RGB(0x52, 0xB0, 0xEF), .Border = RGB(0x52, 0xB0, 0xEF), .Glyph = RGB(0xFF, 0xFF, 0xFF) },
		.ButtonInactiveHovered = { .Background = RGB(0xF7, 0xF7, 0xF9), .Border = RGB(0xF7, 0xF7, 0xF9), .Glyph = RGB(0x71, 0x71, 0x71) },
		.ButtonPressed = { .Background = RGB(0x0E, 0x61, 0x98), .Border = RGB(0x0E, 0x61, 0x98), .Glyph = RGB(0xFF, 0xFF, 0xFF) },
		.TabSelectedActive = { .Background = RGB(0xF5, 0xF5, 0xF5), .Text = RGB(0x0E, 0x70, 0xC0) },
		.TabSelectedInactive = { .Background = RGB(0xF5, 0xF5, 0xF5), .Text = RGB(0x0E, 0x70, 0xC0) },
		.TabUnselectedText = RGB(0x44, 0x44, 0x44),
		.TabUnselectedHovered = { .Background = RGB(0xC9, 0xDE, 0xF5), .Text = RGB(0x1E, 0x1E, 0x1E) },
		.PaneBorder = RGB(0xCC, 0xCE, 0xDB),
		.StripDefault = { .Background = RGB(0xEE, 0xEE, 0xF2), .Border = RGB(0xCC, 0xCE, 0xDB), .Text = RGB(0x44, 0x44, 0x44) },
		.StripHovered = { .Background = RGB(0xEE, 0xEE, 0xF2), .Border = RGB(0x00, 0x7A, 0xCC), .Text = RGB(0x0E, 0x70, 0xC0) },
		.Target = { .Background = RGB(0xE7, 0xE8, 0xEC),
			.Border = RGB(0xCC, 0xCE, 0xDB),
			.ButtonBackground = RGB(0xF5, 0xF5, 0xF5),
			.ButtonBorder = RGB(0xF5, 0xF5, 0xF5),
			.GlyphBackground = RGB(0xF5, 0xF5, 0xF5),
			.GlyphArrow = RGB(0x1E, 0x1E, 0x1E),
			.GlyphBorder = RGB(0x00, 0x7A, 0xCC) },
		.Outline = RGB(0x5B, 0xAD, 0xFF),
		.SearchUnfocused = { .Background = RGB(0xFF, 0xFF, 0xFF),
			.Border = RGB(0xCC, 0xCE, 0xDB),
			.Text = RGB(0x1E, 0x1E, 0x1E),
			.Hint = RGB(0x71, 0x71, 0x71) },
		.SearchHovered = { .Background = RGB(0xFF, 0xFF, 0xFF),
			.Border = RGB(0x00, 0x7A, 0xCC),
			.Text = RGB(0x1E, 0x1E, 0x1E),
			.Hint = RGB(0x1E, 0x1E, 0x1E) },
		.SearchFocused = { .Background = RGB(0xFF, 0xFF, 0xFF),
			.Border = RGB(0x00, 0x7A, 0xCC),
			.Text = RGB(0x1E, 0x1E, 0x1E),
			.Hint = RGB(0x71, 0x71, 0x71) },
		.SearchDisabled = { .Background = RGB(0xEE, 0xEE, 0xF2),
			.Border = RGB(0xCC, 0xCE, 0xDB),
			.Text = RGB(0xA2, 0xA4, 0xA5),
			.Hint = RGB(0xA2, 0xA4, 0xA5) },
		.SearchButtonHovered = { .Background = RGB(0xC9, 0xDE, 0xF5), .Border = RGB(0x00, 0x7A, 0xCC), .Glyph = RGB(0x1E, 0x1E, 0x1E) },
		.SearchButtonPressed = { .Background = RGB(0x00, 0x7A, 0xCC), .Border = RGB(0x00, 0x7A, 0xCC), .Glyph = RGB(0xFF, 0xFF, 0xFF) },
		.SearchGlyph = RGB(0x71, 0x71, 0x71),
		.ClearGlyph = RGB(0x0E, 0x70, 0xC0),
		.SearchGlyphFocused = RGB(0x71, 0x71, 0x71),
		.ClearGlyphFocused = RGB(0x0E, 0x70, 0xC0),
		.SearchGlyphDisabled = RGB(0xA2, 0xA4, 0xA5),
		.CommandBar = { .MenuDefault = { .Text = RGB(0x1E, 0x1E, 0x1E) },
			.MenuTopLevelHeaderHovered = { .Background = RGB(0xC9, 0xDE, 0xF5), .Text = RGB(0x1E, 0x1E, 0x1E) },
			.MenuPopupDefault = { .Arrow = RGB(0x71, 0x71, 0x71),
				.BackgroundTop = RGB(0xF6, 0xF6, 0xF6),
				.BackgroundBottom = RGB(0xF6, 0xF6, 0xF6),
				.Border = RGB(0xCC, 0xCE, 0xDB),
				.Checkmark = RGB(0x71, 0x71, 0x71),
				.CheckmarkBackground = RGB(0xEE, 0xEE, 0xF2),
				.IconBackground = RGB(0xF6, 0xF6, 0xF6) },
			.MenuPopupHovered = { .Arrow = RGB(0x00, 0x7A, 0xCC),
				.Checkmark = RGB(0x1E, 0x1E, 0x1E),
				.CheckmarkBackground = RGB(0xC9, 0xDE, 0xF5),
				.ItemBackground = RGB(0xC9, 0xDE, 0xF5) },
			.MenuPopupDisabled = { .Text = RGB(0xA2, 0xA4, 0xA5) },
			.ToolbarDefault = { .Background = RGB(0xEE, 0xEE, 0xF2),
				.Border = RGB(0xEE, 0xEE, 0xF2),
				.Grip = RGB(0x99, 0x99, 0x99),
				.OverflowButtonBackground = RGB(0xEE, 0xEE, 0xF2),
				.Separator = RGB(0xCC, 0xCE, 0xDB),
				.SeparatorAccent = RGB(0xF5, 0xF5, 0xF5) },
			.ToolbarButtonChecked = { .Background = RGB(0xEE, 0xEE, 0xF2), .Border = RGB(0x33, 0x99, 0xFF) },
			.ToolbarButtonCheckedHovered = { .Border = RGB(0x33, 0x99, 0xFF) },
			.ToolbarButtonPressed = { .Background = RGB(0x00, 0x7A, 0xCC), .Border = RGB(0xEE, 0xEE, 0xF2) } } };
	constexpr TDockPalette DockDarkPalette{ .Background = RGB(0x2D, 0x2D, 0x30),
		.CaptionActive = { .Background = RGB(0x00, 0x7A, 0xCC),
			.Text = RGB(0xFF, 0xFF, 0xFF),
			.Grip = RGB(0x59, 0xA8, 0xDE),
			.Button = RGB(0xFF, 0xFF, 0xFF) },
		.CaptionInactive = { .Background = RGB(0x2D, 0x2D, 0x30),
			.Text = RGB(0xD0, 0xD0, 0xD0),
			.Grip = RGB(0x46, 0x46, 0x4A),
			.Button = RGB(0xF1, 0xF1, 0xF1) },
		.ButtonActiveHovered = { .Background = RGB(0x52, 0xB0, 0xEF), .Border = RGB(0x52, 0xB0, 0xEF), .Glyph = RGB(0xFF, 0xFF, 0xFF) },
		.ButtonInactiveHovered = { .Background = RGB(0x39, 0x39, 0x39), .Border = RGB(0x39, 0x39, 0x39), .Glyph = RGB(0xF1, 0xF1, 0xF1) },
		.ButtonPressed = { .Background = RGB(0x0E, 0x61, 0x98), .Border = RGB(0x0E, 0x61, 0x98), .Glyph = RGB(0xFF, 0xFF, 0xFF) },
		.TabSelectedActive = { .Background = RGB(0x25, 0x25, 0x26), .Text = RGB(0x00, 0x97, 0xFB) },
		.TabSelectedInactive = { .Background = RGB(0x25, 0x25, 0x26), .Text = RGB(0x00, 0x97, 0xFB) },
		.TabUnselectedText = RGB(0xD0, 0xD0, 0xD0),
		.TabUnselectedHovered = { .Background = RGB(0x3E, 0x3E, 0x40), .Text = RGB(0x55, 0xAA, 0xFF) },
		.PaneBorder = RGB(0x3F, 0x3F, 0x46),
		.StripDefault = { .Background = RGB(0x2D, 0x2D, 0x30), .Border = RGB(0x3F, 0x3F, 0x46), .Text = RGB(0xD0, 0xD0, 0xD0) },
		.StripHovered = { .Background = RGB(0x2D, 0x2D, 0x30), .Border = RGB(0x00, 0x7A, 0xCC), .Text = RGB(0x00, 0x97, 0xFB) },
		.Target = { .Background = RGB(0x1B, 0x1B, 0x1C),
			.Border = RGB(0x33, 0x33, 0x37),
			.ButtonBackground = RGB(0x25, 0x25, 0x26),
			.ButtonBorder = RGB(0x25, 0x25, 0x26),
			.GlyphBackground = RGB(0x25, 0x25, 0x26),
			.GlyphArrow = RGB(0xF1, 0xF1, 0xF1),
			.GlyphBorder = RGB(0x00, 0x7A, 0xCC) },
		.Outline = RGB(0x5B, 0xAD, 0xFF),
		.SearchUnfocused = { .Background = RGB(0x33, 0x33, 0x37),
			.Border = RGB(0x3F, 0x3F, 0x46),
			.Text = RGB(0xD0, 0xD2, 0xD3),
			.Hint = RGB(0x99, 0x99, 0x99) },
		.SearchHovered = { .Background = RGB(0x3F, 0x3F, 0x46),
			.Border = RGB(0x00, 0x7A, 0xCC),
			.Text = RGB(0xF1, 0xF1, 0xF1),
			.Hint = RGB(0xF1, 0xF1, 0xF1) },
		.SearchFocused = { .Background = RGB(0x3F, 0x3F, 0x46),
			.Border = RGB(0x00, 0x7A, 0xCC),
			.Text = RGB(0xF1, 0xF1, 0xF1),
			.Hint = RGB(0x99, 0x99, 0x99) },
		.SearchDisabled = { .Background = RGB(0x2D, 0x2D, 0x30),
			.Border = RGB(0x43, 0x43, 0x46),
			.Text = RGB(0x65, 0x65, 0x65),
			.Hint = RGB(0x65, 0x65, 0x65) },
		.SearchButtonHovered = { .Background = RGB(0x2D, 0x2D, 0x30), .Border = RGB(0x00, 0x7A, 0xCC), .Glyph = RGB(0x00, 0x7A, 0xCC) },
		.SearchButtonPressed = { .Background = RGB(0x00, 0x7A, 0xCC), .Border = RGB(0x00, 0x7A, 0xCC), .Glyph = RGB(0xFF, 0xFF, 0xFF) },
		.SearchGlyph = RGB(0xF1, 0xF1, 0xF1),
		.ClearGlyph = RGB(0x00, 0x97, 0xFB),
		.SearchGlyphFocused = RGB(0xF1, 0xF1, 0xF1),
		.ClearGlyphFocused = RGB(0x00, 0x97, 0xFB),
		.SearchGlyphDisabled = RGB(0x65, 0x65, 0x65),
		.CommandBar = { .MenuDefault = { .Text = RGB(0xF1, 0xF1, 0xF1) },
			.MenuTopLevelHeaderHovered = { .Background = RGB(0x3E, 0x3E, 0x40), .Text = RGB(0xF1, 0xF1, 0xF1) },
			.MenuPopupDefault = { .Arrow = RGB(0x99, 0x99, 0x99),
				.BackgroundTop = RGB(0x1B, 0x1B, 0x1C),
				.BackgroundBottom = RGB(0x1B, 0x1B, 0x1C),
				.Border = RGB(0x33, 0x33, 0x37),
				.Checkmark = RGB(0x99, 0x99, 0x99),
				.CheckmarkBackground = RGB(0x2D, 0x2D, 0x30),
				.IconBackground = RGB(0x1B, 0x1B, 0x1C) },
			.MenuPopupHovered = { .Arrow = RGB(0x00, 0x7A, 0xCC),
				.Checkmark = RGB(0xF1, 0xF1, 0xF1),
				.CheckmarkBackground = RGB(0x3E, 0x3E, 0x40),
				.ItemBackground = RGB(0x33, 0x33, 0x34) },
			.MenuPopupDisabled = { .Text = RGB(0x65, 0x65, 0x65) },
			.ToolbarDefault = { .Background = RGB(0x2D, 0x2D, 0x30),
				.Border = RGB(0x2D, 0x2D, 0x30),
				.Grip = RGB(0x99, 0x99, 0x99),
				.OverflowButtonBackground = RGB(0x2D, 0x2D, 0x30),
				.Separator = RGB(0x22, 0x22, 0x22),
				.SeparatorAccent = RGB(0x46, 0x46, 0x4A) },
			.ToolbarButtonChecked = { .Background = RGB(0x2D, 0x2D, 0x30), .Border = RGB(0x33, 0x99, 0xFF) },
			.ToolbarButtonCheckedHovered = { .Border = RGB(0x33, 0x99, 0xFF) },
			.ToolbarButtonPressed = { .Background = RGB(0x00, 0x7A, 0xCC), .Border = RGB(0x2D, 0x2D, 0x30) } } };

	const TDockPalette& DockPalette()
	{
		return DarkModeEnabled() ? DockDarkPalette : DockLightPalette;
	}

	using TDockBitmap = std::unique_ptr<std::remove_pointer_t<HBITMAP>, decltype(&DeleteObject)>;
	using TDockDc = std::unique_ptr<std::remove_pointer_t<HDC>, decltype(&DeleteDC)>;

	void DockFill(HDC Dc, const RECT& Area, COLORREF Color)
	{
		SetDCBrushColor(Dc, Color);
		FillRect(Dc, &Area, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
	}

	TBarDrawingStyle BarDrawingStyle(const TPropertyValue& Value)
	{
		const auto Style = std::get<std::int64_t>(Value);
		if (Style < 0 || Style > static_cast<std::int64_t>(TBarDrawingStyle::Flat))
			throw std::out_of_range("Unknown bar drawing style.");
		return static_cast<TBarDrawingStyle>(Style);
	}

	LONG DockPixels(int Value, TDpi Dpi)
	{
		return LogicalToPixels(TLogicalSize{ Value, 0 }, Dpi).Width;
	}

	// Draws a glyph with each of its 96-based pixels scaled to the DPI.
	void PaintDockGlyph(HDC Dc, RECT Button, std::span<const std::string_view> Glyph, COLORREF Color, TDpi Dpi)
	{
		for (int Y = 0; Y < static_cast<int>(Glyph.size()); ++Y)
		{
			for (int X = 0; X < static_cast<int>(Glyph[Y].size()); ++X)
			{
				if (Glyph[Y][X] != '#')
					continue;
				const RECT Pixel{ Button.left + DockPixels(X, Dpi), Button.top + DockPixels(Y, Dpi), Button.left + DockPixels(X + 1, Dpi),
					Button.top + DockPixels(Y + 1, Dpi) };
				DockFill(Dc, Pixel, Color);
			}
		}
	}

	// Draws a glyph centered in Area.
	void PaintCenteredGlyph(HDC Dc, const RECT& Area, std::span<const std::string_view> Glyph, COLORREF Color, TDpi Dpi)
	{
		const LONG Width = DockPixels(static_cast<int>(Glyph.front().size()), Dpi);
		const LONG Height = DockPixels(static_cast<int>(Glyph.size()), Dpi);
		const RECT Origin{ (Area.left + Area.right - Width) / 2, (Area.top + Area.bottom - Height) / 2, 0, 0 };
		PaintDockGlyph(Dc, Origin, Glyph, Color, Dpi);
	}
	enum class TGripDirection
	{
		Horizontal,
		Vertical
	};

	// Three dotted lines along the grip with one dot in every four pixels; the
	// middle line is inset at both ends, which staggers its dots against the
	// outer lines.
	void PaintDottedGrip(HDC Dc, RECT Grip, COLORREF Color, TDpi Dpi, TGripDirection Direction)
	{
		const LONG Dot = DockPixels(1, Dpi);
		const LONG Pitch = DockPixels(4, Dpi);
		const LONG Spacing = DockPixels(2, Dpi);
		const bool Vertical = Direction == TGripDirection::Vertical;
		const LONG Start = Vertical ? Grip.top : Grip.left;
		const LONG End = Vertical ? Grip.bottom : Grip.right;
		const LONG Middle = Vertical ? Grip.left + (Grip.right - Grip.left) / 2 : Grip.top + (Grip.bottom - Grip.top) / 2;
		for (const LONG Offset : { -Spacing, 0L, Spacing })
		{
			const LONG Inset = Offset == 0 ? Spacing : 0;
			const LONG Across = Middle + Offset;
			for (LONG Along = Start + Inset; Along + Dot <= End - Inset; Along += Pitch)
			{
				const RECT Point = Vertical ? RECT{ Across, Along, Across + Dot, Along + Dot } : RECT{ Along, Across, Along + Dot, Across + Dot };
				DockFill(Dc, Point, Color);
			}
		}
	}

	// The grip of a flat toolbar band: dots in three columns four pixels apart
	// along the band, the middle column half a step lower than the outer ones.
	void PaintToolbarGrip(HDC Dc, const RECT& Grip, COLORREF Color, TDpi Dpi)
	{
		const LONG Dot = DockPixels(1, Dpi);
		const LONG Step = DockPixels(4, Dpi);
		const LONG Offset = DockPixels(2, Dpi);
		const LONG Padding = DockPixels(4, Dpi);
		LONG Count = (Grip.bottom - Grip.top - 2 * Padding) / Step;
		if (Count <= 0)
			return;
		++Count;
		const LONG Middle = Grip.left + (Grip.right - Grip.left) / 2;
		const LONG Top = Grip.top + Padding + Dot;
		const auto Column = [&](LONG Left, LONG First, LONG Dots)
		{
			for (LONG Index = 0; Index < Dots; ++Index)
			{
				const LONG Y = First + Index * Step;
				DockFill(Dc, RECT{ Left, Y, Left + Dot, Y + Dot }, Color);
			}
		};
		Column(Middle, Top, Count - 1);
		Column(Middle - Offset, Top - Offset, Count);
		Column(Middle + Offset, Top - Offset, Count);
	}

	// Fills a polygon in one color without an outline.
	void FillDockPolygon(HDC Dc, std::span<const POINT> Points, COLORREF Color)
	{
		SetDCBrushColor(Dc, Color);
		const auto Brush = SelectObject(Dc, GetStockObject(DC_BRUSH));
		const auto Pen = SelectObject(Dc, GetStockObject(NULL_PEN));
		Polygon(Dc, Points.data(), static_cast<int>(Points.size()));
		SelectObject(Dc, Pen);
		SelectObject(Dc, Brush);
	}

	// A selection rectangle of a flat menu or toolbar: Area filled with the face
	// and framed by a line that runs along its left and top edges and one pixel
	// beyond its right and bottom edges.
	void PaintSelection(HDC Dc, const RECT& Area, COLORREF Face, COLORREF Border)
	{
		DockFill(Dc, Area, Face);
		const RECT Frame{ Area.left, Area.top, Area.right + 1, Area.bottom + 1 };
		SetDCBrushColor(Dc, Border);
		FrameRect(Dc, &Frame, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
	}

	// Draws a list image the way disabled command images look: gray at half
	// its luminance lightened by 38 percent, at 70 percent of its opacity. The
	// image is drawn once over black and once over white, which gives its
	// coverage for masked and alpha images alike.
	std::uint32_t DisabledImagePixel(
		double Red, double Green, double Blue, std::uint32_t Alpha, TBitmapAlphaMode AlphaMode = TBitmapAlphaMode::Premultiplied)
	{
		const double Gray = std::min(255.0, 0.2125 * Red + 0.2577 * Green + 0.0361 * Blue + 0.38 * 255.0);
		const std::uint32_t Faded = Alpha * 7 / 10;
		const auto Value = static_cast<std::uint32_t>((AlphaMode == TBitmapAlphaMode::Straight ? Gray : Gray * Faded / 255.0) + 0.5);
		return Faded << 24 | Value << 16 | Value << 8 | Value;
	}

	void DrawDisabledImage(HDC Dc, HIMAGELIST Images, int Index, int X, int Y)
	{
		int Width = 0;
		int Height = 0;
		ImageList_GetIconSize(Images, &Width, &Height);
		BITMAPINFO Info{};
		Info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
		Info.bmiHeader.biWidth = Width;
		Info.bmiHeader.biHeight = -Height;
		Info.bmiHeader.biPlanes = 1;
		Info.bmiHeader.biBitCount = 32;
		Info.bmiHeader.biCompression = BI_RGB;
		const TDockDc Memory(CreateCompatibleDC(Dc), &DeleteDC);
		if (!Memory)
			NativeError("Disabled image surface");
		const auto Render = [&](COLORREF Background, std::uint32_t*& Pixels)
		{
			void* Bits = nullptr;
			TDockBitmap Bitmap(CreateDIBSection(nullptr, &Info, DIB_RGB_COLORS, &Bits, nullptr, 0), &DeleteObject);
			if (!Bitmap)
				NativeError("Disabled image");
			const auto Previous = SelectObject(Memory.get(), Bitmap.get());
			DockFill(Memory.get(), RECT{ 0, 0, Width, Height }, Background);
			ImageList_Draw(Images, Index, Memory.get(), 0, 0, ILD_TRANSPARENT);
			GdiFlush();
			SelectObject(Memory.get(), Previous);
			Pixels = static_cast<std::uint32_t*>(Bits);
			return Bitmap;
		};
		std::uint32_t* OverBlack = nullptr;
		std::uint32_t* OverWhite = nullptr;
		const auto Black = Render(RGB(0, 0, 0), OverBlack);
		const auto White = Render(RGB(255, 255, 255), OverWhite);
		const std::size_t Count = static_cast<std::size_t>(Width) * Height;
		for (std::size_t Pixel = 0; Pixel < Count; ++Pixel)
		{
			const std::uint32_t Dark = OverBlack[Pixel];
			const std::uint32_t Light = OverWhite[Pixel];
			const std::uint32_t Alpha = 255 - std::min<std::uint32_t>(255, ((Light >> 8) & 255) - ((Dark >> 8) & 255));
			if (!Alpha)
			{
				OverBlack[Pixel] = 0;
				continue;
			}
			const double Red = ((Dark >> 16) & 255) * 255.0 / Alpha;
			const double Green = ((Dark >> 8) & 255) * 255.0 / Alpha;
			const double Blue = (Dark & 255) * 255.0 / Alpha;
			OverBlack[Pixel] = DisabledImagePixel(Red, Green, Blue, Alpha);
		}
		const auto Previous = SelectObject(Memory.get(), Black.get());
		const BLENDFUNCTION Blend{ AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
		GdiAlphaBlend(Dc, X, Y, Width, Height, Memory.get(), 0, 0, Width, Height, Blend);
		SelectObject(Memory.get(), Previous);
	}
} // namespace Detail
