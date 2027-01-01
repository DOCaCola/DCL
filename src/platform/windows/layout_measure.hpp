#pragma once
#include <dcl/geometry.hpp>
#include <algorithm>
#include <cstdint>
#include <limits>

namespace Dcl::Detail
{
	// An exact nonnegative pixel extent with denominator 96. Logical extents retain
	// their fractional pixels until a shared layout edge is projected.
	class TLayoutMeasure
	{
	public:
		static TLayoutMeasure Logical(int Value, TDpi Dpi)
		{
			if (Value < 0)
				throw std::out_of_range("Negative logical layout extent.");
			return TLayoutMeasure(static_cast<std::int64_t>(Value) * Dpi.Value);
		}

		static TLayoutMeasure Pixels(int Value)
		{
			if (Value < 0)
				throw std::out_of_range("Negative native layout extent.");
			return TLayoutMeasure(static_cast<std::int64_t>(Value) * 96);
		}

		TLayoutMeasure() = default;

		TLayoutMeasure operator+(TLayoutMeasure Other) const
		{
			if (Numerator_ > (std::numeric_limits<std::int64_t>::max)() - Other.Numerator_)
				throw std::overflow_error("Cumulative layout extent overflow.");
			return TLayoutMeasure(Numerator_ + Other.Numerator_);
		}

		TLayoutMeasure& operator+=(TLayoutMeasure Other)
		{
			*this = *this + Other;
			return *this;
		}

		TLayoutMeasure Max(TLayoutMeasure Other) const
		{
			return TLayoutMeasure(std::max(Numerator_, Other.Numerator_));
		}

		int Pixels() const
		{
			const auto Value = Numerator_ / 96 + (Numerator_ % 96 >= 48 ? 1 : 0);
			if (Value > (std::numeric_limits<int>::max)())
				throw std::out_of_range("Projected layout extent exceeds native range.");
			return static_cast<int>(Value);
		}

	private:
		explicit TLayoutMeasure(std::int64_t Numerator)
			: Numerator_(Numerator)
		{
		}

		std::int64_t Numerator_ = 0;
	};

	inline int MinimumExtent(int Pixels, TDpi Dpi)
	{
		if (Pixels < 0)
			throw std::out_of_range("Negative native minimum extent.");
		const auto Extent = (static_cast<std::int64_t>(Pixels) * 96 + Dpi.Value - 1) / Dpi.Value;
		if (Extent > std::numeric_limits<int>::max())
			throw std::overflow_error("Logical minimum extent exceeds the coordinate range.");
		return static_cast<int>(Extent);
	}

	struct TLayoutMinimum
	{
		TLayoutMeasure Width, Height;
	};

	class TLayoutEdgeMeasure
	{
	public:
		int Preview(TLayoutMeasure Extent) const
		{
			return (Consumed_ + Extent).Pixels() - Consumed_.Pixels();
		}

		int Advance(TLayoutMeasure Extent)
		{
			const auto Delta = Preview(Extent);
			Consumed_ += Extent;
			return Delta;
		}

		TLayoutMeasure GetConsumed() const
		{
			return Consumed_;
		}

	private:
		TLayoutMeasure Consumed_;
	};
} // namespace Dcl::Detail
