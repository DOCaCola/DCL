// Test-side same-thread observation. No message is modified or replayed.
class TImageToolbarTrace
{
	struct TRecord
	{
		char Phase;
		HWND Window;
		UINT Message;
		WPARAM W;
		LPARAM L;
		LRESULT Result;
		Dcl::Detail::TToolbarNativeStateObservation State;
		bool Visible;
		WINDOWPOS Position;
	};

	inline static thread_local std::array<TRecord, 8192> Records{};
	inline static thread_local TImageToolbarTrace* Current = nullptr;
	std::size_t Count = 0;
	HHOOK CallingHook = nullptr, ReturningHook = nullptr;

	static const char* Name(UINT M)
	{
		switch (M)
		{
			case WM_SETFONT:
				return "WM_SETFONT";
			case WM_SETREDRAW:
				return "WM_SETREDRAW";
			case TB_BUTTONSTRUCTSIZE:
				return "TB_BUTTONSTRUCTSIZE";
			case TB_SETEXTENDEDSTYLE:
				return "TB_SETEXTENDEDSTYLE";
			case TB_SETIMAGELIST:
				return "TB_SETIMAGELIST";
			case TB_ADDBUTTONSA:
				return "TB_ADDBUTTONSA";
			case TB_ADDBUTTONSW:
				return "TB_ADDBUTTONSW";
			case TB_DELETEBUTTON:
				return "TB_DELETEBUTTON";
			case TB_SETBUTTONSIZE:
				return "TB_SETBUTTONSIZE";
			case TB_SETBUTTONWIDTH:
				return "TB_SETBUTTONWIDTH";
			case TB_SETPADDING:
				return "TB_SETPADDING";
			case TB_SETBITMAPSIZE:
				return "TB_SETBITMAPSIZE";
			case TB_SETMETRICS:
				return "TB_SETMETRICS";
			case TB_SETMAXTEXTROWS:
				return "TB_SETMAXTEXTROWS";
			case TB_AUTOSIZE:
				return "TB_AUTOSIZE";
			case TB_GETMAXSIZE:
				return "TB_GETMAXSIZE";
			case TB_GETBUTTONSIZE:
				return "TB_GETBUTTONSIZE";
			case WM_THEMECHANGED:
				return "WM_THEMECHANGED";
			case WM_STYLECHANGED:
				return "WM_STYLECHANGED";
			case WM_DPICHANGED:
				return "WM_DPICHANGED";
			case WM_DPICHANGED_BEFOREPARENT:
				return "WM_DPICHANGED_BEFOREPARENT";
			case WM_DPICHANGED_AFTERPARENT:
				return "WM_DPICHANGED_AFTERPARENT";
			case WM_WINDOWPOSCHANGING:
				return "WM_WINDOWPOSCHANGING";
			case WM_WINDOWPOSCHANGED:
				return "WM_WINDOWPOSCHANGED";
			case WM_CREATE:
				return "WM_CREATE";
			case WM_NCCREATE:
				return "WM_NCCREATE";
			case WM_SIZE:
				return "WM_SIZE";
			case WM_SHOWWINDOW:
				return "WM_SHOWWINDOW";
			default:
				return "other";
		}
	}

	static bool Relevant(UINT Message)
	{
		return (Message >= WM_USER && Message < WM_USER + 256) || Message == WM_SETFONT || Message == WM_SETREDRAW || Message == WM_THEMECHANGED ||
			Message == WM_STYLECHANGED || Message == WM_DPICHANGED || Message == WM_DPICHANGED_BEFOREPARENT || Message == WM_DPICHANGED_AFTERPARENT ||
			Message == WM_WINDOWPOSCHANGING || Message == WM_WINDOWPOSCHANGED || Message == WM_CREATE || Message == WM_NCCREATE ||
			Message == WM_SIZE || Message == WM_SHOWWINDOW;
	}

	void Record(char Phase, HWND Window, UINT Message, WPARAM W, LPARAM L, LRESULT Result) noexcept
	{
		if (!Relevant(Message))
			return;
		wchar_t Class[64]{};
		if (!GetClassNameW(Window, Class, 64) || std::wstring_view(Class) != TOOLBARCLASSNAMEW)
			return;
		const auto At = Count++;
		if (At >= Records.size())
			return;
		auto& R = Records[At];
		R = { Phase, Window, Message, W, L, Result, Dcl::Detail::TBarTestAccess::NativeState(Window), IsWindowVisible(Window) != FALSE, {} };
		if ((Message == WM_WINDOWPOSCHANGING || Message == WM_WINDOWPOSCHANGED) && L)
			R.Position = *reinterpret_cast<const WINDOWPOS*>(L);
	}

	static LRESULT CALLBACK Calling(int Code, WPARAM W, LPARAM L)
	{
		if (Code >= 0)
		{
			const auto& M = *reinterpret_cast<const CWPSTRUCT*>(L);
			Current->Record('C', M.hwnd, M.message, M.wParam, M.lParam, 0);
		}
		return CallNextHookEx(nullptr, Code, W, L);
	}

	static LRESULT CALLBACK Returning(int Code, WPARAM W, LPARAM L)
	{
		if (Code >= 0)
		{
			const auto& M = *reinterpret_cast<const CWPRETSTRUCT*>(L);
			Current->Record('R', M.hwnd, M.message, M.wParam, M.lParam, M.lResult);
		}
		return CallNextHookEx(nullptr, Code, W, L);
	}

public:
	TImageToolbarTrace()
	{
		IMAGE_CHECK(!Current);
		Current = this;
		CallingHook = SetWindowsHookExW(WH_CALLWNDPROC, Calling, nullptr, GetCurrentThreadId());
		ReturningHook = SetWindowsHookExW(WH_CALLWNDPROCRET, Returning, nullptr, GetCurrentThreadId());
		if (!CallingHook || !ReturningHook)
		{
			if (ReturningHook)
				CHECK(UnhookWindowsHookEx(ReturningHook));
			if (CallingHook)
				CHECK(UnhookWindowsHookEx(CallingHook));
			Current = nullptr;
			IMAGE_CHECK(false);
		}
	}

	~TImageToolbarTrace()
	{
		if (ReturningHook)
			CHECK(UnhookWindowsHookEx(ReturningHook));
		if (CallingHook)
			CHECK(UnhookWindowsHookEx(CallingHook));
		Current = nullptr;
	}

	static void Print(HWND Window, bool Grew)
	{
		const auto& Self = *Current;
		std::fprintf(stderr, "IMAGE_TOOLBAR_TRACE hwnd=%p grew=%d records=%zu overflow=%d\n", Window, Grew, Self.Count, Self.Count > Records.size());
		for (std::size_t I = 0; I < std::min(Self.Count, Records.size()); ++I)
		{
			const auto& R = Records[I];
			if (R.Window != Window)
				continue;
			std::fprintf(stderr,
				"IMAGE_TOOLBAR_MESSAGE ordinal=%zu phase=%c hwnd=%p message=%x name=%s w=%llx l=%llx result=%llx known=%d rebuilding=%d suppressed=%d native_match=%d visible=%d pos=%d,%d,%d,%d flags=%x\n",
				I, R.Phase, R.Window, R.Message, Name(R.Message), static_cast<unsigned long long>(R.W), static_cast<unsigned long long>(R.L),
				static_cast<unsigned long long>(R.Result), R.State.Known, R.State.Working, R.State.Suppressed, R.State.NativeWindowMatches, R.Visible,
				R.Position.x, R.Position.y, R.Position.cx, R.Position.cy, R.Position.flags);
		}
		IMAGE_CHECK(Self.Count <= Records.size());
	}
};
