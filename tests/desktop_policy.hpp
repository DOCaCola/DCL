#pragma once
#include <dcl/windows.hpp>
#include <windows.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <array>
#include <atomic>
#include <mutex>
#include <thread>
#include <cstdio>
#include <string_view>
#include <stdexcept>
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <system_error>
#include <utility>
#include "desktop_boundary.hpp"
#include "window_paint_trace.hpp"
#include "native_callback.hpp"
#include "test_message_wait.hpp"

namespace DclTests
{
	enum class TDesktopPolicy
	{
		Hidden,
		Visible,
		VisibleNoActivate
	};

	inline void ApplyDesktop(HWND Window, TDesktopPolicy Policy)
	{
		const auto Style = GetWindowLongPtrW(Window, GWL_EXSTYLE);
		if (!(Style & WS_EX_NOACTIVATE))
		{
			SetLastError(0);
			if (!SetWindowLongPtrW(Window, GWL_EXSTYLE, Style | WS_EX_NOACTIVATE) && GetLastError())
				throw std::system_error(GetLastError(), std::system_category(), "SetWindowLongPtrW");
		}
		if (GetWindowThreadProcessId(Window, nullptr) == GetCurrentThreadId())
			SetActiveWindow(Window);
		if ((IsWindowVisible(Window) != FALSE) != (Policy != TDesktopPolicy::Hidden))
			throw std::logic_error("Unexpected fixture visibility");
	}

	inline void RealizeHost(Dcl::TForm& Form, TDesktopPolicy Policy)
	{
		if (Policy == TDesktopPolicy::Hidden)
		{
			Form.Visible = false;
			Form.Realize();
		}
		else
			Form.Show(SW_SHOWNOACTIVATE);
		ApplyDesktop(Form.GetHandle(), Policy);
	}

	inline TDesktopPolicy HostVisibility = TDesktopPolicy::Hidden;

	inline void ShowHost(Dcl::TForm& Form)
	{
		RealizeHost(Form, HostVisibility);
	}

	inline HWND RootScopedHit(HWND Root, POINT ScreenPoint)
	{
		if (!IsWindowVisible(Root))
			throw std::runtime_error("Root-scoped hit requires a visible root.");
		RECT Bounds{};
		if (!GetWindowRect(Root, &Bounds))
			throw std::runtime_error("Root-scoped native rectangle.");
		if (!PtInRect(&Bounds, ScreenPoint))
			return nullptr;
		for (auto Child = GetWindow(Root, GW_CHILD); Child; Child = GetWindow(Child, GW_HWNDNEXT))
		{
			if (!IsWindowVisible(Child) || !IsWindowEnabled(Child))
				continue;
			RECT R{};
			if (!GetWindowRect(Child, &R))
				throw std::runtime_error("Child hit rectangle.");
			if (!PtInRect(&R, ScreenPoint))
				continue;
			const auto Region = CreateRectRgn(0, 0, 0, 0);
			if (!Region)
				throw std::runtime_error("Child hit region allocation.");
			const auto Kind = GetWindowRgn(Child, Region);
			const bool InRegion = Kind == ERROR || PtInRegion(Region, ScreenPoint.x - R.left, ScreenPoint.y - R.top);
			if (!DeleteObject(Region))
				throw std::runtime_error("Child hit region cleanup.");
			if (!InRegion)
				continue;
			const auto Hit = SendMessageW(Child, WM_NCHITTEST, 0, MAKELPARAM(ScreenPoint.x, ScreenPoint.y));
			if (Hit == HTTRANSPARENT || Hit == HTNOWHERE)
				continue;
			return RootScopedHit(Child, ScreenPoint);
		}
		return Root;
	}
}
