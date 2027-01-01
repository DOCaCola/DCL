#pragma once
#include <dcl/windows_action_bands.hpp>
#include "owned_popup_form.hpp"

namespace Dcl::Detail
{
	struct TActionBandUI
	{
		DCL_API static TActionClients* Items(const TCustomActionBar&);
		DCL_API static bool IsMenuMode(const TCustomActionBar&);
		DCL_API static bool Expanded(const TActionClientItem&);
		DCL_API static void Collapse(const TActionClientItem&);
		DCL_API static std::vector<TActionClientItem*> DisplayedItems(const TCustomActionBar&);
		DCL_API static bool IsExpander(const TCustomActionBar&, const TActionClientItem&);
		DCL_API static bool IsPopup(const TCustomActionBar&);
		DCL_API static void Activate(TCustomActionBar&, TActionClientItem&);
		static void Activate(TCustomActionBar&, TActionClientItem&, bool HeadingPress);
		using TImageSlots = std::vector<std::pair<TComponentRef<TActionClientItem>, int>>;
		static TImageSlots ImageSlots(TActionManager&);
		static void PublishIndex(TActionClientItem&, int) noexcept;
		DCL_API static void Focus(TCustomActionBar&, TActionClientItem&);
		static void ValidateParent(TControl&, TWinControl*);
		static void ValidateMenu(TForm&);
		static bool UpdateHint(TCustomActionBar&, POINT);
		static TActionClientItem* HintItem(const TCustomActionBar&);
		static bool Route(TForm&, HWND, UINT, WPARAM, LPARAM);
		// The open heading a dropdown hangs from, in the dropdown's client
		// coordinates, or an empty rectangle when the dropdown is not joined to one.
		static RECT JoinedHeading(const TCustomActionBar&);
	};
} // namespace Dcl::Detail
