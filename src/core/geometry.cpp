#include <dcl/geometry.hpp>
#include "geometry_value.hpp"
#include <concepts>
#include <cstdint>
#include <limits>

namespace Dcl
{
	namespace
	{
		int Integer(std::int64_t Value)
		{
			if (Value < std::numeric_limits<int>::min() || Value > std::numeric_limits<int>::max())
				throw std::out_of_range("Geometry exceeds the integer coordinate range.");
			return static_cast<int>(Value);
		}

		int Scale(int Value, unsigned Numerator, unsigned Denominator)
		{
			const auto Product = static_cast<std::int64_t>(Value) * Numerator;
			return Integer(Product < 0 ? -((-Product + Denominator / 2) / Denominator) : (Product + Denominator / 2) / Denominator);
		}

		void Extent(int Width, int Height)
		{
			if (Width < 0 || Height < 0)
				throw std::out_of_range("Geometry extents cannot be negative.");
		}

		template<class Result, class Source>
		Result Size(Source Value, unsigned Numerator, unsigned Denominator)
		{
			Extent(Value.Width, Value.Height);
			return { Scale(Value.Width, Numerator, Denominator), Scale(Value.Height, Numerator, Denominator) };
		}

		template<class Result, class Source>
		Result Bounds(Source Value, unsigned Numerator, unsigned Denominator)
		{
			Extent(Value.Width, Value.Height);
			const auto Right = Integer(static_cast<std::int64_t>(Value.Left) + Value.Width);
			const auto Bottom = Integer(static_cast<std::int64_t>(Value.Top) + Value.Height);
			const auto Left = Scale(Value.Left, Numerator, Denominator), Top = Scale(Value.Top, Numerator, Denominator);
			return { Left, Top, Integer(static_cast<std::int64_t>(Scale(Right, Numerator, Denominator)) - Left),
				Integer(static_cast<std::int64_t>(Scale(Bottom, Numerator, Denominator)) - Top) };
		}
	}

	TPixelPoint LogicalToPixels(TLogicalPoint Value, TDpi Dpi)
	{
		return { Scale(Value.X, Dpi.Value, 96), Scale(Value.Y, Dpi.Value, 96) };
	}

	TPixelSize LogicalToPixels(TLogicalSize Value, TDpi Dpi)
	{
		return Size<TPixelSize>(Value, Dpi.Value, 96);
	}

	TPixelBounds LogicalToPixels(TLogicalBounds Value, TDpi Dpi)
	{
		return Bounds<TPixelBounds>(Value, Dpi.Value, 96);
	}

	TLogicalPoint PixelsToLogical(TPixelPoint Value, TDpi Dpi)
	{
		return { Scale(Value.X, 96, Dpi.Value), Scale(Value.Y, 96, Dpi.Value) };
	}

	TLogicalSize PixelsToLogical(TPixelSize Value, TDpi Dpi)
	{
		return Size<TLogicalSize>(Value, 96, Dpi.Value);
	}

	TLogicalBounds PixelsToLogical(TPixelBounds Value, TDpi Dpi)
	{
		return Bounds<TLogicalBounds>(Value, 96, Dpi.Value);
	}

	void Detail::ValidateControlGeometryValue(const TControlGeometry& Value)
	{
		std::visit(
			[](const auto& Geometry)
			{
				using T = std::decay_t<decltype(Geometry)>;
				if constexpr (std::same_as<T, TChildGeometry>)
				{
					if (Geometry.Width)
					{
						Extent(*Geometry.Width, 0);
						Integer(static_cast<std::int64_t>(Geometry.Position.X) + *Geometry.Width);
					}
					if (Geometry.Height)
					{
						Extent(0, *Geometry.Height);
						Integer(static_cast<std::int64_t>(Geometry.Position.Y) + *Geometry.Height);
					}
				}
				else if constexpr (std::same_as<T, TFormGeometry>)
					Extent(Geometry.ClientSize.Width, Geometry.ClientSize.Height);
			},
			Value);
	}

	void Detail::ValidateControlGeometryShape(const TControlGeometry& Value, const TControlGeometry& ClassDefault)
	{
		ValidateControlGeometryValue(Value);
		if (Value.index() != ClassDefault.index())
			throw std::invalid_argument("Geometry kind does not match the component class.");
		if (const auto* Child = std::get_if<TChildGeometry>(&Value))
		{
			const auto& Default = std::get<TChildGeometry>(ClassDefault);
			if (Child->Width.has_value() != Default.Width.has_value() || Child->Height.has_value() != Default.Height.has_value())
				throw std::invalid_argument("Geometry axes do not match the component class.");
		}
	}

	void Detail::ValidatePixelBounds(TPixelBounds Value)
	{
		Extent(Value.Width, Value.Height);
		Integer(static_cast<std::int64_t>(Value.Left) + Value.Width);
		Integer(static_cast<std::int64_t>(Value.Top) + Value.Height);
	}
} // namespace Dcl
