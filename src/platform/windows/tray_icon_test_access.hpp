#pragma once
#include <dcl/api.hpp>
#include <windows.h>
#include <shellapi.h>

namespace Dcl::Detail
{
	// The shell owns notification icons outside the process. Hidden tests capture its
	// requests here so they can verify registration and callbacks without displaying icons or balloons.
	struct TTrayIconTestAccess
	{
		using TNotify = BOOL(WINAPI*)(DWORD, PNOTIFYICONDATAW);
		using TBounds = HRESULT(WINAPI*)(const NOTIFYICONIDENTIFIER*, RECT*);
		DCL_API static void Drain();
		DCL_API static void SetShellCalls(TNotify, TBounds) noexcept;
	};
} // namespace Dcl::Detail
