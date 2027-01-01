#pragma once
#include <dcl/geometry.hpp>
#include <algorithm>
#include <cstdint>

namespace DclWorkbench
{
	inline Dcl::TLogicalSize FitClientToWorkArea(Dcl::TLogicalSize Requested, Dcl::TPixelSize WorkArea, Dcl::TPixelSize Frame, Dcl::TDpi Dpi)
	{
		const auto Width = static_cast<std::int64_t>(WorkArea.Width) - Frame.Width;
		const auto Height = static_cast<std::int64_t>(WorkArea.Height) - Frame.Height;
		if (Width <= 0 || Height <= 0)
			throw std::out_of_range("The monitor work area cannot contain the application frame.");
		return { std::min(Requested.Width, static_cast<int>(Width * 96 / Dpi.Value)),
			std::min(Requested.Height, static_cast<int>(Height * 96 / Dpi.Value)) };
	}
}
