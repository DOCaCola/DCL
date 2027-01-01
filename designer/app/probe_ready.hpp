#pragma once
// Private inherited-event protocol for production process probes.
#include <windows.h>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <system_error>
#include <stdexcept>

namespace DclDesigner
{
	inline constexpr std::wstring_view ProbeReadySwitch = L"--dcl-test-ready-event=";

	class TProbeReadyEvent
	{
	public:
		explicit TProbeReadyEvent(std::wstring_view CommandLine)
		{
			const auto Position = CommandLine.find(ProbeReadySwitch);
			if (Position == CommandLine.npos)
			{
				return;
			}
			auto Digits = CommandLine.substr(Position + ProbeReadySwitch.size());
			const auto End = Digits.find_first_of(L" \t");
			Digits = Digits.substr(0, End);
			std::uintptr_t Value = 0;
			if (Digits.empty())
				throw std::invalid_argument("Missing probe event handle.");
			for (const auto Digit : Digits)
			{
				if (Digit < L'0' || Digit > L'9' || Value > ((std::numeric_limits<std::uintptr_t>::max)() - static_cast<unsigned>(Digit - L'0')) / 10)
				{
					throw std::invalid_argument("Invalid probe event handle.");
				}
				Value = Value * 10 + static_cast<unsigned>(Digit - L'0');
			}
			Handle_ = reinterpret_cast<HANDLE>(Value);
			DWORD Flags = 0;
			if (!Handle_ || !GetHandleInformation(Handle_, &Flags) || !SetHandleInformation(Handle_, HANDLE_FLAG_INHERIT, 0))
			{
				throw std::system_error(GetLastError(), std::system_category(), "Probe event inheritance");
			}
		}

		~TProbeReadyEvent() noexcept
		{
			if (Handle_ && !CloseHandle(Handle_))
				std::terminate();
		}

		TProbeReadyEvent(const TProbeReadyEvent&) = delete;
		TProbeReadyEvent& operator=(const TProbeReadyEvent&) = delete;

		HANDLE Get() const noexcept
		{
			return Handle_;
		}

		static void Signal(HANDLE Event) noexcept
		{
			if (Event && !SetEvent(Event))
			{
				std::terminate();
			}
		}

	private:
		HANDLE Handle_ = nullptr;
	};
}
