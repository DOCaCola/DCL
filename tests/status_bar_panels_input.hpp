#pragma once
#include "../src/platform/windows/status_bar_panels_dialog_test_access.hpp"
#include "native_callback.hpp"

namespace DclTests
{
	using PanelAccess = Dcl::Detail::TStatusBarPanelsDialogAccess;

	inline void PanelsText(Dcl::TTextEdit& Edit, std::wstring_view Text)
	{
		const std::wstring Value(Text);
		NativeSendMessage(Edit.GetHandle(), EM_SETSEL, 0, -1);
		NativeSendMessage(Edit.GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(Value.c_str()));
	}

	inline void PanelsChoice(Dcl::TComboBox& Combo, std::size_t Index)
	{
		NativeSendMessage(Combo.GetHandle(), CB_SETCURSEL, Index, 0);
		NativeSendMessage(
			GetParent(Combo.GetHandle()), WM_COMMAND, MAKEWPARAM(Combo.GetControlId(), CBN_SELCHANGE), reinterpret_cast<LPARAM>(Combo.GetHandle()));
	}

	inline void PanelsTool(Dcl::TStatusBarPanelsDialog& Dialog, std::size_t Index)
	{
		auto& Toolbar = PanelAccess::Toolbar(Dialog);
		const auto R = Dcl::Detail::PixelBoundsToRect(Toolbar.GetItemRect(Index).value());
		const auto Point = MAKELPARAM((R.left + R.right) / 2, (R.top + R.bottom) / 2);
		NativeSendMessage(Toolbar.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, Point);
		NativeSendMessage(Toolbar.GetHandle(), WM_LBUTTONUP, 0, Point);
	}
}

#define PANELS_CHECK(E)                                                                                                                              \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool PanelsPassed = static_cast<bool>(E);                                                                                              \
		::DclTests::Check(PanelsPassed, #E, __LINE__);                                                                                               \
		if (!PanelsPassed)                                                                                                                           \
			throw ::DclTests::TScenarioFailure{};                                                                                                    \
	}                                                                                                                                                \
	while (false)
