#pragma once
#include "accessibility_native_source.hpp"
#include <dcl/windows_bars.hpp>

namespace Dcl::Detail
{
	struct TStatusAccessibleMembers
	{
		std::vector<TAccessiblePartId> Slots;
	};

	struct TStatusAccessibleRead
	{
		TComponentRef<TStatusBar> Owner;
		HWND Window;
		std::uint64_t Native, Meaning, Revision, Generation;
		std::shared_ptr<const TStatusAccessibleMembers> Members;
		TStatusBarPanelCollection Panels;
		std::shared_ptr<const void> State, Installed;
		bool Presented;
	};

	struct TStatusAccessibilityAccess
	{
		DCL_API static TStatusAccessibleRead Capture(TStatusBar&);
		DCL_API static TPixelBounds PanelRect(const TStatusAccessibleRead&, std::size_t);
		DCL_API static bool Current(const TStatusAccessibleRead&);
		DCL_API static LRESULT Query(const TStatusAccessibleRead&, UINT, WPARAM = 0, LPARAM = 0);
	};
}
