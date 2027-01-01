// Tracking tooltips calculate their text, region and stem together at the owner's DPI.
namespace
{
	LRESULT CALLBACK HintPopupSubclass(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& Hint = *reinterpret_cast<TBalloonHintState*>(Data);
		if (Message == WM_CLOSE)
		{
			Hint.Cancel();
			return 0;
		}
		if (Message == WM_MOUSEACTIVATE)
			return MA_NOACTIVATE;
		if (Message == WM_NCHITTEST)
			return HTTRANSPARENT;
		if (Message == WM_WINDOWPOSCHANGING)
		{
			auto& Position = *reinterpret_cast<WINDOWPOS*>(L);
			if (Position.hwndInsertAfter == HWND_TOPMOST)
				Position.hwndInsertAfter = HWND_TOP;
			if (GetWindow(Window, GW_OWNER) == HiddenHintOwner)
				Position.flags &= ~SWP_SHOWWINDOW;
		}
		if (Message == WM_NCDESTROY)
		{
			Hint.Popup = nullptr;
			RemoveWindowSubclass(Window, HintPopupSubclass, Id);
		}
		return DefSubclassProc(Window, Message, W, L);
	}
}

void TBalloonHintState::Present(TNativeSession&)
{
	const RECT AnchorRect = ScreenAnchor();
	const RECT Work = PopupWorkArea(MonitorFromRect(&AnchorRect, MONITOR_DEFAULTTONEAREST));
	if (Popup && !DestroyWindow(std::exchange(Popup, nullptr)))
		NativeError("Retire tracking tooltip");
	const auto OwnerWindow = Owner.Get()->GetHandle();
	const DWORD Shape = Style == TBalloonHintStyle::Balloon ? TTS_BALLOON : 0;
	Popup = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TRANSPARENT, TOOLTIPS_CLASSW, nullptr,
		WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX | TTS_NOANIMATE | Shape, Work.left, Work.top, 0, 0, OwnerWindow, nullptr, GetModuleHandleW(nullptr),
		nullptr);
	if (!Popup || !SetWindowSubclass(Popup, HintPopupSubclass, 1, reinterpret_cast<DWORD_PTR>(this)))
		NativeError("Create tracking tooltip");
	SetWindowPos(Popup, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
	ApplyWindowColorMode(Popup);
	const TDpi Dpi(GetDpiForWindow(Popup));
	const LONG MaxWidth = std::min<LONG>(Work.right - Work.left, MulDiv(360, Dpi.Value, 96));
	SendMessageW(Popup, TTM_SETMAXTIPWIDTH, 0, MaxWidth);
	TOOLINFOW Tool{ sizeof(Tool) };
	Tool.uFlags = TTF_TRACK | TTF_TRANSPARENT;
	Tool.hwnd = OwnerWindow;
	Tool.uId = 1;
	// The native control suppresses an empty tool, including one with a title or image.
	Tool.lpszText = Description.empty() ? const_cast<wchar_t*>(L" ") : Description.data();
	if (!SendMessageW(Popup, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&Tool)))
		NativeError("Register tracking tooltip");
	HICON Icon = nullptr;
	if (ImageIndex >= 0)
	{
		auto View = Images.Get()->AcquireNativeView(Dpi);
		Icon = ImageList_GetIcon(View.GetHandle(), ImageIndex, ILD_TRANSPARENT);
		if (!Icon)
			NativeError("Read tooltip image");
	}
	const auto Heading = Icon && Title.empty() ? L" " : Title.c_str();
	SendMessageW(Popup, TTM_SETTITLEW, reinterpret_cast<WPARAM>(Icon), reinterpret_cast<LPARAM>(Heading));
	if (Icon)
		DestroyIcon(Icon);
	const LONG X = std::clamp(static_cast<LONG>((std::int64_t{ AnchorRect.left } + AnchorRect.right) / 2), Work.left, Work.right - 1);
	const LONG Y = std::clamp(AnchorRect.bottom, Work.top, Work.bottom - 1);
	SendMessageW(Popup, TTM_TRACKPOSITION, 0, MAKELPARAM(X, Y));
	SendMessageW(Popup, TTM_TRACKACTIVATE, TRUE, reinterpret_cast<LPARAM>(&Tool));
}
