#pragma once
#include "desktop_policy.hpp"
#include <array>
#include <filesystem>
#include <stdexcept>
#include <dwmapi.h>
#include <fstream>
#include "window_image.hpp"

namespace DclTests
{
	inline void WindowCaptureRequire(bool Value, const char* Message)
	{
		if (!Value)
			throw std::runtime_error(Message);
	}

	inline void CheckGhostFramePixels(HWND Root, HWND Ghost)
	{
		RECT R{};
		WindowCaptureRequire(IsWindowVisible(Ghost) && GetWindowRect(Ghost, &R), "Visible ghost screen rectangle");
		const TWindowImage Image(Root, Ghost);
		const auto Highlight = GetSysColor(COLOR_HIGHLIGHT);
		const LONG X = (R.left + R.right) / 2, Y = (R.top + R.bottom) / 2;
		for (const auto P : std::array<POINT, 4>{ { { R.left, Y }, { R.right - 1, Y }, { X, R.top }, { X, R.bottom - 1 } } })
		{
			const auto Actual = Image.PixelAtScreen(P);
			std::printf("GHOST_FRAME_PIXEL point=%ld,%ld actual=%06lx highlight=%06lx\n", P.x, P.y, Actual, Highlight);
			if (Actual != Highlight)
				Image.Report(Ghost, "splitter ghost edge", P);
			WindowCaptureRequire(Actual == Highlight, "Ghost candidate edge uses system highlight");
		}
		const auto AdjacentPoints = R.right - R.left < R.bottom - R.top ? std::array<POINT, 2>{ { { R.left - 1, Y }, { R.right, Y } } }
																		: std::array<POINT, 2>{ { { X, R.top - 1 }, { X, R.bottom } } };
		for (const auto P : AdjacentPoints)
		{
			const auto Adjacent = Image.PixelAtScreen(P);
			std::printf("GHOST_ADJACENT_PIXEL point=%ld,%ld actual=%06lx highlight=%06lx\n", P.x, P.y, Adjacent, Highlight);
			if (Adjacent == CLR_INVALID || Adjacent == Highlight)
				Image.Report(Ghost, "splitter ghost adjacent", P);
			WindowCaptureRequire(Adjacent != CLR_INVALID && Adjacent != Highlight, "Ghost frame contrasts with adjacent pane");
		}
	}

	inline RECT CaptureWorkArea(HWND Window)
	{
		MONITORINFOEXW Monitor{};
		Monitor.cbSize = sizeof(Monitor);
		WindowCaptureRequire(GetMonitorInfoW(MonitorFromWindow(Window, MONITOR_DEFAULTTONEAREST), &Monitor) != FALSE, "Capture monitor work area");
		std::printf("CAPTURE_MONITOR hwnd=%p monitor=[%ls] work=%ld,%ld,%ld,%ld%c", Window, Monitor.szDevice, Monitor.rcWork.left, Monitor.rcWork.top,
			Monitor.rcWork.right, Monitor.rcWork.bottom, 10);
		return Monitor.rcWork;
	}

	inline void PlaceCaptureRoot(Dcl::TWinControl& Window, int Left, int Top, int Width, int Height)
	{
		const auto Work = CaptureWorkArea(Window.GetHandle());
		WindowCaptureRequire(Width <= Work.right - Work.left && Height <= Work.bottom - Work.top, "Capture root fits monitor work area");
		WindowCaptureRequire(
			SetWindowPos(Window.GetHandle(), nullptr, std::clamp(Left, static_cast<int>(Work.left), static_cast<int>(Work.right) - Width),
				std::clamp(Top, static_cast<int>(Work.top), static_cast<int>(Work.bottom) - Height), Width, Height,
				SWP_NOZORDER | SWP_NOACTIVATE) != FALSE,
			"Capture root native placement");
	}

	inline void RequireCaptureContainment(HWND Window)
	{
		const auto Work = CaptureWorkArea(Window);
		RECT Bounds{};
		WindowCaptureRequire(GetWindowRect(Window, &Bounds) != FALSE, "Capture root bounds");
		WindowCaptureRequire(Bounds.left >= Work.left && Bounds.top >= Work.top && Bounds.right <= Work.right && Bounds.bottom <= Work.bottom,
			"Captured root contained in monitor work area");
	}

	inline void CaptureWindowScene(const Dcl::TWinControl& RootControl, HWND Dialog, const std::filesystem::path& Path, bool NativePopup = false,
		HWND ComboSource = nullptr, bool Save = true, void (*BeforePrint)(HWND, bool) = nullptr, bool SideBySide = false)
	{
		const auto Root = RootControl.GetHandle();
		DWORD RootPid = 0;
		const auto RootThread = GetWindowThreadProcessId(Root, &RootPid);
		WindowCaptureRequire(IsWindowVisible(Root) && IsWindowVisible(Dialog), "Visible owned-window scene");
		DWORD DialogPid = 0;
		const auto DialogThread = GetWindowThreadProcessId(Dialog, &DialogPid);
		WindowCaptureRequire(DialogPid == RootPid && DialogThread == RootThread, "Exact scene process and UI thread");
		if (NativePopup)
		{
			wchar_t Class[32]{};
			GUITHREADINFO Info{ sizeof(Info) };
			WindowCaptureRequire(GetClassNameW(Dialog, Class, 32) && std::wstring_view(Class) == L"#32768" && RootThread == GetCurrentThreadId() &&
					GetGUIThreadInfo(RootThread, &Info) && Info.hwndMenuOwner == Root && (Info.flags & GUI_POPUPMENUMODE),
				"Exact native popup scene owner");
		}
		else if (ComboSource)
		{
			COMBOBOXINFO Info{ sizeof(Info) };
			WindowCaptureRequire(GetComboBoxInfo(ComboSource, &Info) && Info.hwndCombo == ComboSource && Info.hwndList == Dialog &&
					GetAncestor(ComboSource, GA_ROOT) == Root,
				"Exact native combo-list scene source");
		}
		else
		{
			auto Owner = Dialog;
			while (Owner && Owner != Root)
				Owner = GetWindow(Owner, GW_OWNER);
			WindowCaptureRequire(Owner == Root, "Exact modeless/modal scene owner");
		}
		RECT RootBounds{}, DialogBounds{}, Scene{};
		WindowCaptureRequire(GetWindowRect(Root, &RootBounds) && GetWindowRect(Dialog, &DialogBounds), "Native render-coordinate bounds");
		UnionRect(&Scene, &RootBounds, &DialogBounds);
		constexpr int CanvasGap = 16;
		const auto Width = SideBySide
			? (RootBounds.right - RootBounds.left) + (Dialog == Root ? 0 : CanvasGap + DialogBounds.right - DialogBounds.left)
			: Scene.right - Scene.left;
		const auto Height =
			SideBySide ? std::max(RootBounds.bottom - RootBounds.top, DialogBounds.bottom - DialogBounds.top) : Scene.bottom - Scene.top;
		WindowCaptureRequire(Width > 0 && Height > 0, "Positive owned scene dimensions");
		TImageBitmap Output(Width, Height);
		const RECT Background{ 0, 0, Width, Height };
		WindowCaptureRequire(FillRect(Output.Dc, &Background, GetSysColorBrush(COLOR_APPWORKSPACE)) != FALSE, "Neutral owned scene background");
		const std::array Windows{ Root, Dialog == Root ? nullptr : Dialog };
		for (const auto Window : Windows)
		{
			if (!Window)
				continue;
			if (BeforePrint)
				BeforePrint(Window, false);
			PaintPendingScene(Window);
			RECT Bounds{};
			WindowCaptureRequire(GetWindowRect(Window, &Bounds), "Owned source render bounds");
			const auto& Expected = Window == Root ? RootBounds : DialogBounds;
			WindowCaptureRequire(EqualRect(&Bounds, &Expected), "Owned scene geometry unchanged by pending paint");
			const int W = Bounds.right - Bounds.left, H = Bounds.bottom - Bounds.top;
			WindowCaptureRequire(W > 0 && H > 0, "Positive owned source dimensions");
			TImageBitmap Source(W, H);
			if (BeforePrint)
				BeforePrint(Window, true);
			RequireCaptureContainment(Window);
			RenderOwnedWindow(Window, Source, 0);
			RECT After{};
			WindowCaptureRequire(GetWindowRect(Window, &After) && EqualRect(&After, &Expected), "Owned scene geometry unchanged by render");
			const auto State = SaveDC(Output.Dc);
			WindowCaptureRequire(State != 0, "Owned scene DC state");
			const auto Region = CreateRectRgn(0, 0, 0, 0);
			WindowCaptureRequire(Region != nullptr, "Owned source native region");

			struct TState
			{
				HDC Dc;
				int State;
				HRGN Region;

				~TState()
				{
					RestoreDC(Dc, State);
					DeleteObject(Region);
				}
			} Restore{ Output.Dc, State, Region };

			if (GetWindowRgn(Window, Region) == ERROR)
				WindowCaptureRequire(SetRectRgn(Region, 0, 0, W, H), "Rectangular native source");
			const int X = SideBySide ? (Window == Root ? 0 : RootBounds.right - RootBounds.left + CanvasGap) : Bounds.left - Scene.left;
			const int Y = SideBySide ? 0 : Bounds.top - Scene.top;
			WindowCaptureRequire(OffsetRgn(Region, X, Y) != ERROR && SelectClipRgn(Output.Dc, Region) != ERROR, "Owned source clipping");
			WindowCaptureRequire(BitBlt(Output.Dc, X, Y, W, H, Source.Dc, 0, 0, SRCCOPY) != FALSE, "Owned memory scene composition");
			wchar_t Class[64]{};
			GetClassNameW(Window, Class, 64);
			std::printf("OWNED_SCENE_SOURCE hwnd=%p class=[%ls] root=%p owner=%p bounds=%ld,%ld,%ld,%ld method=PrintWindow flags=0 dpi=%u", Window,
				Class, Root, GetWindow(Window, GW_OWNER), Bounds.left, Bounds.top, Bounds.right, Bounds.bottom, GetDpiForWindow(Window));
			std::fputc(10, stdout);
		}
		WindowCaptureRequire(GdiFlush() != FALSE, "Owned scene DIB synchronization");
		if (Save)
			Output.Save(Path);
		std::printf("OWNED_RENDER_SCENE path=[%ls] root=%p dialog=%p bounds=%ld,%ld,%ld,%ld side_by_side=%d output=%d,%d", Path.c_str(), Root, Dialog,
			Scene.left, Scene.top, Scene.right, Scene.bottom, SideBySide, Width, Height);
		std::fputc(10, stdout);
	}
}
