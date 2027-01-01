#pragma once
#include <windows.h>
#include <exception>
#include <functional>
#include <optional>
#include <string>
#include <system_error>
#include <thread>
#include "fixture_groups.hpp"

namespace DclTests
{
	// Runs Work on a thread attached to a private desktop of the test process.
	// Windows on that desktop are out of reach of accessibility clients and hooks
	// running on the user's desktop, so process-wide resource counts and provider
	// residue only reflect what the test itself created and released. Returns the
	// result of Work. Pooled fixtures hold thread-bound UI contexts, so the pools
	// are released on the calling thread before Work and on the worker after it.
	inline int OnPrivateDesktop(const std::function<int()>& Work)
	{
		const auto Name = L"DclTests" + std::to_wstring(GetCurrentProcessId());
		const auto Desktop = CreateDesktopW(Name.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
		if (!Desktop)
			throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "CreateDesktopW");
		int Result = 0;
		std::exception_ptr Failure;
		TFixtureGroups::ReleaseAll();
		std::thread Worker(
			[&]
			{
				try
				{
					if (!SetThreadDesktop(Desktop))
						throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "SetThreadDesktop");
					// A new input queue inherits held keys and mouse buttons. No physical
					// key-up reaches this desktop to release them before posted input.
					BYTE Released[256]{};
					if (!SetKeyboardState(Released))
						throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "SetKeyboardState");
					Result = Work();
					TFixtureGroups::ReleaseAll();
				}
				catch (...)
				{
					Failure = std::current_exception();
				}
			});
		// COM uses posted and sent messages on the original thread while a UIA client queries the private desktop.
		std::optional<int> QuitCode;
		const HANDLE Thread = Worker.native_handle();
		while (MsgWaitForMultipleObjectsEx(1, &Thread, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE) == WAIT_OBJECT_0 + 1)
		{
			MSG Message{};
			while (PeekMessageW(&Message, nullptr, 0, 0, PM_REMOVE))
			{
				if (Message.message == WM_QUIT)
				{
					QuitCode = static_cast<int>(Message.wParam);
					continue;
				}
				TranslateMessage(&Message);
				DispatchMessageW(&Message);
			}
		}
		Worker.join();
		if (QuitCode)
			PostQuitMessage(*QuitCode);
		CloseDesktop(Desktop);
		if (Failure)
			std::rethrow_exception(Failure);
		return Result;
	}
}
