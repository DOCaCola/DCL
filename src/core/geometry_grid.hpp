#pragma once
#include <dcl/geometry.hpp>
#include <cstdint>
#include <limits>
#include <stdexcept>

namespace Dcl::Detail
{
	inline TLogicalPoint DragDelta(TPixelPoint Start, TPixelPoint Current, TDpi Dpi)
	{
		const auto X = static_cast<std::int64_t>(Current.X) - Start.X;
		const auto Y = static_cast<std::int64_t>(Current.Y) - Start.Y;
		if (X < std::numeric_limits<int>::min() || X > std::numeric_limits<int>::max() || Y < std::numeric_limits<int>::min() ||
			Y > std::numeric_limits<int>::max())
			throw std::out_of_range("Pointer delta exceeds the integer range.");
		return PixelsToLogical(TPixelPoint{ static_cast<int>(X), static_cast<int>(Y) }, Dpi);
	}

	struct TGeometryGrid
	{
		const bool Enabled;
		const int Spacing;

		explicit TGeometryGrid(bool EnabledValue = false, int SpacingValue = 1)
			: Enabled(EnabledValue)
			, Spacing(SpacingValue)
		{
			if (Spacing < 1 || Spacing > 256)
				throw std::out_of_range("Grid spacing must be between 1 and 256.");
		}
	};

	inline std::int64_t GeometryShift(std::int64_t Value, std::int64_t Delta)
	{
		constexpr auto Low = std::numeric_limits<std::int64_t>::min(), High = std::numeric_limits<std::int64_t>::max();
		if ((Delta < 0 && Value < Low - Delta) || (Delta > 0 && Value > High - Delta))
			throw std::out_of_range("Geometry arithmetic exceeds the signed coordinate range.");
		return Value + Delta;
	}

	inline std::int64_t SnapCoordinate(std::int64_t Value, const TGeometryGrid& Grid)
	{
		if (!Grid.Enabled)
			return Value;
		const auto Remainder = Value % Grid.Spacing;
		const auto Base = Value - Remainder;
		const auto Distance = Remainder < 0 ? -Remainder : Remainder;
		if (Distance * 2 < Grid.Spacing)
			return Base;
		return GeometryShift(Base, Value < 0 ? -Grid.Spacing : Grid.Spacing);
	}

	inline std::int64_t NextGridCoordinate(std::int64_t Value, int Direction, const TGeometryGrid& Grid)
	{
		if (!Grid.Enabled)
			return GeometryShift(Value, Direction);
		const auto Base = Value - Value % Grid.Spacing;
		if (Direction > 0)
			return Base > Value ? Base : GeometryShift(Base, Grid.Spacing);
		return Base < Value ? Base : GeometryShift(Base, -Grid.Spacing);
	}
}
