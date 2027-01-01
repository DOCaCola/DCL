#pragma once
#include "accessibility_native_source.hpp"
#include <dcl/windows_pages.hpp>
#include <commctrl.h>

namespace Dcl::Detail
{
	struct TNativeAccessibleSource;

	struct TPageAccessibilityAccess
	{
		static TAccessiblePartId Header(const TTabSheet& Sheet)
		{
			return Sheet.AccessibleTab_;
		}

		static TAccessiblePartId Content(const TTabSheet& Sheet)
		{
			return Sheet.AccessibleContent_;
		}

		static std::uint64_t Revision(const TPageControl&);
		static TComponentRef<TTabSheet> FromNativeId(const TPageControl&, TComponentId);
		static void Select(TPageControl&, TComponentRef<TTabSheet>, bool HeaderFocus, const TNativeAccessibleSource&);
	};
}
