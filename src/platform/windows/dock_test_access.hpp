#pragma once
#include <dcl/api.hpp>
#include <dcl/windows.hpp>
#include <cstdint>

namespace Dcl::Detail
{
	// The dock guide windows are drawn with UpdateLayeredWindow, which sends the
	// window no message, so native readback cannot tell whether a pointer move drew
	// or moved them again. Hidden tests read the count of guide renders and moves
	// of the current drag here.
	struct TDockTestAccess
	{
		DCL_API static std::uint64_t GuideUpdates(const TControl& Source);
	};
} // namespace Dcl::Detail
