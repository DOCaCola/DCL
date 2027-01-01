#pragma once
#include <dcl/geometry.hpp>
#include <algorithm>
#include <climits>
#include <stdexcept>

namespace Dcl::Detail
{
	inline int GridLengthPixels(int Value, TDpi Dpi)
	{
		return LogicalToPixels(TLogicalSize{ Value, 0 }, Dpi).Width;
	}

	inline int GridOffset(int Pixels, TDpi Dpi)
	{
		return PixelsToLogical(TPixelSize{ Pixels, 0 }, Dpi).Width;
	}

	// A compact row: the font height, a one-pixel line and a small text margin above and below.
	inline int GridRowHeightPixels(int FontHeightPixels, TDpi Dpi)
	{
		return FontHeightPixels + GridLengthPixels(4, Dpi);
	}

	inline int GridScrollPixels(int Offset, TDpi Dpi, int ExtentPixels, int ClientHeightPixels)
	{
		return std::clamp(GridLengthPixels(Offset, Dpi), 0, std::max(0, ExtentPixels - ClientHeightPixels));
	}

	inline int GridRefreshScrollOffset(int Offset, TDpi Dpi, int RowDisplacement, int RowHeightPixels)
	{
		if (!RowDisplacement)
			return Offset;
		const auto Pixels = static_cast<std::int64_t>(GridLengthPixels(Offset, Dpi)) + static_cast<std::int64_t>(RowDisplacement) * RowHeightPixels;
		if (Pixels < 0 || Pixels > INT_MAX)
			throw std::out_of_range("Property grid row anchor exceeds native scrolling range.");
		return GridOffset(static_cast<int>(Pixels), Dpi);
	}
}
