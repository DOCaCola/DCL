#pragma once
#include "../designer/app/probe_ready.hpp"
#include <windows.h>
#include "desktop_policy.hpp"
#include "scoped_keyboard_state.hpp"
#include <string>
#include <system_error>
#include <stdexcept>
#include <chrono>
#include <cstdio>

namespace DclTests
{
	class TProcessReady
	{
	public:
		explicit TProcessReady(bool Enabled)
		{
			if (Enabled)
			{
				SECURITY_ATTRIBUTES Security{ sizeof(Security), nullptr, TRUE };
				Event_ = CreateEventW(&Security, FALSE, FALSE, nullptr);
				if (!Event_)
					throw std::system_error(GetLastError(), std::system_category(), "CreateEvent probe readiness");
			}
		}

		~TProcessReady() noexcept
		{
			if (Event_ && !CloseHandle(Event_))
				std::terminate();
		}

		TProcessReady(const TProcessReady&) = delete;
		TProcessReady& operator=(const TProcessReady&) = delete;

		HANDLE Get() const noexcept
		{
			return Event_;
		}

		std::wstring Argument() const
		{
			return std::wstring(DclDesigner::ProbeReadySwitch) + std::to_wstring(reinterpret_cast<std::uintptr_t>(Event_));
		}

		void Reset() const
		{
			if (!ResetEvent(Event_))
				throw std::system_error(GetLastError(), std::system_category(), "ResetEvent probe readiness");
		}

		void Wait(HANDLE Process, DWORD Timeout = 5000) const
		{
			const HANDLE Handles[]{ Event_, Process };
			const auto Result = WaitForMultipleObjects(2, Handles, FALSE, Timeout);
			if (Result == WAIT_OBJECT_0)
				return;
			if (Result == WAIT_OBJECT_0 + 1)
				throw std::runtime_error("Child exited before readiness acknowledgement.");
			if (Result == WAIT_TIMEOUT)
				throw std::runtime_error("Readiness acknowledgement deadline exceeded.");
			throw std::system_error(GetLastError(), std::system_category(), "WaitForMultipleObjects probe readiness");
		}

	private:
		HANDLE Event_ = nullptr;
	};
}
