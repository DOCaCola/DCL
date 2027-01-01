#pragma once
#include <cmath>
#include <cstdint>
#include <stdexcept>

namespace Dcl::Detail
{
	inline int TreeScrollPosition(int Minimum, int Maximum, std::uint32_t Page, double Percent, bool Horizontal = false)
	{
		if (!std::isfinite(Percent) || Percent < 0 || Percent > 100)
			throw std::invalid_argument("Invalid Tree scroll percentage.");
		const auto Count = static_cast<std::int64_t>(Maximum) - Minimum + 1;
		if (Count <= 0 || static_cast<std::int64_t>(Page) > Count)
			throw std::logic_error("Invalid native Tree scroll range.");
		const auto Last = static_cast<std::int64_t>(Maximum) - (Page ? static_cast<std::int64_t>(Page) - 1 : 0);
		if (Minimum < 0 || (Horizontal && Last > 65535))
			throw std::logic_error("The native Tree scroll range exceeds the thumb position representation.");
		return Minimum + static_cast<int>(std::llround((Last - Minimum) * Percent / 100.0));
	}
}
