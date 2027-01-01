#pragma once
#include <algorithm>
#include <cstdint>
#include <dcl/geometry.hpp>
#include <limits>

namespace Dcl::Detail
{
	inline TChildGeometry AnchorGeometry(TChildGeometry Child, unsigned Anchors, TLogicalSize Before, TLogicalSize After)
	{
		const auto Checked = [](std::int64_t V)
		{
			if (V < std::numeric_limits<int>::min() || V > std::numeric_limits<int>::max())
				throw std::out_of_range("Anchored geometry exceeds the logical coordinate range.");
			return static_cast<int>(V);
		};
		const auto Axis = [&](int& Position, std::optional<int>& Extent, int Original, int Current, unsigned Near, unsigned Far)
		{
			if (Original == Current)
				return;
			const auto Delta = static_cast<std::int64_t>(Current) - Original;
			if ((Anchors & Far) != 0)
			{
				if ((Anchors & Near) == 0)
					Position = Checked(Position + Delta);
				else if (Extent)
					Extent = Checked(std::max<std::int64_t>(0, *Extent + Delta));
			}
			else if ((Anchors & Near) == 0 && Original > 0)
			{
				const auto Half = Extent.value_or(0) / 2;
				const auto Center = (static_cast<std::int64_t>(Position) + Half) * Current;
				Position = Checked((Center + (Center < 0 ? -Original / 2 : Original / 2)) / Original - Half);
			}
		};
		Axis(Child.Position.X, Child.Width, Before.Width, After.Width, 1, 4);
		Axis(Child.Position.Y, Child.Height, Before.Height, After.Height, 2, 8);
		return Child;
	}
} // namespace Dcl::Detail
