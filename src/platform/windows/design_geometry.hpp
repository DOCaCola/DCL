#pragma once
#include <dcl/geometry.hpp>
#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <limits>

namespace Dcl::Detail
{
	// Transient view data. Native anchors and clips are measured in the current view.
	struct TDesignAdornmentCell
	{
		TLogicalBounds LogicalBounds;
		TPixelPoint PixelAnchor;
		COLORREF Color;
		std::optional<TPixelBounds> PixelClip;
	};

	struct TProjectedAdornmentCell
	{
		TPixelBounds Bounds;
		COLORREF Color;
		bool operator==(const TProjectedAdornmentCell&) const = default;
	};

	struct TAdornmentView
	{
		TPixelBounds Viewport;
		TDpi Dpi;
		std::uint64_t Generation;
	};

	inline bool PixelContains(TPixelBounds Bounds, TPixelPoint Point)
	{
		return Point.X >= Bounds.Left && Point.Y >= Bounds.Top &&
			static_cast<std::int64_t>(Point.X) < static_cast<std::int64_t>(Bounds.Left) + Bounds.Width &&
			static_cast<std::int64_t>(Point.Y) < static_cast<std::int64_t>(Bounds.Top) + Bounds.Height;
	}

	inline void ValidateAdornmentCell(const TDesignAdornmentCell& Cell)
	{
		if (Cell.LogicalBounds.Width <= 0 || Cell.LogicalBounds.Height <= 0 || (Cell.Color & 0xff000000UL) ||
			(Cell.PixelClip && (Cell.PixelClip->Width < 0 || Cell.PixelClip->Height < 0)))
			throw std::invalid_argument("Invalid Design adornment cell.");
	}

	inline std::optional<TProjectedAdornmentCell> ProjectAdornment(
		const TDesignAdornmentCell& Cell, const std::optional<TAdornmentView>& View, std::uint64_t ExpectedGeneration)
	{
		ValidateAdornmentCell(Cell);
		if (!View || View->Generation != ExpectedGeneration)
			return {};
		if (View->Viewport.Width < 0 || View->Viewport.Height < 0)
			throw std::invalid_argument("Invalid Design adornment viewport.");
		const auto Scale = [&](std::int64_t Value)
		{
			// Logical endpoints and native translations stay wide until after clipping.
			const auto Product = Value * View->Dpi.Value;
			return Product < 0 ? -((-Product + 48) / 96) : (Product + 48) / 96;
		};
		const auto& B = Cell.LogicalBounds;
		auto L = Scale(B.Left) + Cell.PixelAnchor.X, T = Scale(B.Top) + Cell.PixelAnchor.Y;
		auto R = Scale(static_cast<std::int64_t>(B.Left) + B.Width) + Cell.PixelAnchor.X;
		auto Bottom = Scale(static_cast<std::int64_t>(B.Top) + B.Height) + Cell.PixelAnchor.Y;
		const auto Clip = [&](TPixelBounds C)
		{
			L = std::max<std::int64_t>(L, C.Left);
			T = std::max<std::int64_t>(T, C.Top);
			R = std::min(R, static_cast<std::int64_t>(C.Left) + C.Width);
			Bottom = std::min(Bottom, static_cast<std::int64_t>(C.Top) + C.Height);
		};
		Clip(View->Viewport);
		if (Cell.PixelClip)
			Clip(*Cell.PixelClip);
		if (L >= R || T >= Bottom)
			return {};
		const auto Integer = [](std::int64_t Value)
		{
			if (Value < std::numeric_limits<int>::min() || Value > std::numeric_limits<int>::max())
				throw std::out_of_range("Projected adornment exceeds the native coordinate range.");
			return static_cast<int>(Value);
		};
		Integer(R);
		Integer(Bottom);
		return TProjectedAdornmentCell{ { Integer(L), Integer(T), Integer(R - L), Integer(Bottom - T) }, Cell.Color };
	}
} // namespace Dcl::Detail
