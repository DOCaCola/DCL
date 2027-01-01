#pragma once
#include <charconv>
#include <cmath>
#include <stdexcept>
#include <string>
#include <string_view>

namespace Dcl::Detail
{
	inline std::string TrendNumberText(double Value)
	{
		char Text[64];
		const auto Result = std::to_chars(Text, Text + sizeof(Text), Value);
		if (Result.ec != std::errc{})
			throw std::invalid_argument("Cannot format trend scale value.");
		return { Text, Result.ptr };
	}

	inline double ParseTrendNumber(std::string_view Text)
	{
		double Value;
		const auto End = Text.data() + Text.size();
		const auto Result = std::from_chars(Text.data(), End, Value);
		if (Result.ec != std::errc{} || Result.ptr != End || !std::isfinite(Value))
			throw std::invalid_argument("Expected a finite decimal scale value.");
		return Value;
	}
}
