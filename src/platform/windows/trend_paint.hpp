#pragma once
#include <dcl/windows_trend_graph.hpp>
#include "native_color.hpp"

namespace Dcl::Detail
{
	struct TTrendPaintAccess
	{
#ifdef DCL_RUNTIME_INSTRUMENTED
		DCL_API static std::size_t RetainedPixels(const TTrendGraph&);
		DCL_API static std::size_t RetainedPixels(const TTrendImage&);
		DCL_API static std::size_t CreatedDibs();
		DCL_API static std::size_t RetainedPixels(const TTrendRenderer&);
		DCL_API static bool HasScrollImage(const TTrendRenderer&);
		DCL_API static HBITMAP ReferenceBitmap(const TTrendRenderer&, std::size_t Slot);
#endif
		// An explicit environment permits contrast pixel checks without changing the user's desktop settings.
		DCL_API static void Paint(TTrendRenderer&, HDC, const RECT&, const TTrendHistory&, const TTrendStyle&, TDpi, const TNativeColorEnvironment&);
	};
}
