#pragma once
#include <dcl/accessibility.hpp>
#include <dcl/windows_widgets.hpp>

namespace Dcl::Detail
{
	struct TListBoxAccessibilityAccess
	{
		static void Toggle(TListBox&, std::size_t);
		DCL_API static std::span<const TAccessiblePartId> Parts(const TListBox&);
		static void SelectCurrent(TListBox&, std::optional<std::size_t>);
		static void SelectCurrent(TListBox&, const TIndexSet&);
		static void FocusCurrent(TListBox&, std::size_t);
		static void ScrollTop(TListBox&, int);
	};
}
