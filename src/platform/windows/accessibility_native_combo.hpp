#pragma once
#include "accessibility_native_source.hpp"
#include <dcl/windows_widgets.hpp>

namespace Dcl::Detail
{
	struct TComboAccessibleState
	{
		// Edit, dropdown button, list, followed by the prepared item identities.
		std::vector<TAccessiblePartId> Parts;
		std::shared_ptr<TNativeAccessibleOwnedWindow> Editor, Popup;
		std::uint64_t CurrentRevision = 0;
	};

	struct TComboAccessibilityAccess
	{
		DCL_API static const TComboAccessibleState& State(const TComboBox&);
		static void SetValue(TComboBox&, std::wstring_view);
		static void SelectCurrent(TComboBox&, std::size_t);
		static void ScrollTop(TComboBox&, int);
	};
}
