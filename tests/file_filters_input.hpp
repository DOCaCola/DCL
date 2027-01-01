#pragma once
#include "../src/platform/windows/window_geometry.hpp"
#include "../src/platform/windows/file_filters_dialog_test_access.hpp"
#include "native_callback.hpp"

namespace DclTests
{
	using FilterAccess = Dcl::Detail::TFileFiltersDialogAccess;

	inline void FilterText(Dcl::TTextEdit& Edit, std::wstring_view Text)
	{
		const std::wstring Value(Text);
		NativeSendMessage(Edit.GetHandle(), EM_SETSEL, 0, -1);
		NativeSendMessage(Edit.GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(Value.c_str()));
	}

	inline void FilterChoice(Dcl::TFileFiltersDialog& D, std::size_t Index)
	{
		auto& Combo = FilterAccess::Configured(D);
		NativeSendMessage(Combo.GetHandle(), CB_SETCURSEL, Index, 0);
		NativeSendMessage(
			GetParent(Combo.GetHandle()), WM_COMMAND, MAKEWPARAM(Combo.GetControlId(), CBN_SELCHANGE), reinterpret_cast<LPARAM>(Combo.GetHandle()));
	}

	inline void FilterTool(Dcl::TFileFiltersDialog& D, std::size_t Index)
	{
		auto& Tools = FilterAccess::Toolbar(D);
		const auto R = Dcl::Detail::PixelBoundsToRect(Tools.GetItemRect(Index).value());
		const auto Point = MAKELPARAM((R.left + R.right) / 2, (R.top + R.bottom) / 2);
		NativeSendMessage(Tools.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, Point);
		NativeSendMessage(Tools.GetHandle(), WM_LBUTTONUP, 0, Point);
	}
}

#define FILTER_CHECK(E)                                                                                                                              \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool FilterPassed = static_cast<bool>(E);                                                                                              \
		::DclTests::Check(FilterPassed, #E, __LINE__);                                                                                               \
		if (!FilterPassed)                                                                                                                           \
			throw ::DclTests::TScenarioFailure{};                                                                                                    \
	}                                                                                                                                                \
	while (false)
