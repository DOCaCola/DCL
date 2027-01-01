#pragma once
#include <dcl/geometry.hpp>
#include <algorithm>
#include <array>
#include <numeric>

namespace Dcl::Detail
{
	// A 32-bit square pattern uses at most four MiB. Larger periods stay sparse.
	inline constexpr int DesignGridPatternPeriodLimitPixels = 1024;

	struct TDesignGridPixels
	{
		TDpi Dpi;
		int Spacing, PeriodPixels;
		std::array<int, 96> Dots{};
		std::size_t Count = 0;
	};

	inline TDesignGridPixels ProjectDesignGrid(int Spacing, TDpi Dpi)
	{
		if (Spacing < 1 || Spacing > 256)
			throw std::out_of_range("Design grid spacing must be between 1 and 256 logical units.");
		const auto Numerator = static_cast<unsigned>(Spacing) * Dpi.GetValue();
		const auto Divisor = std::gcd(Numerator, 96u);
		const auto Steps = 96u / Divisor;
		TDesignGridPixels Result{ Dpi, Spacing, static_cast<int>(Numerator / Divisor) };
		for (unsigned I = 0; I < Steps; ++I)
			Result.Dots[Result.Count++] = LogicalToPixels(TLogicalPoint{ static_cast<int>(I) * Spacing, 0 }, Dpi).X % Result.PeriodPixels;
		std::sort(Result.Dots.begin(), Result.Dots.begin() + Result.Count);
		Result.Count = static_cast<std::size_t>(std::unique(Result.Dots.begin(), Result.Dots.begin() + Result.Count) - Result.Dots.begin());
		return Result;
	}
}
