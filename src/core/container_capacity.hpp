#pragma once
#include <algorithm>
#include <stdexcept>

namespace Dcl::Detail
{
	template<class TContainer>
	void ReserveAppendCapacity(TContainer& Values, typename TContainer::size_type Additional = 1)
	{
		using TSize = typename TContainer::size_type;
		const auto Maximum = Values.max_size();
		if (Additional > Maximum - Values.size())
			throw std::length_error("Container capacity exhausted.");
		const auto Required = Values.size() + Additional;
		const auto Capacity = [&]() -> TSize
		{
			if constexpr (requires { Values.capacity(); })
				return Values.capacity();
			else
			{
				const auto Slots = static_cast<long double>(Values.bucket_count()) * Values.max_load_factor();
				return Slots >= Maximum ? Maximum : static_cast<TSize>(Slots);
			}
		}();
		if (Required <= Capacity)
			return;
		const auto Increment = (std::max)(Capacity / 2, TSize{ 1 });
		const auto Grown = Capacity > Maximum - Increment ? Maximum : Capacity + Increment;
		Values.reserve((std::max)(Required, Grown));
	}
}
