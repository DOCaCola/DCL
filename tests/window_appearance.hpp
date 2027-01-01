#pragma once
#include <windows.h>
#include <functional>
#include <exception>
#include <stdexcept>
#include <system_error>
#include "test_message_wait.hpp"

namespace DclTests
{
	class TWindowAppearance
	{
	public:
		TWindowAppearance(
			HANDLE Process, DWORD Pid, std::function<bool()> Predicate, DWORD First = EVENT_OBJECT_SHOW, DWORD Last = EVENT_OBJECT_NAMECHANGE)
			: Process_(Process)
			, Pid_(Pid)
			, Predicate_(std::move(Predicate))
		{
			if (Current_)
				throw std::logic_error("Nested window appearance observation.");
			Current_ = this;
			Hook_ = SetWinEventHook(First, Last, nullptr, Changed, Pid, 0, WINEVENT_OUTOFCONTEXT);
			if (!Hook_)
			{
				Current_ = nullptr;
				throw std::system_error(GetLastError(), std::system_category(), "SetWinEventHook");
			}
		}

		~TWindowAppearance() noexcept
		{
			if (!UnhookWinEvent(Hook_))
				std::terminate();
			Current_ = nullptr;
		}

		DWORD GetEvent() const noexcept
		{
			return Event_;
		}

		void Wait(DWORD Milliseconds = 5000)
		{
			const auto Deadline = GetTickCount64() + Milliseconds;
			if (Predicate_())
				return;
			while (!Found_)
			{
				const auto Now = GetTickCount64();
				if (Now >= Deadline)
					throw std::runtime_error("Window appearance deadline exceeded.");
				const auto Result = WaitWithTestMessages(Process_, static_cast<DWORD>(Deadline - Now));
				if (Error_)
					std::rethrow_exception(Error_);
				if (Found_)
					return;
				if (Result == WAIT_OBJECT_0)
					throw std::runtime_error("Child exited before expected window appeared.");
				if (Result == WAIT_TIMEOUT)
					throw std::runtime_error("Window appearance deadline exceeded.");
				if (Result != WAIT_OBJECT_0 + 1)
					throw std::system_error(GetLastError(), std::system_category(), "MsgWaitForMultipleObjectsEx");
			}
		}

	private:
		static void CALLBACK Changed(HWINEVENTHOOK, DWORD Event, HWND Window, LONG, LONG, DWORD, DWORD) noexcept
		{
			auto& Self = *Current_;
			DWORD Pid = 0;
			GetWindowThreadProcessId(Window, &Pid);
			if (Self.Pid_ && Self.Pid_ != Pid)
				return;
			Self.Event_ = Event;
			try
			{
				Self.Found_ = Self.Predicate_();
			}
			catch (...)
			{
				Self.Error_ = std::current_exception();
			}
		}

		inline static thread_local TWindowAppearance* Current_ = nullptr;
		HANDLE Process_;
		DWORD Pid_;
		DWORD Event_ = 0;
		std::function<bool()> Predicate_;
		HWINEVENTHOOK Hook_ = nullptr;
		bool Found_ = false;
		std::exception_ptr Error_;
	};
}
