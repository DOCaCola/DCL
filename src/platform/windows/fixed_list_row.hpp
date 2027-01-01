#pragma once
#include <dcl/geometry.hpp>
#include <windows.h>
#include <algorithm>

namespace Dcl::Detail
{
	// The same device-pixel metrics position the leading artwork, its hit target and the label.
	struct TFixedListRowMetrics
	{
		int Padding;
		SIZE Artwork;
		int Height;

		static TFixedListRowMetrics Measure(TDpi Dpi, int TextHeight, SIZE ArtworkSize)
		{
			const int RowPadding = LogicalToPixels(TLogicalSize{ 2, 2 }, Dpi).Height;
			const int Content = (std::max)(TextHeight, static_cast<int>(ArtworkSize.cy));
			return { RowPadding, ArtworkSize, Content + 2 * RowPadding };
		}

		RECT LeadingBounds(RECT Row) const noexcept
		{
			Row.right = (std::min)(Row.right, Row.left + 2 * Padding + Artwork.cx);
			return Row;
		}

		RECT ArtworkBounds(const RECT& Row) const noexcept
		{
			const LONG Left = Row.left + Padding;
			const LONG Top = Row.top + (Row.bottom - Row.top - Artwork.cy) / 2;
			return { Left, Top, Left + Artwork.cx, Top + Artwork.cy };
		}

		RECT TextBounds(RECT Row) const noexcept
		{
			Row.left = LeadingBounds(Row).right + Padding;
			Row.right -= Padding;
			return Row;
		}
	};
} // namespace Dcl::Detail
