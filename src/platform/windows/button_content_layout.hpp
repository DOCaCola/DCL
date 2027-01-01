#pragma once
#include <dcl/windows_buttons.hpp>
#include <algorithm>

namespace Dcl::Detail
{
	struct TButtonContentLayout
	{
		TPixelPoint Icon;
		RECT Label;
	};

	inline TButtonContentLayout MeasureButtonContent(
		RECT Area, TButtonLayout Layout, TDpi Dpi, int Margin, int Spacing, TPixelSize Icon, TPixelSize Text)
	{
		const bool Horizontal = Layout == TButtonLayout::Left || Layout == TButtonLayout::Right;
		const bool After = Layout == TButtonLayout::Right || Layout == TButtonLayout::Bottom;
		const int Width = Area.right - Area.left, Height = Area.bottom - Area.top;
		const int Available = Horizontal ? Width : Height;
		const int IconLength = Horizontal ? Icon.Width : Icon.Height;
		const int RequestedText = Horizontal ? Text.Width : Text.Height;
		const auto Distances = LogicalToPixels(TLogicalSize{ std::max(0, Margin), Spacing }, Dpi);
		const int Gap = RequestedText && IconLength ? std::min(Distances.Height, std::max(0, Available - IconLength)) : 0;
		const int Lead = std::min(Available, Distances.Width);
		const int TextLength = std::min(RequestedText, std::max(0, Available - Lead - IconLength - Gap));
		const int Start = Margin < 0 ? std::max(0, (Available - IconLength - Gap - TextLength) / 2) : Lead;
		const int IconAt = Start + (After ? TextLength + Gap : 0);
		const int TextAt = std::min(Available, Start + (After ? 0 : IconLength + Gap));
		TButtonContentLayout Result{
			{ Area.left + (Horizontal ? IconAt : (Width - Icon.Width) / 2), Area.top + (Horizontal ? (Height - Icon.Height) / 2 : IconAt) }, Area
		};
		if (Horizontal)
		{
			Result.Label.left += TextAt;
			Result.Label.right = Result.Label.left + TextLength;
		}
		else
		{
			Result.Label.top += TextAt;
			Result.Label.bottom = Result.Label.top + TextLength;
		}
		return Result;
	}
} // namespace Dcl::Detail
