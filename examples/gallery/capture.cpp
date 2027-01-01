#include "shell.hpp"
#include <objidl.h>
#include <gdiplus.h>
#include <thread>

namespace Gallery
{
	int OnPrivateDesktop(const std::function<int()>& work)
	{
		const auto name = L"DclGallery" + std::to_wstring(GetCurrentProcessId());
		const auto desktop = CreateDesktopW(name.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
		if (!desktop)
			throw std::system_error(GetLastError(), std::system_category(), "Create Gallery desktop");
		std::exception_ptr failure;
		int result = 0;
		std::thread worker(
			[&]
			{
				try
				{
					if (!SetThreadDesktop(desktop))
						throw std::system_error(GetLastError(), std::system_category(), "Attach Gallery desktop");
					// The desktop receives no input of its own, but a new thread starts with the keys and mouse buttons that are held
					// at that moment. Posted keys depend on that state: an open menu ignores them while the left button is down, and
					// Shift or Ctrl changes the character they type.
					BYTE released[256]{};
					if (!SetKeyboardState(released))
						throw std::system_error(GetLastError(), std::system_category(), "Release Gallery keys");
					result = work();
				}
				catch (...)
				{
					failure = std::current_exception();
				}
			});
		worker.join();
		CloseDesktop(desktop);
		if (failure)
			std::rethrow_exception(failure);
		return result;
	}

	void Capture(HWND window, const std::filesystem::path& path)
	{
		RedrawWindow(window, nullptr, nullptr, RDW_UPDATENOW | RDW_ALLCHILDREN);
		RECT rect{};
		GetWindowRect(window, &rect);
		const auto dc = GetDC(window);
		const auto bitmap = CreateCompatibleBitmap(dc, rect.right - rect.left, rect.bottom - rect.top);
		const auto memory = CreateCompatibleDC(dc);
		ReleaseDC(window, dc);
		const auto old = SelectObject(memory, bitmap);
		const auto printed = PrintWindow(window, memory, 0) && GdiFlush();
		SelectObject(memory, old);
		DeleteDC(memory);
		Gdiplus::GdiplusStartupInput input;
		ULONG_PTR token{};
		const auto status = Gdiplus::GdiplusStartup(&token, &input, nullptr);
		bool saved = false;
		if (status == Gdiplus::Ok)
		{
			if (printed)
			{
				Gdiplus::Bitmap image(bitmap, nullptr);
				constexpr CLSID png{ 0x557cf406, 0x1a04, 0x11d3, { 0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e } };
				saved = image.Save(path.c_str(), &png) == Gdiplus::Ok;
			}
			Gdiplus::GdiplusShutdown(token);
		}
		DeleteObject(bitmap);
		if (!saved)
			throw std::runtime_error("Failed to capture Gallery window: " + path.string());
	}
} // namespace Gallery
