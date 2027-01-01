#pragma once
#include <windows.h>
#include <exception>
#include <stdexcept>

namespace Dcl::Detail
{
	[[noreturn]] inline void NativeCleanupFailure() noexcept
	{
		OutputDebugStringW(L"DCL: native cleanup failed; object associations cannot be freed safely.\n");
		std::terminate();
	}

	class TNativeThreadAffinity final
	{
	public:
		void Check(const char* Message) const
		{
			if (Thread_ != GetCurrentThreadId())
				throw std::logic_error(Message);
		}

		void RequireCleanup() const noexcept
		{
			if (Thread_ != GetCurrentThreadId())
				NativeCleanupFailure();
		}

	private:
		const DWORD Thread_ = GetCurrentThreadId();
	};
}
