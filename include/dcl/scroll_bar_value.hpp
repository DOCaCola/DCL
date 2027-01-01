#pragma once
#include <dcl/api.hpp>

namespace Dcl
{
	// One scrolling container axis. Increment is the line step, Margin widens
	// reveal targets, and Range is the explicit content extent used while
	// AutoScroll is off. Every extent is in logical 96-per-inch units.
	struct TControlScrollBarValue
	{
		int Increment = 8;
		int Margin = 0;
		int Range = 0;
		bool Tracking = true;
		bool Visible = true;
		bool operator==(const TControlScrollBarValue&) const = default;
	};

	namespace Detail
	{
		DCL_API void ValidateControlScrollBarValue(const TControlScrollBarValue&);
	}
}
