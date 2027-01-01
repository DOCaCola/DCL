#pragma once
#include <dcl/geometry.hpp>
#include <windows.h>

namespace Dcl::Detail
{
	inline RECT PixelBoundsToRect(TPixelBounds Bounds)
	{
		return { Bounds.Left, Bounds.Top, Bounds.Left + Bounds.Width, Bounds.Top + Bounds.Height };
	}

	DCL_API TPixelSize FormOuterPixelSize(TLogicalSize ClientSize, TDpi Dpi, DWORD Style, DWORD ExtendedStyle, bool HasMenu);
}
