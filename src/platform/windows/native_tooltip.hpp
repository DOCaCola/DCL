#pragma once
#include <windows.h>
#include <commctrl.h>
#include <system_error>

namespace Dcl::Detail
{
	// A passive tooltip belongs to the control tracking it. Shutdown broadcasts can
	// address the tooltip directly, even though it has no independent close action.
	inline LRESULT CALLBACK PassiveTipProc(HWND Window, UINT Message, WPARAM Word, LPARAM Data, UINT_PTR Id, DWORD_PTR Ref)
	{
		if (Message == WM_CLOSE)
			return 0;
		if (Message == WM_NCDESTROY)
		{
			if (Ref)
				*reinterpret_cast<HWND*>(Ref) = nullptr;
			RemoveWindowSubclass(Window, PassiveTipProc, Id);
		}
		return DefSubclassProc(Window, Message, Word, Data);
	}

	inline void AttachPassiveTip(HWND Window, HWND* Stored = nullptr)
	{
		if (!SetWindowSubclass(Window, PassiveTipProc, 1, reinterpret_cast<DWORD_PTR>(Stored)))
			throw std::system_error(GetLastError(), std::system_category(), "Subclass tracking tooltip");
	}
}
