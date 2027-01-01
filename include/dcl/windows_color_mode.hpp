#pragma once
#include <dcl/api.hpp>
#include <windows.h>

namespace Dcl
{
	enum class TColorMode
	{
		Light,
		Dark,
		System
	};
	// Native drawing uses these colors and borrowed brushes for Win32 COLOR_* indices.
	DCL_API COLORREF SystemColor(int Index) noexcept;
	DCL_API HBRUSH SystemColorBrush(int Index);
	// True while the application presents the dark palette; false in high contrast. Already current in PresentationChanged.
	DCL_API bool IsDarkModeEnabled() noexcept;
}
