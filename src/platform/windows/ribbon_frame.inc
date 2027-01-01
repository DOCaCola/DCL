namespace Detail
{
	namespace
	{
		int CaptionHeight(TDpi Dpi)
		{
			return GetSystemMetricsForDpi(SM_CYCAPTION, Dpi.GetValue());
		}

		// Height of the sizing border above the caption of a sizable top-level window.
		int FrameThickness(TDpi Dpi)
		{
			return GetSystemMetricsForDpi(SM_CYSIZEFRAME, Dpi.GetValue()) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, Dpi.GetValue());
		}

		TForm* FrameForm(TRibbon& R)
		{
			auto* Parent = R.GetParent();
			return Parent ? TControlAccess::Form(*Parent) : nullptr;
		}

		TRibbon* RibbonChild(TForm& Form, std::size_t Index)
		{
			auto& Child = Form.GetControl(Index);
			return Child.GetClassIdentity().IsA(TRibbon::StaticIdentity()) ? static_cast<TRibbon*>(&Child) : nullptr;
		}

		// The ribbon of a form whose caption it currently draws.
		TRibbon* FrameRibbon(TForm& Form)
		{
			for (std::size_t I = 0; I < Form.GetControlCount(); ++I)
			{
				auto* Ribbon = RibbonChild(Form, I);
				if (Ribbon && TRibbonAccess::CustomFrame(*Ribbon))
					return Ribbon;
			}
			return nullptr;
		}

		// The caption band reaches from the window's top edge to the bottom of the
		// caption; a maximized window has its sizing border outside the client area.
		int BandHeight(TRibbon& R, TDpi Dpi)
		{
			const auto Form = FrameForm(R)->GetHandle();
			const int Border = IsZoomed(Form) ? 0 : FrameThickness(Dpi);
			return CaptionHeight(Dpi) + Border;
		}

		void ExtendFrame(HWND Form, int Top)
		{
			MARGINS Margins{};
			Margins.cyTopHeight = Top;
			if (FAILED(DwmExtendFrameIntoClientArea(Form, &Margins)))
				throw std::runtime_error("Extend the form frame into the ribbon caption.");
		}

		std::vector<std::wstring> TabTexts(TRibbon& R)
		{
			const auto Window = R.GetHandle();
			const auto Count = static_cast<int>(SendMessageW(Window, TCM_GETITEMCOUNT, 0, 0));
			std::vector<std::wstring> Texts;
			for (int I = 0; I < Count; ++I)
			{
				wchar_t Buffer[256]{};
				TCITEMW Item{};
				Item.mask = TCIF_TEXT;
				Item.pszText = Buffer;
				Item.cchTextMax = static_cast<int>(std::size(Buffer));
				SendMessageW(Window, TCM_GETITEMW, I, reinterpret_cast<LPARAM>(&Item));
				Texts.emplace_back(Buffer);
			}
			return Texts;
		}

		std::optional<int> TabAt(TRibbon& R, POINT Point)
		{
			const auto Tabs = TRibbonAccess::TabRects(R);
			for (std::size_t I = 0; I < Tabs.size(); ++I)
			{
				if (PtInRect(&Tabs[I], Point))
					return static_cast<int>(I);
			}
			return std::nullopt;
		}

		struct TRibbonBuffer
		{
			HDC Dc{};
			const HPAINTBUFFER Handle;
			bool Publish = false;

			TRibbonBuffer(HDC Target, const RECT& Bounds, BP_PAINTPARAMS* Params)
				: Handle(BeginBufferedPaint(Target, &Bounds, BPBF_TOPDOWNDIB, Params, &Dc))
			{
				if (!Handle)
					NativeError("Ribbon paint buffer");
			}

			~TRibbonBuffer()
			{
				EndBufferedPaint(Handle, Publish);
			}

			TRibbonBuffer(const TRibbonBuffer&) = delete;
			TRibbonBuffer& operator=(const TRibbonBuffer&) = delete;
		};

		void PaintCaption(TRibbon& R, HDC Dc, const TRibbonAccess::TRibbonAreas& Areas, TDpi Dpi, bool Printing)
		{
			const auto Form = FrameForm(R)->GetHandle();
			RECT Title = Areas.Header;
			for (const auto* Type : { &TRibbonApplicationMenuBar::StaticIdentity(), &TRibbonQuickAccessToolbar::StaticIdentity() })
			{
				if (auto* Bar = TRibbonAccess::HeaderBar(R, *Type))
					Title.left = std::max<LONG>(Title.left, Bar->GetNativeBounds()->Left + Bar->GetNativeBounds()->Width);
			}
			RECT Buttons{};
			if (SUCCEEDED(DwmGetWindowAttribute(Form, DWMWA_CAPTION_BUTTON_BOUNDS, &Buttons, sizeof(Buttons))) && !IsRectEmpty(&Buttons))
			{
				RECT Window{};
				GetWindowRect(Form, &Window);
				POINT Left{ Window.left + Buttons.left, 0 };
				ScreenToClient(R.GetHandle(), &Left);
				Title.right = std::min<LONG>(Title.right, Left.x);
			}
			const int Inset = MulDiv(8, Dpi.GetValue(), 96);
			Title.left += Inset;
			Title.right -= Inset;
			BP_PAINTPARAMS Params{ sizeof(Params) };
			Params.dwFlags = BPPF_ERASE;
			TRibbonBuffer Buffer(Dc, Areas.Band, &Params);
			const auto Buffered = Buffer.Dc;
			NONCLIENTMETRICSW Metrics{ sizeof(Metrics) };
			SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(Metrics), &Metrics, 0, Dpi.GetValue());
			const std::unique_ptr<std::remove_pointer_t<HFONT>, decltype(&DeleteObject)> Font(
				CreateFontIndirectW(&Metrics.lfCaptionFont), DeleteObject);
			TCanvasDcScope Saved(Buffered);
			SelectObject(Buffered, Font.get());
			std::wstring Text(static_cast<std::size_t>(GetWindowTextLengthW(Form)) + 1, L'\0');
			Text.resize(static_cast<std::size_t>(GetWindowTextW(Form, Text.data(), static_cast<int>(Text.size()))));
			const bool Active = GetActiveWindow() == Form;
			const UINT Format = DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
			const std::unique_ptr<std::remove_pointer_t<HTHEME>, decltype(&CloseThemeData)> Theme(
				::Dcl::Detail::OpenColorTheme(Form, L"WINDOW"), CloseThemeData);
			if (Printing)
			{
				// A print DC has no composited caption behind the extended frame.
				FillRect(Buffered, &Areas.Band, ::Dcl::SystemColorBrush(COLOR_BTNFACE));
				SetBkMode(Buffered, TRANSPARENT);
				::SetTextColor(Buffered, ::Dcl::SystemColor(COLOR_BTNTEXT));
				DrawTextW(Buffered, Text.c_str(), -1, &Title, Format);
				BufferedPaintSetAlpha(Buffer.Handle, &Areas.Band, 255);
			}
			else if (Theme)
			{
				DTTOPTS Options{ sizeof(Options) };
				Options.dwFlags = DTT_COMPOSITED | DTT_TEXTCOLOR;
				Options.crText = ::Dcl::SystemColor(Active ? COLOR_CAPTIONTEXT : COLOR_INACTIVECAPTIONTEXT);
				DrawThemeTextEx(Theme.get(), Buffered, WP_CAPTION, Active ? CS_ACTIVE : CS_INACTIVE, Text.c_str(), -1, Format, &Title, &Options);
			}
			else
			{
				// Without visual styles the title is drawn opaque on the caption color.
				FillRect(Buffered, &Title, ::Dcl::SystemColorBrush(Active ? COLOR_ACTIVECAPTION : COLOR_INACTIVECAPTION));
				SetBkMode(Buffered, TRANSPARENT);
				::SetTextColor(Buffered, ::Dcl::SystemColor(Active ? COLOR_CAPTIONTEXT : COLOR_INACTIVECAPTIONTEXT));
				DrawTextW(Buffered, Text.c_str(), -1, &Title, Format);
				BufferedPaintSetAlpha(Buffer.Handle, &Title, 255);
			}
			Buffer.Publish = true;
		}
	} // namespace

	void TRibbonAccess::PaintClient(TRibbon& R, HDC Dc, bool Printing)
	{
		const auto Window = R.GetHandle();
		const auto Dpi = *R.GetWindowDpi();
		RECT Client{};
		GetClientRect(Window, &Client);
		const auto Areas = TRibbonAccess::Areas(R, Client, Dpi);
		RECT Rest = Client;
		Rest.top = TRibbonAccess::CustomFrame(R) ? Areas.Band.bottom : Client.top;
		FillRect(Dc, &Rest, ::Dcl::SystemColorBrush(COLOR_BTNFACE));
		if (TRibbonAccess::CustomFrame(R))
			PaintCaption(R, Dc, Areas, Dpi, Printing);
		if (DarkModeEnabled())
		{
			PaintDarkTabStrip(Window, Dc, Areas.Strip);
			TRibbonAccess::PaintTabs(R, Dc);
			return;
		}
		TCanvasDcScope Saved(Dc);
		if (const auto Font = reinterpret_cast<HFONT>(SendMessageW(Window, WM_GETFONT, 0, 0)))
			SelectObject(Dc, Font);
		SetBkMode(Dc, TRANSPARENT);
		::SetTextColor(Dc, ::Dcl::SystemColor(COLOR_BTNTEXT));
		const std::unique_ptr<std::remove_pointer_t<HTHEME>, decltype(&CloseThemeData)> Theme(
			::Dcl::Detail::OpenColorTheme(Window, L"TAB"), CloseThemeData);
		const auto Selected = static_cast<int>(SendMessageW(Window, TCM_GETCURSEL, 0, 0));
		const auto Texts = TabTexts(R);
		const auto Tabs = TRibbonAccess::TabRects(R);
		for (std::size_t I = 0; I < Tabs.size(); ++I)
		{
			RECT Tab = Tabs[I];
			const bool Current = static_cast<int>(I) == Selected;
			if (Theme)
				DrawThemeBackground(Theme.get(), Dc, TABP_TOPTABITEM, Current ? TIS_SELECTED : TIS_NORMAL, &Tab, nullptr);
			else
				DrawEdge(Dc, &Tab, Current ? EDGE_RAISED : EDGE_ETCHED, BF_LEFT | BF_TOP | BF_RIGHT);
			DrawTextW(Dc, Texts[I].c_str(), -1, &Tab, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_HIDEPREFIX);
		}
		TRibbonAccess::PaintTabs(R, Dc);
	}

	bool TRibbonAccess::CustomFrame(const TRibbon& R)
	{
		return R.FrameApplied_;
	}

	// The ribbon draws the caption when it is a visible runtime child of a
	// captioned top-level form and UseCustomFrame is set.
	bool TRibbonAccess::WantsCustomFrame(TRibbon& R)
	{
		auto* Form = FrameForm(R);
		if (!R.UseCustomFrame_ || R.GetMode() != TCreationMode::Runtime || !R.GetHandle() || !R.GetVisible() || !Form)
			return false;
		const auto Style = GetWindowLongPtrW(Form->GetHandle(), GWL_STYLE);
		return (Style & WS_CAPTION) == WS_CAPTION && !(Style & WS_CHILD);
	}

	void TRibbonAccess::RequestFrame(TRibbon& Ribbon)
	{
		if (WantsCustomFrame(Ribbon) != Ribbon.FrameApplied_)
			if (auto* Form = FrameForm(Ribbon))
				PostMessageW(Form->GetHandle(), RibbonFrameMessage(), 0, 0);
	}

	TRibbonAccess::TRibbonAreas TRibbonAccess::Areas(TRibbon& R, RECT Client, TDpi Dpi)
	{
		TRibbonAreas A{};
		int Band = 0;
		int Row = 0;
		if (R.FrameApplied_)
		{
			Band = BandHeight(R, Dpi);
			Row = CaptionHeight(Dpi);
		}
		else
		{
			for (std::size_t I = 0; I < R.GetControlCount(); ++I)
			{
				auto& Child = R.GetControl(I);
				if (IsHeader(Child.GetClassIdentity()) && TLayoutAccess::LayoutVisible(Child))
					Band = MulDiv(26, Dpi.GetValue(), 96);
			}
			Row = Band;
		}
		const LONG Strip = MulDiv(24, Dpi.GetValue(), 96);
		A.Band = { Client.left, Client.top, Client.right, std::min<LONG>(Client.bottom, Client.top + Band) };
		A.Header = { Client.left, A.Band.bottom - Row, Client.right, A.Band.bottom };
		A.Strip = { Client.left, A.Band.bottom, Client.right, std::min<LONG>(Client.bottom, A.Band.bottom + Strip) };
		A.Body = { Client.left, A.Strip.bottom, Client.right, std::max(A.Strip.bottom, Client.bottom) };
		return A;
	}

	std::vector<RECT> TRibbonAccess::TabRects(TRibbon& R)
	{
		const auto Window = R.GetHandle();
		const auto Dpi = *R.GetWindowDpi();
		RECT Client{};
		GetClientRect(Window, &Client);
		const auto Strip = Areas(R, Client, Dpi).Strip;
		TWindowDc WindowDc(Window);
		TCanvasDcScope Saved(WindowDc.Value);
		if (const auto Font = reinterpret_cast<HFONT>(SendMessageW(Window, WM_GETFONT, 0, 0)))
			SelectObject(WindowDc.Value, Font);
		const int Padding = MulDiv(12, Dpi.GetValue(), 96);
		const int Gap = MulDiv(2, Dpi.GetValue(), 96);
		LONG Left = Strip.left + MulDiv(4, Dpi.GetValue(), 96);
		std::vector<RECT> Tabs;
		for (const auto& Text : TabTexts(R))
		{
			RECT Size{};
			DrawTextW(WindowDc.Value, Text.c_str(), -1, &Size, DT_CALCRECT | DT_SINGLELINE | DT_HIDEPREFIX);
			const LONG Right = Left + Size.right + Padding * 2;
			Tabs.push_back({ Left, Strip.top + Gap, Right, Strip.bottom });
			Left = Right + Gap;
		}
		return Tabs;
	}

	// The ribbon draws its own tab strip below the header band, so it answers the
	// tab geometry queries itself and keeps the native strip from reacting to
	// clicks outside the drawn tabs.
	std::optional<LRESULT> TRibbonAccess::TabMessage(TRibbon& R, HWND Window, UINT M, WPARAM W, LPARAM L)
	{
		switch (M)
		{
			case WM_ERASEBKGND:
				return 1;
			case WM_PAINT:
			{
				const TNativePaintScope Paint(Window);
				PaintClient(R, Paint.GetDc());
				return 0;
			}
			case WM_PRINTCLIENT:
				PaintClient(R, reinterpret_cast<HDC>(W), true);
				return 0;
			case TCM_GETITEMRECT:
			{
				const auto Tabs = TabRects(R);
				if (W >= Tabs.size())
					return FALSE;
				*reinterpret_cast<RECT*>(L) = Tabs[W];
				return TRUE;
			}
			case TCM_HITTEST:
			{
				auto& Hit = *reinterpret_cast<TCHITTESTINFO*>(L);
				const auto Index = TabAt(R, Hit.pt);
				Hit.flags = Index ? TCHT_ONITEM : TCHT_NOWHERE;
				return Index.value_or(-1);
			}
			case TCM_ADJUSTRECT:
			{
				auto& Rect = *reinterpret_cast<RECT*>(L);
				const auto A = Areas(R, Rect, *R.GetWindowDpi());
				const LONG Above = A.Body.top - Rect.top;
				Rect.top = W ? Rect.top - Above : A.Body.top;
				return 0;
			}
			case WM_LBUTTONDOWN:
			case WM_LBUTTONDBLCLK:
			{
				const POINT Point{ GET_X_LPARAM(L), GET_Y_LPARAM(L) };
				if (M == WM_LBUTTONDOWN && TabAt(R, Point))
					return std::nullopt;
				return 0;
			}
			case WM_NCHITTEST:
			{
				if (!R.FrameApplied_)
					return std::nullopt;
				POINT Point{ GET_X_LPARAM(L), GET_Y_LPARAM(L) };
				ScreenToClient(Window, &Point);
				RECT Client{};
				GetClientRect(Window, &Client);
				const auto Band = Areas(R, Client, *R.GetWindowDpi()).Band;
				if (PtInRect(&Band, Point))
					return HTTRANSPARENT;
				return std::nullopt;
			}
			case TCM_SETCURSEL:
			case TCM_INSERTITEMW:
			case TCM_DELETEITEM:
			case TCM_DELETEALLITEMS:
			case TCM_SETITEMW:
			case WM_SETFONT:
				InvalidateRect(Window, nullptr, FALSE);
				return std::nullopt;
			case WM_WINDOWPOSCHANGED:
				RequestFrame(R);
				return std::nullopt;
			case WM_DESTROY:
				if (R.FrameApplied_)
					PostMessageW(::GetParent(Window), RibbonFrameMessage(), 0, 0);
				return std::nullopt;
		}
		return std::nullopt;
	}

	void TRibbonAccess::RefreshFormFrame(TForm& Form, bool RibbonRequest)
	{
		const auto Window = Form.GetHandle();
		bool UpdateMargins = RibbonRequest;
		for (std::size_t I = 0; I < Form.GetControlCount(); ++I)
		{
			if (auto* Ribbon = RibbonChild(Form, I))
			{
				const bool Apply = WantsCustomFrame(*Ribbon);
				UpdateMargins |= Apply != Ribbon->FrameApplied_;
				Ribbon->FrameApplied_ = Apply;
			}
		}
		if (!SetWindowPos(
				Window, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER))
			NativeError("Update form frame");
		if (!UpdateMargins)
			return;
		auto* Ribbon = FrameRibbon(Form);
		ExtendFrame(Window, Ribbon ? BandHeight(*Ribbon, *Form.GetWindowDpi()) : 0);
		for (std::size_t I = 0; I < Form.GetControlCount(); ++I)
		{
			if (auto* Child = RibbonChild(Form, I); Child && Child->GetHandle())
			{
				TLayoutAccess::Request(*Child, false);
				InvalidateRect(Child->GetHandle(), nullptr, FALSE);
			}
		}
	}

	// While a ribbon draws the caption, the form's client area covers the
	// caption, the extended frame keeps the system caption buttons, and the
	// caption band answers hit tests like a caption.
	std::optional<LRESULT> TRibbonAccess::FormMessage(TForm& Form, HWND Window, UINT M, WPARAM W, LPARAM L)
	{
		if (M == RibbonFrameMessage())
		{
			RefreshFormFrame(Form, true);
			return 0;
		}
		auto* Ribbon = FrameRibbon(Form);
		if (!Ribbon)
			return std::nullopt;
		LRESULT Result = 0;
		if (DwmDefWindowProc(Window, M, W, L, &Result))
			return Result;
		const auto Dpi = *Form.GetWindowDpi();
		switch (M)
		{
			case WM_NCCALCSIZE:
			{
				auto& Rect = W ? reinterpret_cast<NCCALCSIZE_PARAMS*>(L)->rgrc[0] : *reinterpret_cast<RECT*>(L);
				const LONG Top = Rect.top;
				Result = DefWindowProcW(Window, M, W, L);
				Rect.top = Top + (IsZoomed(Window) ? FrameThickness(Dpi) : 0);
				return Result;
			}
			case WM_NCHITTEST:
			{
				Result = DefWindowProcW(Window, M, W, L);
				if (Result != HTCLIENT)
					return Result;
				POINT Point{ GET_X_LPARAM(L), GET_Y_LPARAM(L) };
				ScreenToClient(Window, &Point);
				if (Point.y >= BandHeight(*Ribbon, Dpi))
					return Result;
				if (!IsZoomed(Window) && Point.y < FrameThickness(Dpi))
					return HTTOP;
				return HTCAPTION;
			}
			case WM_SIZE:
			case WM_ACTIVATE:
				ExtendFrame(Window, BandHeight(*Ribbon, Dpi));
				TLayoutAccess::Request(*Ribbon, false);
				return std::nullopt;
			case WM_SETTEXT:
			case WM_NCACTIVATE:
				InvalidateRect(Ribbon->GetHandle(), nullptr, FALSE);
				return std::nullopt;
		}
		return std::nullopt;
	}

	// A header bar in the caption band paints opaque pixels over the extended frame.
	void TRibbonAccess::PaintHeader(TCustomActionBar& Bar, HDC Dc, const std::function<void(HDC)>& Paint)
	{
		auto* R = ParentRibbon(Bar);
		if (!R || !R->FrameApplied_)
		{
			Paint(Dc);
			PaintHeaderTips(Bar, Dc);
			return;
		}
		RECT Client{};
		GetClientRect(Bar.GetHandle(), &Client);
		TRibbonBuffer Buffer(Dc, Client, nullptr);
		const auto Buffered = Buffer.Dc;
		Paint(Buffered);
		PaintHeaderTips(Bar, Buffered);
		BufferedPaintSetAlpha(Buffer.Handle, nullptr, 255);
		Buffer.Publish = true;
	}
} // namespace Detail

bool TRibbon::GetUseCustomFrame() const
{
	GetContext().CheckThread();
	return UseCustomFrame_;
}

void TRibbon::SetUseCustomFrame(bool Value)
{
	CheckMutable();
	UseCustomFrame_ = Value;
	if (auto* Form = Detail::FrameForm(*this); Form && Form->GetHandle())
		PostMessageW(Form->GetHandle(), Detail::RibbonFrameMessage(), 0, 0);
}
