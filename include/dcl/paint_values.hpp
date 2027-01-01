#pragma once
#include <dcl/api.hpp>
#include <dcl/color.hpp>
#include <cstdint>

namespace Dcl
{
	enum class TPenStyle
	{
		Solid,
		Dash,
		Dot,
		DashDot,
		DashDotDot,
		Clear,
		InsideFrame
	};
	enum class TPenMode
	{
		Black,
		NotMerge,
		MaskNotPen,
		NotCopy,
		MaskPenNot,
		Not,
		ExclusiveOr,
		NotMask,
		Mask,
		NotExclusiveOr,
		Nop,
		MergeNotPen,
		Copy,
		MergePenNot,
		Merge,
		White
	};
	enum class TBrushStyle
	{
		Solid,
		Clear,
		Horizontal,
		Vertical,
		FDiagonal,
		BDiagonal,
		Cross,
		DiagCross
	};

	struct TPenValue
	{
		TColorValue Color = TRgbColor{ 0, 0, 0 };
		std::int32_t Width = 1;
		TPenStyle Style = TPenStyle::Solid;
		TPenMode Mode = TPenMode::Copy;
		bool operator==(const TPenValue&) const = default;
	};

	struct TBrushValue
	{
		TColorValue Color = TRgbColor{ 255, 255, 255 };
		TBrushStyle Style = TBrushStyle::Solid;
		bool operator==(const TBrushValue&) const = default;
	};

	namespace Detail
	{
		DCL_API void ValidatePenValue(const TPenValue&);
		DCL_API void ValidateBrushValue(const TBrushValue&);
	}
}
