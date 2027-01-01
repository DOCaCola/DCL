#pragma once
#include <dcl/windows_balloon_hint.hpp>

namespace Dcl::Detail
{
	// Hidden owners cannot cross the real visibility gate. For this one owner admit layout
	// and suppress the final show. Timer IDs let fixtures deliver superseded completions.
	struct TBalloonHintTestAccess
	{
		DCL_API static void SetHiddenOwner(HWND) noexcept;
		DCL_API static HWND Popup(const TBalloonHint&) noexcept;
		DCL_API static HWND Receiver(const TBalloonHint&) noexcept;
		DCL_API static UINT_PTR Registration(const TBalloonHint&) noexcept;
	};
} // namespace Dcl::Detail
