// The search box draws its button in the nonclient area of its edit window,
// right of the text. Outside docked tools the border comes from the theme;
// inside a docked tool the field, its border and the button are flat and use
// the tool-window colors.
namespace Detail
{
	namespace
	{
		enum class TSearchGlyph
		{
			Search,
			Voice,
			Clear
		};

		// The window, the client area and the button, all in window coordinates.
		struct TSearchParts
		{
			RECT Window;
			RECT Client;
			RECT Button;
		};

		TSearchParts SearchParts(HWND Editor)
		{
			RECT Screen{};
			GetWindowRect(Editor, &Screen);
			RECT Client{};
			GetClientRect(Editor, &Client);
			POINT Origin{ 0, 0 };
			ClientToScreen(Editor, &Origin);
			OffsetRect(&Client, Origin.x - Screen.left, Origin.y - Screen.top);
			const RECT Window{ 0, 0, Screen.right - Screen.left, Screen.bottom - Screen.top };
			const RECT Button{ Client.right, Client.top, Window.right - Client.left, Client.bottom };
			return { Window, Client, Button };
		}

		bool OverSearchButton(HWND Editor, POINT Screen)
		{
			RECT Bounds{};
			GetWindowRect(Editor, &Bounds);
			const auto Parts = SearchParts(Editor);
			const POINT Point{ Screen.x - Bounds.left, Screen.y - Bounds.top };
			return !IsRectEmpty(&Parts.Button) && PtInRect(&Parts.Button, Point);
		}

		// The Search, Microphone or Cancel symbol of the icon font, 12 pixels at
		// 96 DPI, centred in the button with grayscale antialiasing.
		void PaintSearchGlyph(HDC Dc, RECT Button, TSearchGlyph Glyph, COLORREF Color, TDpi Dpi)
		{
			wchar_t Symbol = L'\xE721';
			if (Glyph == TSearchGlyph::Clear)
				Symbol = L'\xE711';
			else if (Glyph == TSearchGlyph::Voice)
				Symbol = L'\xE720';
			DrawSymbolGlyph(Dc, Button, Symbol, DockPixels(12, Dpi), Color);
		}

		TSearchGlyph SearchGlyphOf(const TSearchBox& Box, HWND Editor)
		{
			if (Box.GetClearButton() && !Box.GetReadOnly() && GetWindowTextLengthW(Editor) > 0)
				return TSearchGlyph::Clear;
			return Box.GetSearchIndicator() == TSearchBoxIndicator::Text ? TSearchGlyph::Search : TSearchGlyph::Voice;
		}

		bool SearchEnabled(HWND Editor)
		{
			return IsWindowEnabled(GetParent(Editor)) != FALSE;
		}

		const TDockPalette::TSearchField& SearchFieldColors(HWND Editor, bool Hot)
		{
			const auto& Palette = DockPalette();
			if (!SearchEnabled(Editor))
				return Palette.SearchDisabled;
			if (GetFocus() == Editor)
				return Palette.SearchFocused;
			if (Hot)
				return Palette.SearchHovered;
			return Palette.SearchUnfocused;
		}

		// The themed field keeps the edit's own border; the button gets the field's
		// background and a toolbar button face while the pointer is over it. The
		// glyph uses the field's text color.
		void PaintThemedSearchButton(const TSearchBox& Box, HWND Editor, HDC Dc, RECT Button, bool Hot, bool Pressed)
		{
			const bool Static = Box.GetReadOnly() || !SearchEnabled(Editor);
			const auto Brush = reinterpret_cast<HBRUSH>(SendMessageW(
				GetParent(Editor), Static ? WM_CTLCOLORSTATIC : WM_CTLCOLOREDIT, reinterpret_cast<WPARAM>(Dc), reinterpret_cast<LPARAM>(Editor)));
			FillRect(Dc, &Button, Brush);
			const COLORREF Ink = SearchEnabled(Editor) ? GetTextColor(Dc) : ::Dcl::SystemColor(COLOR_GRAYTEXT);
			if (Hot)
			{
				if (const auto Theme = ::Dcl::Detail::OpenColorTheme(Editor, L"TOOLBAR"))
				{
					DrawThemeBackground(Theme, Dc, TP_BUTTON, Pressed ? TS_PRESSED : TS_HOT, &Button, nullptr);
					CloseThemeData(Theme);
				}
				else
				{
					DrawEdge(Dc, &Button, Pressed ? BDR_SUNKENOUTER : BDR_RAISEDINNER, BF_RECT);
				}
			}
			PaintSearchGlyph(Dc, Button, SearchGlyphOf(Box, Editor), Ink, TDpi(GetDpiForWindow(Editor)));
		}

		void PaintToolSearchButton(const TSearchBox& Box, HWND Editor, HDC Dc, RECT Button, bool Hot, bool Pressed)
		{
			const auto& Palette = DockPalette();
			const auto Glyph = SearchGlyphOf(Box, Editor);
			COLORREF Ink = Glyph == TSearchGlyph::Clear ? Palette.ClearGlyph : Palette.SearchGlyph;
			if (GetFocus() == Editor)
				Ink = Glyph == TSearchGlyph::Clear ? Palette.ClearGlyphFocused : Palette.SearchGlyphFocused;
			if (!SearchEnabled(Editor))
			{
				Ink = Palette.SearchGlyphDisabled;
			}
			else if (Hot)
			{
				const auto& Look = Pressed ? Palette.SearchButtonPressed : Palette.SearchButtonHovered;
				DockFill(Dc, Button, Look.Background);
				SetDCBrushColor(Dc, Look.Border);
				FrameRect(Dc, &Button, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
				Ink = Look.Glyph;
			}
			PaintSearchGlyph(Dc, Button, Glyph, Ink, TDpi(GetDpiForWindow(Editor)));
		}

		// The tool-window field draws its hint itself, in the hint color of its state.
		void PaintSearchHint(const TSearchBox& Box, HWND Editor, HDC Dc, const TDockPalette::TSearchField& Field)
		{
			RECT Client{};
			GetClientRect(Editor, &Client);
			DockFill(Dc, Client, Field.Background);
			RECT Text{};
			SendMessageW(Editor, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&Text));
			const TNativeDcState Saved(Dc);
			SelectObject(Dc, reinterpret_cast<HFONT>(SendMessageW(Editor, WM_GETFONT, 0, 0)));
			SetTextColor(Dc, Field.Hint);
			SetBkMode(Dc, TRANSPARENT);
			const auto Hint = Box.GetTextHint();
			DrawTextW(Dc, Hint.data(), static_cast<int>(Hint.size()), &Text, DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
		}

		void TrackSearchLeave(HWND Editor, DWORD Flags)
		{
			TRACKMOUSEEVENT Track{ sizeof(Track), Flags, Editor, 0 };
			TrackMouseEvent(&Track);
		}
	} // namespace

	RECT TEditAccess::SearchButtonBounds(const TSearchBox& Box)
	{
		const HWND Editor = Box.Parts_->Editor;
		if (!Editor)
			return {};
		RECT Window{};
		GetWindowRect(Editor, &Window);
		auto Bounds = SearchParts(Editor).Button;
		OffsetRect(&Bounds, Window.left, Window.top);
		return Bounds;
	}

	std::wstring TEditAccess::SearchButtonName(const TSearchBox& Box)
	{
		switch (SearchGlyphOf(Box, Box.Parts_->Editor))
		{
			case TSearchGlyph::Clear:
				return ButtonResourceText(28312);
			case TSearchGlyph::Voice:
				return ButtonResourceText(28313);
			default:
				return ButtonResourceText(28311);
		}
	}

	void TEditAccess::ActivateSearchButton(TSearchBox& Box)
	{
		const HWND Editor = Box.Parts_->Editor;
		if (SearchGlyphOf(Box, Editor) != TSearchGlyph::Clear)
		{
			Box.InvokeSearch();
			return;
		}
		const TComponentRef<TSearchBox> Self(Box);
		TFormAccess::Focus(Box, Editor);
		if (Self)
			Box.SetText(L"");
	}

	void TEditAccess::UpdateSearchButton(TSearchBox& Box)
	{
		auto& P = *Box.Parts_;
		if (!P.Editor)
			return;
		const bool Clear = SearchGlyphOf(Box, P.Editor) == TSearchGlyph::Clear;
		if (std::exchange(P.ClearGlyph, Clear) == Clear)
			return;
		RedrawSearch(P.Editor);
		Box.RefreshHint();
		TNativeAccessibilityAccess::SourceChanged(Box, TAccessibleChangeKind::Properties);
	}

	bool TEditAccess::ToolLook(const TCustomEditBox& C)
	{
		for (const TControl* Control = &C; Control; Control = Control->GetParent())
		{
			const auto* Site = Control->GetHostDockSite();
			if (Site && TDockProjection::Get(*Site)->Managed(*Site))
				return true;
		}
		return false;
	}

	void TEditAccess::RedrawSearch(HWND Editor)
	{
		RedrawWindow(Editor, nullptr, nullptr, RDW_INVALIDATE | RDW_FRAME | RDW_ERASE);
	}

	bool HasDockedSearchFrame(HWND Window)
	{
		DWORD_PTR Data{};
		if (!GetWindowSubclass(Window, TEditAccess::ChildProc, 1, &Data))
			return false;
		const auto& Box = *reinterpret_cast<const TCustomEditBox*>(Data);
		return Box.GetClassIdentity().IsA(TSearchBox::StaticIdentity()) && TEditAccess::ToolLook(Box);
	}

	// Draws the nonclient area into a window device context.
	void TEditAccess::PaintSearchFrame(TSearchBox& Box, HWND Editor, HDC Dc)
	{
		const auto& P = *Box.Parts_;
		const auto Parts = SearchParts(Editor);
		if (!ToolLook(Box))
		{
			PaintThemedSearchButton(Box, Editor, Dc, Parts.Button, P.ButtonHot, P.ButtonPressed);
			return;
		}
		const auto& Field = SearchFieldColors(Editor, P.FieldHot);
		const TNativeDcState Saved(Dc);
		ExcludeClipRect(Dc, Parts.Client.left, Parts.Client.top, Parts.Client.right, Parts.Client.bottom);
		DockFill(Dc, Parts.Window, Field.Background);
		SetDCBrushColor(Dc, Field.Border);
		FrameRect(Dc, &Parts.Window, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
		if (!IsRectEmpty(&Parts.Button))
			PaintToolSearchButton(Box, Editor, Dc, Parts.Button, P.ButtonHot, P.ButtonPressed);
	}

	// The text and background colors of a tool-window field.
	bool TEditAccess::SearchColors(TSearchBox& Box, HDC Dc, LRESULT& Result)
	{
		if (!ToolLook(Box))
			return false;
		const auto& Field = SearchFieldColors(Box.Parts_->Editor, Box.Parts_->FieldHot);
		SetTextColor(Dc, Field.Text);
		SetBkColor(Dc, Field.Background);
		SetDCBrushColor(Dc, Field.Background);
		Result = reinterpret_cast<LRESULT>(GetStockObject(DC_BRUSH));
		return true;
	}

	std::optional<LRESULT> TEditAccess::SearchPaint(TSearchBox& Box, HWND Editor, UINT M, WPARAM W, LPARAM L)
	{
		if (M == EM_SETREADONLY)
		{
			const auto Result = DefSubclassProc(Editor, M, W, L);
			UpdateSearchButton(Box);
			return Result;
		}
		if (M == WM_NCCALCSIZE)
		{
			const auto Result = DefSubclassProc(Editor, M, W, L);
			auto& Client = *reinterpret_cast<RECT*>(L);
			const int Width = MulDiv(Box.GetButtonWidth(), static_cast<int>(GetDpiForWindow(Editor)), 96);
			Client.right = std::max(Client.left, Client.right - Width);
			return Result;
		}
		if (M == WM_NCPAINT)
		{
			if (!ToolLook(Box))
				DefSubclassProc(Editor, M, W, L);
			const TWindowDc Dc(Editor, true);
			PaintSearchFrame(Box, Editor, Dc.Value);
			return 0;
		}
		if (M == WM_PRINT && (L & PRF_NONCLIENT))
		{
			const auto Dc = reinterpret_cast<HDC>(W);
			if (!ToolLook(Box))
			{
				const auto Result = DefSubclassProc(Editor, M, W, L);
				PaintSearchFrame(Box, Editor, Dc);
				return Result;
			}
			PaintSearchFrame(Box, Editor, Dc);
			const auto Parts = SearchParts(Editor);
			const int Saved = SaveDC(Dc);
			IntersectClipRect(Dc, Parts.Client.left, Parts.Client.top, Parts.Client.right, Parts.Client.bottom);
			OffsetViewportOrgEx(Dc, Parts.Client.left, Parts.Client.top, nullptr);
			const auto Result = DefSubclassProc(Editor, M, W, L & ~PRF_NONCLIENT);
			RestoreDC(Dc, Saved);
			return Result;
		}
		if (M != WM_PAINT && M != WM_PRINTCLIENT)
			return std::nullopt;
		const bool ShowsHint = !Box.GetTextHint().empty() && GetWindowTextLengthW(Editor) == 0 && GetFocus() != Editor;
		if (ShowsHint && ToolLook(Box))
		{
			const auto& Field = SearchFieldColors(Editor, Box.Parts_->FieldHot);
			if (M == WM_PRINTCLIENT)
			{
				PaintSearchHint(Box, Editor, reinterpret_cast<HDC>(W), Field);
				return 0;
			}
			const TNativePaintScope Paint(Editor);
			PaintSearchHint(Box, Editor, Paint.GetDc(), Field);
			return 0;
		}
		return std::nullopt;
	}

	std::optional<LRESULT> TEditAccess::SearchInput(TSearchBox& Box, HWND Editor, UINT M, WPARAM W, LPARAM L)
	{
		auto& P = *Box.Parts_;
		const auto Update = [&](bool FieldHot, bool ButtonHot)
		{
			if (P.FieldHot == FieldHot && P.ButtonHot == ButtonHot)
				return;
			P.FieldHot = FieldHot;
			P.ButtonHot = ButtonHot;
			RedrawSearch(Editor);
		};
		const POINT Screen{ GET_X_LPARAM(L), GET_Y_LPARAM(L) };
		if (M == WM_NCHITTEST && OverSearchButton(Editor, Screen))
			return HTBORDER;
		if (M == WM_SETCURSOR && reinterpret_cast<HWND>(W) == Editor && LOWORD(L) == HTBORDER)
		{
			SetCursor(LoadCursorW(nullptr, IDC_ARROW));
			return TRUE;
		}
		if (M == WM_NCMOUSEMOVE || M == WM_NCMOUSEHOVER)
		{
			if (M == WM_NCMOUSEMOVE)
				TrackSearchLeave(Editor, TME_HOVER | TME_LEAVE | TME_NONCLIENT);
			Update(true, OverSearchButton(Editor, Screen));
			POINT Point = Screen;
			ScreenToClient(Editor, &Point);
			TControlInputAccess::SharedPointer(Box, Editor, M == WM_NCMOUSEMOVE ? WM_MOUSEMOVE : WM_MOUSEHOVER, 0, MAKELPARAM(Point.x, Point.y));
			return std::nullopt;
		}
		if (M == WM_MOUSEMOVE)
		{
			POINT Point{ GET_X_LPARAM(L), GET_Y_LPARAM(L) };
			ClientToScreen(Editor, &Point);
			if (P.ButtonPressed)
			{
				Update(true, OverSearchButton(Editor, Point));
				return 0;
			}
			TrackSearchLeave(Editor, TME_LEAVE);
			Update(true, false);
			return std::nullopt;
		}
		if (M == WM_MOUSELEAVE || M == WM_NCMOUSELEAVE)
		{
			// Moving between the text and the frame leaves one area for the other.
			POINT Cursor{};
			GetCursorPos(&Cursor);
			RECT Bounds{};
			GetWindowRect(Editor, &Bounds);
			const bool Inside = PtInRect(&Bounds, Cursor) != FALSE;
			Update(Inside, OverSearchButton(Editor, Cursor));
			if (!Inside && M == WM_NCMOUSELEAVE)
				TControlInputAccess::SharedPointer(Box, Editor, WM_MOUSELEAVE, 0, 0);
			return std::nullopt;
		}
		if ((M == WM_NCLBUTTONDOWN || M == WM_NCLBUTTONDBLCLK) && W == HTBORDER && OverSearchButton(Editor, Screen))
		{
			P.ButtonPressed = true;
			P.FieldHot = true;
			P.ButtonHot = true;
			Detail::CaptureGesture(Editor);
			RedrawSearch(Editor);
			return 0;
		}
		if (M == WM_LBUTTONUP && P.ButtonPressed)
		{
			POINT Point{ GET_X_LPARAM(L), GET_Y_LPARAM(L) };
			ClientToScreen(Editor, &Point);
			const bool Over = OverSearchButton(Editor, Point);
			P.ButtonPressed = false;
			if (GetCapture() == Editor)
				ReleaseCapture();
			RedrawSearch(Editor);
			if (Over)
				ActivateSearchButton(Box);
			return 0;
		}
		if (M == WM_CAPTURECHANGED && P.ButtonPressed && reinterpret_cast<HWND>(L) != Editor)
		{
			P.ButtonPressed = false;
			RedrawSearch(Editor);
		}
		return std::nullopt;
	}
} // namespace Detail

std::optional<TControlHint> TSearchBox::GetHintAt(TPixelPoint Point) const
{
	auto Bounds = Detail::TEditAccess::SearchButtonBounds(*this);
	if (!IsRectEmpty(&Bounds))
	{
		MapWindowPoints(nullptr, GetHandle(), reinterpret_cast<POINT*>(&Bounds), 2);
		if (PtInRect(&Bounds, { Point.X, Point.Y }))
			return TControlHint{ Detail::TEditAccess::SearchButtonName(*this),
				{ Bounds.left, Bounds.top, Bounds.right - Bounds.left, Bounds.bottom - Bounds.top }, {} };
		auto Field = TControl::GetHintAt(Point);
		if (Field)
			Field->ClientBounds.Width = (std::min)(Field->ClientBounds.Width, static_cast<int>(Bounds.left) - Field->ClientBounds.Left);
		return Field;
	}
	return TControl::GetHintAt(Point);
}
