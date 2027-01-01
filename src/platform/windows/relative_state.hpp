#pragma once
#include <dcl/windows_modern.hpp>
#include <array>

namespace Dcl::Detail
{
	struct TRelativePlacement
	{
		std::array<bool, 6> Edges{};
		std::array<TComponentRef<TControl>, 10> Relations{};
	};
} // namespace Dcl::Detail
