#pragma once
#include <functional>

namespace Dcl
{
	class TComboBox;
	class TWinControl;
}

namespace DclTests::Windows
{
	void ValidateListViewAccessibilityHidden();
	std::function<void()> ObserveAccessibleComboActivity();
	void SelectAccessibleComboActivity(Dcl::TComboBox&);
	std::function<void()> ObserveAccessibleComboPopup(Dcl::TComboBox&, bool ChangeSelection, Dcl::TWinControl& FragmentRootOwner);
}
