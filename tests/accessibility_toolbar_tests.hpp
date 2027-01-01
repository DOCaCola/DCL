#pragma once
#include <functional>

namespace Dcl
{
	class TWinControl;
	class TToolBar;
}

namespace DclTests::Windows
{
	std::function<void(unsigned)> PrepareToolbarTrackChecks(Dcl::TToolBar&);
	void ValidateAccessibleToolbarPresentation(Dcl::TToolBar&);
	void ValidateToolbarMnemonicAccessibility();
	std::function<void()> PrepareToolbarInvocationListener(Dcl::TWinControl&);
}
