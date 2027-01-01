#pragma once
#ifdef DCL_RUNTIME_INSTRUMENTED
#include <dcl/api.hpp>
#include <windows.h>

namespace Dcl::Detail
{
	// A private desktop cannot select a monitor with a particular DPI.
	// Override grid metrics for one test window without changing the desktop.
	struct TGridTestAccess
	{
		DCL_API static void SetScale(HWND Window, UINT Dpi);
	};
}
#endif
