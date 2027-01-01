TNotifierFont NotifierFont(const TFontValue& Value, TDpi Dpi, bool Title)
{
	const bool System = !std::holds_alternative<TExplicitFont>(Value);
	auto Descriptor = ProjectNativeFont(System ? TFontValue{ TSystemMessageFont{} } : Value, Dpi);
	if (System && Title)
		Descriptor.lfWeight = FW_BOLD;
	TNotifierFont Font(CreateFontIndirectW(&Descriptor));
	if (!Font)
		NativeError("Create notification font");
	return Font;
}

TNotifierLayout MeasureNotifier(
	const TPopupNotifierState& State, HWND Window, RECT Work, TDpi Dpi, std::optional<TPixelPoint> Position, HFONT Title, HFONT Text)
{
	const auto Scale = [&](int N) -> LONG
	{
		return MulDiv(N, Dpi.GetValue(), 96);
	};
	const LONG MaxWidth = std::min(Work.right - Work.left, Scale(360));
	const LONG MaxHeight = Work.bottom - Work.top;
	const LONG Pad = std::min({ Scale(8), MaxWidth / 4, MaxHeight / 4 }), Gap = Scale(4);
	const LONG CloseWidth = std::min(Scale(60), MaxWidth - 2 * Pad), CloseHeight = std::min(Scale(24), MaxHeight - 2 * Pad);
	const LONG Image = State.Icon.GetCount() ? Scale(24) : 0;
	const LONG Left = Pad + (Image ? Image + Gap : 0);
	const HDC Dc = GetDC(Window);
	if (!Dc)
		NativeError("Measure notification text");
	const auto Heading = MeasurePopupText(Dc, State.Title, Title, MaxWidth - Left - Pad - CloseWidth - Gap);
	const auto Body = MeasurePopupText(Dc, State.Text, Text, MaxWidth - Left - Pad);
	ReleaseDC(Window, Dc);
	const auto HeadingWidth = static_cast<std::int64_t>(Heading.right) + Gap + CloseWidth;
	const LONG Width = static_cast<LONG>(std::min<std::int64_t>(MaxWidth, Left + std::max<std::int64_t>(HeadingWidth, Body.right) + Pad));
	const LONG Row = std::max(CloseHeight, Heading.bottom);
	const LONG TextGap = State.Text.empty() ? 0 : Gap;
	const LONG Height = static_cast<LONG>(
		std::min<std::int64_t>(MaxHeight, 2 * Pad + std::max<std::int64_t>(Image, static_cast<std::int64_t>(Row) + TextGap + Body.bottom)));
	const LONG X = ClampPopupCoordinate(Position ? Position->X : Work.right - Width, Work.left, Work.right, Width);
	const LONG Y = ClampPopupCoordinate(Position ? Position->Y : Work.bottom - Height, Work.top, Work.bottom, Height);
	const LONG Right = Width - Pad, Bottom = Height - Pad;
	const LONG CloseLeft = Right - CloseWidth, TitleRight = std::max(Pad, CloseLeft - Gap);
	const LONG AfterTitle = Pad + std::min(Row, Bottom - Pad);
	return { { X, Y, X + Width, Y + Height }, { std::min(Left, TitleRight), Pad, TitleRight, AfterTitle },
		{ std::min(Left, Right), AfterTitle + std::min(TextGap, Bottom - AfterTitle), Right, Bottom },
		{ Pad, Pad, std::min(Pad + Image, TitleRight), std::min(Pad + Image, Bottom) }, { CloseLeft, Pad, Right, Pad + CloseHeight } };
}

TNotifierLayout TPopupNotifierTestAccess::Measure(const TPopupNotifier& C, RECT Work, TDpi Dpi, std::optional<TPixelPoint> Point)
{
	auto& State = *C.State_;
	auto Heading = NotifierFont(State.TitleFont, Dpi, true), Body = NotifierFont(State.TextFont, Dpi, false);
	return MeasureNotifier(State, nullptr, Work, Dpi, Point, Heading.get(), Body.get());
}

void TPopupNotifierState::Paint(HDC Dc) const
{
	if (!Background)
		return;
	RECT Client{};
	GetClientRect(Popup, &Client);
	const TNativeDcState Saved(Dc);
	FillRect(Dc, &Client, Background->GetHandle());
	FrameRect(Dc, &Client, ::Dcl::SystemColorBrush(COLOR_INFOTEXT));
	SetBkMode(Dc, TRANSPARENT);
	SetTextColor(Dc, ::Dcl::SystemColor(COLOR_INFOTEXT));
	if (Image && !IsRectEmpty(&Layout.Icon))
		ImageList_DrawEx(Image->GetHandle(), 0, Dc, Layout.Icon.left, Layout.Icon.top, Layout.Icon.right - Layout.Icon.left,
			Layout.Icon.bottom - Layout.Icon.top, CLR_NONE, CLR_NONE, ILD_TRANSPARENT);
	DrawPopupText(Dc, Title, Layout.Title, Heading.get());
	DrawPopupText(Dc, Text, Layout.Text, Body.get());
}

LRESULT CALLBACK TPopupNotifierState::ButtonProc(HWND W, UINT M, WPARAM WP, LPARAM LP, UINT_PTR, DWORD_PTR)
{
	switch (M)
	{
		case WM_MOUSEACTIVATE:
			return MA_NOACTIVATE;
		case WM_LBUTTONDOWN:
		case WM_LBUTTONDBLCLK:
			Detail::CaptureGesture(W);
			SendMessageW(W, BM_SETSTATE, TRUE, 0);
			return 0;
		case WM_CAPTURECHANGED:
			SendMessageW(W, BM_SETSTATE, FALSE, 0);
			break;
		case WM_LBUTTONUP:
		{
			if (GetCapture() != W)
				return 0;
			RECT R{};
			GetClientRect(W, &R);
			ReleaseCapture();
			if (PtInRect(&R, { GET_X_LPARAM(LP), GET_Y_LPARAM(LP) }))
				SendMessageW(W, BM_CLICK, 0, 0);
			return 0;
		}
		case BM_CLICK:
			SendMessageW(GetParent(W), WM_COMMAND, MAKEWPARAM(1, BN_CLICKED), reinterpret_cast<LPARAM>(W));
			return 0;
	}
	return DefSubclassProc(W, M, WP, LP);
}

LRESULT CALLBACK TPopupNotifierState::Procedure(HWND W, UINT M, WPARAM WP, LPARAM LP)
{
	if (M == WM_NCCREATE)
		SetWindowLongPtrW(W, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(LP)->lpCreateParams));
	auto* N = reinterpret_cast<TPopupNotifierState*>(GetWindowLongPtrW(W, GWLP_USERDATA));
	if (N)
	{
		const auto Native = N->Session;
		try
		{
			switch (M)
			{
				case WM_NCDESTROY:
					SetWindowLongPtrW(W, GWLP_USERDATA, 0);
					N->Popup = nullptr;
					N->Button = nullptr;
					break;
				case WM_MOUSEACTIVATE:
					return MA_NOACTIVATE;
				case WM_COMMAND:
					if (HIWORD(WP) == BN_CLICKED && LOWORD(WP) == 1 && N->Button && reinterpret_cast<HWND>(LP) == N->Button)
						N->UserClose(W);
					return 0;
				case WM_CLOSE:
					N->UserClose(W);
					return 0;
				case WM_ERASEBKGND:
					return 1;
				case WM_PAINT:
				{
					const TNativePaintScope Paint(W);
					N->Paint(Paint.GetDc());
					return 0;
				}
				case WM_PRINTCLIENT:
					N->Paint(reinterpret_cast<HDC>(WP));
					return 0;
				case WM_DPICHANGED:
				case WM_DISPLAYCHANGE:
				case WM_SETTINGCHANGE:
					if (N->Popup)
						N->Sync(true);
					return 0;
			}
		}
		catch (...)
		{
			Native->Report(std::current_exception());
			return 0;
		}
	}
	return DefWindowProcW(W, M, WP, LP);
}

void TPopupNotifierState::Sync(bool Force)
{
	if (!Session || Updating)
		return;
	auto* Owner = Form();
	const HWND OwnerWindow = Owner ? Owner->GetHandle() : nullptr;
	if (!Visible || Waiting || Session->Stopped || !OwnerWindow || IsIconic(OwnerWindow) || !Self.IsApplicationReady() ||
		!Owner->IsApplicationReady() || !TNativeAccessibilityAccess::Ready(*Owner) || (!IsWindowVisible(OwnerWindow) && OwnerWindow != HiddenOwner))
	{
		Withdraw();
		return;
	}
	if (Popup && GetWindow(Popup, GW_OWNER) != OwnerWindow)
		Withdraw();
	if (Popup && !Force)
		return;
	Updating = true;

	struct TFinish
	{
		bool& Flag;

		~TFinish()
		{
			Flag = false;
		}
	} Finish{ Updating };

	const auto Monitor = Position ? MonitorFromPoint({ Position->X, Position->Y }, MONITOR_DEFAULTTONEAREST)
								  : MonitorFromWindow(OwnerWindow, MONITOR_DEFAULTTONEAREST);
	const auto Work = PopupWorkArea(Monitor);
	try
	{
		if (!Popup)
		{
			const auto& Class = Session->AuxiliaryWindowClass(Procedure, TWindowClassKind::PopupNotifier);
			Popup = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, Class.Name(), L"Notification", WS_POPUP | WS_CLIPCHILDREN, Work.left,
				Work.top, 1, 1, OwnerWindow, nullptr, Class.Module(), this);
			if (!Popup)
				NativeError("Create notification window");
			Button = CreateWindowExW(WS_EX_NOACTIVATE, L"BUTTON", L"Close", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 1, 1, Popup,
				reinterpret_cast<HMENU>(1), Class.Module(), nullptr);
			if (!Button || !SetWindowSubclass(Button, ButtonProc, 1, 0))
				NativeError("Create notification close button");
		}
		else if (MonitorFromWindow(Popup, MONITOR_DEFAULTTONEAREST) != Monitor)
		{
			if (!SetWindowPos(Popup, nullptr, Work.left, Work.top, 1, 1, SWP_NOZORDER | SWP_NOACTIVATE))
				NativeError("Move notification to monitor");
		}
		const TDpi Dpi(GetDpiForWindow(Popup));
		auto NewHeading = NotifierFont(TitleFont, Dpi, true), NewBody = NotifierFont(TextFont, Dpi, false);
		Layout = MeasureNotifier(*this, Popup, Work, Dpi, Position, NewHeading.get(), NewBody.get());
		Background = Session->Colors.Prepare(
			std::holds_alternative<TParentColor>(Color) ? TColorValue{ TSystemColor::InfoBackground } : Color, TSystemColor::InfoBackground);
		Image.reset();
		if (Icon.GetCount())
		{
			auto Size = LogicalToPixels(TLogicalSize{ 24, 24 }, Dpi);
			Image.emplace(TImageAccess::PictureView(Icon.GetAsset(0), Dpi, Size, true, std::make_shared<TImageProjectionBudget>()));
		}
		SendMessageW(Button, WM_SETFONT, reinterpret_cast<WPARAM>(NewBody.get()), FALSE);
		Heading.swap(NewHeading);
		Body.swap(NewBody);
		const auto& R = Layout.Close;
		if (!SetWindowPos(Button, nullptr, R.left, R.top, R.right - R.left, R.bottom - R.top, SWP_NOZORDER | SWP_NOACTIVATE))
			NativeError("Position notification close button");
		const auto& B = Layout.Window;
		const UINT Flags = SWP_NOACTIVATE | SWP_NOOWNERZORDER | (HiddenOwner == OwnerWindow ? SWP_HIDEWINDOW : SWP_SHOWWINDOW);
		if (!SetWindowPos(Popup, HWND_TOP, B.left, B.top, B.right - B.left, B.bottom - B.top, Flags))
			NativeError("Present notification window");
		InvalidateRect(Popup, nullptr, FALSE);
		InvalidateRect(Button, nullptr, TRUE);
	}
	catch (...)
	{
		Withdraw();
		throw;
	}
}
