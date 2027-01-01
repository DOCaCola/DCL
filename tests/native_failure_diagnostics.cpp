#include "native_failure_diagnostics.hpp"
#include "window_image.hpp"
#include "desktop_policy.hpp"
#include <dbghelp.h>
#include <filesystem>
#include <fstream>
#include <cstdio>
#include <array>
#include <string_view>

namespace DclTests
{
	namespace
	{
		std::array<char, 1024> Utf8(const wchar_t* Text) noexcept
		{
			std::array<char, 1024> Result{};
			WideCharToMultiByte(CP_UTF8, 0, Text, -1, Result.data(), static_cast<int>(Result.size()), nullptr, nullptr);
			return Result;
		}

		void WindowDetails(const char* Label, HWND Window) noexcept
		{
			std::array<wchar_t, 256> Class{}, Caption{};
			GetClassNameW(Window, Class.data(), static_cast<int>(Class.size()));
			GetWindowTextW(Window, Caption.data(), static_cast<int>(Caption.size()));
			DWORD Pid = 0;
			const auto Thread = GetWindowThreadProcessId(Window, &Pid);
			const auto ClassText = Utf8(Class.data()), CaptionText = Utf8(Caption.data());
			std::fprintf(stderr,
				"WINDOW_DIAGNOSTIC %s hwnd=%p class=[%s] caption=[%s] pid=%lu tid=%lu visible=%d enabled=%d owner=%p parent=%p style=%llx\n", Label,
				Window, ClassText.data(), CaptionText.data(), Pid, Thread, IsWindowVisible(Window), IsWindowEnabled(Window),
				GetWindow(Window, GW_OWNER), GetParent(Window), static_cast<unsigned long long>(GetWindowLongPtrW(Window, GWL_STYLE)));
		}

		std::filesystem::path LogPath(const wchar_t* Kind, const wchar_t* Extension)
		{
			const auto Root = std::filesystem::path(DCL_TEST_LOG_ROOT) / L"native-failures";
			std::filesystem::create_directories(Root);
			return Root / (std::wstring(Kind) + L"-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()) + Extension);
		}

		void RootImageCrop(HDC Source, const RECT& Bounds, POINT Point)
		{
			constexpr int Width = 48, Height = 48;
			TImageBitmap Image(Width, Height);
			const RECT Target{ 0, 0, Width, Height };
			ImageRequire(FillRect(Image.Dc, &Target, GetSysColorBrush(COLOR_APPWORKSPACE)) != FALSE, "Diagnostic memory crop background");
			const POINT Origin{ Point.x - Bounds.left - 24, Point.y - Bounds.top - 24 };
			const RECT Wanted{ Origin.x, Origin.y, Origin.x + Width, Origin.y + Height },
				Available{ 0, 0, Bounds.right - Bounds.left, Bounds.bottom - Bounds.top };
			RECT Crop{};
			ImageRequire(IntersectRect(&Crop, &Wanted, &Available) != FALSE, "Diagnostic point belongs to root image");
			ImageRequire(BitBlt(Image.Dc, Crop.left - Origin.x, Crop.top - Origin.y, Crop.right - Crop.left, Crop.bottom - Crop.top, Source,
							 Crop.left, Crop.top, SRCCOPY) != FALSE,
				"Diagnostic memory crop copy");
			ImageRequire(GdiFlush() != FALSE, "Diagnostic memory crop synchronization");
			Image.Save(LogPath(L"grip-owned-render", L".bmp"));
		}

		struct TWindows
		{
			DWORD Child;
			unsigned ProbeTopLevels = 0, ProbeSessionWindows = 0;

			static BOOL CALLBACK Enumerate(HWND Window, LPARAM Data) noexcept
			{
				auto& State = *reinterpret_cast<TWindows*>(Data);
				const auto Child = State.Child;
				DWORD Pid = 0;
				GetWindowThreadProcessId(Window, &Pid);
				if (Pid == Child)
					WindowDetails("child top-level", Window);
				if (Pid == GetCurrentProcessId())
				{
					++State.ProbeTopLevels;
					WindowDetails("probe top-level", Window);
					std::array<wchar_t, 256> Caption{};
					GetWindowTextW(Window, Caption.data(), static_cast<int>(Caption.size()));
					if (std::wstring_view(Caption.data()) == L"DCL interactive test session")
						++State.ProbeSessionWindows;
					EnumChildWindows(
						Window,
						[](HWND ChildWindow, LPARAM) -> BOOL
						{
							WindowDetails("probe descendant", ChildWindow);
							return TRUE;
						},
						0);
				}
				return TRUE;
			}
		};

		void GuiThread(DWORD Thread, const char* Label) noexcept
		{
			GUITHREADINFO Info{};
			Info.cbSize = sizeof(Info);
			const auto Result = GetGUIThreadInfo(Thread, &Info);
			std::fprintf(stderr,
				"GUI_THREAD_DIAGNOSTIC %s tid=%lu result=%d error=%lu flags=%lx menu=%d move_size=%d popup=%d active=%p focus=%p capture=%p menu_owner=%p move_size_window=%p\n",
				Label, Thread, Result, Result ? 0 : GetLastError(), Info.flags, (Info.flags & GUI_INMENUMODE) != 0,
				(Info.flags & GUI_INMOVESIZE) != 0, (Info.flags & GUI_POPUPMENUMODE) != 0, Info.hwndActive, Info.hwndFocus, Info.hwndCapture,
				Info.hwndMenuOwner, Info.hwndMoveSize);
		}
	}

	void GripPixelFailure(
		HWND Plane, HWND Canvas, POINT Point, COLORREF WindowImagePixel, HRESULT Flush, HDC RootImage, const RECT& ImageBounds) noexcept
	{
		try
		{
			POINT Local = Point;
			ScreenToClient(Plane, &Local);
			RECT PlaneBounds{};
			ImageRequire(GetWindowRect(Plane, &PlaneBounds) != FALSE, "Diagnostic plane bounds");
			TImageBitmap PlaneImage(PlaneBounds.right - PlaneBounds.left, PlaneBounds.bottom - PlaneBounds.top);
			RenderOwnedWindow(Plane, PlaneImage, 2);
			const auto Pixel = PlaneImage.Pixel(Point.x - PlaneBounds.left, Point.y - PlaneBounds.top);
			const auto Hit = RootScopedHit(GetAncestor(Canvas, GA_ROOT), Point);
			std::fprintf(stderr,
				"GRIP_PIXEL_FAILURE window_image=%06lx plane_print=%06lx expected=%06lx flush=%08lx point=%ld,%ld plane_local=%ld,%ld plane=%p canvas=%p visible=%d hit_plane=%d hit_canvas=%d hit_canvas_child=%d\n",
				WindowImagePixel, Pixel, GetSysColor(COLOR_HIGHLIGHT), Flush, Point.x, Point.y, Local.x, Local.y, Plane, Canvas,
				IsWindowVisible(Plane), Hit == Plane, Hit == Canvas, IsChild(Canvas, Hit));
			WindowDetails("hit", Hit);
			WindowDetails("plane", Plane);
			WindowDetails("canvas", Canvas);
			const auto Parent = GetParent(Plane);
			unsigned Index = 0;
			for (auto Window = GetWindow(Parent, GW_CHILD); Window; Window = GetWindow(Window, GW_HWNDNEXT))
			{
				std::fprintf(stderr, "SIBLING_Z index=%u is_plane=%d contains_hit=%d clipsiblings=%d\n", Index++, Window == Plane,
					Window == Hit || IsChild(Window, Hit), (GetWindowLongPtrW(Window, GWL_STYLE) & WS_CLIPSIBLINGS) != 0);
				WindowDetails("plane sibling", Window);
			}
			EnumChildWindows(
				Canvas,
				[](HWND Window, LPARAM) -> BOOL
				{
					WindowDetails("canvas descendant", Window);
					return TRUE;
				},
				0);
			RootImageCrop(RootImage, ImageBounds, Point);
		}
		catch (const std::exception& Error)
		{
			std::fprintf(stderr, "GRIP_DIAGNOSTIC_ERROR %s\n", Error.what());
		}
	}

	void ChildProcessFailure(HANDLE Process, DWORD Pid, DWORD Thread, const wchar_t* Stage) noexcept
	{
		try
		{
			std::fprintf(stderr, "CHILD_SNAPSHOT stage=[%ls] pid=%lu tid=%lu test_pid=%lu\n", Stage, Pid, Thread, GetCurrentProcessId());
			TWindows Windows{ Pid };
			EnumWindows(TWindows::Enumerate, reinterpret_cast<LPARAM>(&Windows));
			std::fprintf(stderr, "PROBE_WINDOW_SUMMARY top_levels=%u test_session_windows=%u\n", Windows.ProbeTopLevels, Windows.ProbeSessionWindows);
			GuiThread(Thread, "child");
			GuiThread(GetCurrentThreadId(), "probe");
			const auto Path = LogPath(L"designer", L".dmp");
			const auto File = CreateFileW(Path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
			if (File == INVALID_HANDLE_VALUE)
				throw std::runtime_error("Dump file create failed");
			const auto Result = MiniDumpWriteDump(Process, Pid, File,
				static_cast<MINIDUMP_TYPE>(MiniDumpWithThreadInfo | MiniDumpWithHandleData | MiniDumpWithUnloadedModules), nullptr, nullptr, nullptr);
			const auto Error = Result ? 0 : GetLastError();
			CloseHandle(File);
			std::fprintf(stderr, "CHILD_MINIDUMP result=%d error=%lu file=[%ls]\n", Result, Error, Path.c_str());
		}
		catch (const std::exception& Error)
		{
			std::fprintf(stderr, "CHILD_DIAGNOSTIC_ERROR %s\n", Error.what());
		}
	}
}

#include "termination_capture.inc"
