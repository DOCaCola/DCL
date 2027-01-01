#pragma once
#include <dcl/windows_popup_notifier.hpp>

namespace Dcl::Detail
{
	struct TNotifierLayout
	{
		RECT Window, Title, Text, Icon, Close;
	};

	struct TPopupNotifierTestAccess
	{
		// Admit only this hidden owner for layout and suppress the real popup show.
		DCL_API static void HiddenOwner(TPopupNotifier&, HWND);
		DCL_API static HWND Popup(const TPopupNotifier&);
		// Use the presenter's measurement on a synthetic monitor without changing desktop settings.
		DCL_API static TNotifierLayout Measure(const TPopupNotifier&, RECT Work, TDpi, std::optional<TPixelPoint>);
	};
} // namespace Dcl::Detail
