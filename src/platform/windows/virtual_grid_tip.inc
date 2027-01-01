namespace
{
	struct TGridLabelTip
	{
		HWND Window = nullptr;
		std::wstring Text;

		void Hide()
		{
			if (Window)
				DestroyWindow(std::exchange(Window, nullptr));
		}

		~TGridLabelTip()
		{
			Hide();
		}

		void Show(HWND Owner, std::wstring Label, RECT Area, HFONT Font)
		{
			Hide();
			Text = std::move(Label);
			Window = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TRANSPARENT, TOOLTIPS_CLASSW, nullptr,
				WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP, 0, 0, 0, 0, Owner, nullptr, GetModuleHandleW(nullptr), nullptr);
			if (!Window)
				throw std::system_error(GetLastError(), std::system_category(), "Create grid label tip");
			Detail::AttachPassiveTip(Window, &Window);
			Detail::ApplyWindowColorMode(Window);
			SendMessageW(Window, WM_SETFONT, reinterpret_cast<WPARAM>(Font), FALSE);
			TOOLINFOW Tool{ sizeof(Tool) };
			Tool.hwnd = Owner;
			Tool.uId = 1;
			Tool.uFlags = TTF_TRACK | TTF_ABSOLUTE | TTF_TRANSPARENT;
			Tool.lpszText = Text.data();
			if (!SendMessageW(Window, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&Tool)))
			{
				Hide();
				throw std::runtime_error("Register grid label tip.");
			}
			MapWindowPoints(Owner, nullptr, reinterpret_cast<POINT*>(&Area), 2);
			MONITORINFO Monitor{ sizeof(Monitor) };
			GetMonitorInfoW(MonitorFromRect(&Area, MONITOR_DEFAULTTONEAREST), &Monitor);
			SendMessageW(Window, TTM_SETMAXTIPWIDTH, 0, Monitor.rcWork.right - Monitor.rcWork.left - MulDiv(24, GridScale(Owner), 96));
			SendMessageW(Window, TTM_ADJUSTRECT, TRUE, reinterpret_cast<LPARAM>(&Area));
			SendMessageW(Window, TTM_TRACKPOSITION, 0, MAKELPARAM(Area.left, Area.top));
			SendMessageW(Window, TTM_TRACKACTIVATE, TRUE, reinterpret_cast<LPARAM>(&Tool));
		}
	};
}
