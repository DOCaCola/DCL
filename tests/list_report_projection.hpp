#pragma once
#include "test_support.hpp"
#include "native_callback.hpp"
#include <dcl/windows_list_view.hpp>
#include <commctrl.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <string_view>

namespace DclTests
{
	inline void CheckListReportProjection(
		Dcl::TListView& List, int Fixed, std::wstring_view First, std::wstring_view Second, std::wstring_view Subitem)
	{
		const auto Before = Failures;
		const auto Window = List.GetHandle();
		RECT Client{};
		CHECK(GetClientRect(Window, &Client));
		CHECK(NativeSendMessage(Window, LVM_GETCOLUMNWIDTH, 0, 0) == Fixed);
		CHECK(NativeSendMessage(Window, LVM_GETCOLUMNWIDTH, 1, 0) == std::max(0, static_cast<int>(Client.right) - Fixed));
		const auto Header = reinterpret_cast<HWND>(NativeSendMessage(Window, LVM_GETHEADER, 0, 0));
		CHECK(NativeSendMessage(Header, HDM_GETITEMCOUNT, 0, 0) == 2);
		const std::array Names{ First, Second };
		for (unsigned I = 0; I < Names.size(); ++I)
		{
			wchar_t Text[256]{};
			HDITEMW Item{};
			Item.mask = HDI_TEXT;
			Item.pszText = Text;
			Item.cchTextMax = 256;
			CHECK(NativeSendMessage(Header, HDM_GETITEMW, I, reinterpret_cast<LPARAM>(&Item)));
			CHECK(std::wstring_view(Text) == Names[I]);
		}
		wchar_t Text[256]{};
		LVITEMW Item{};
		Item.iSubItem = 1;
		Item.pszText = Text;
		Item.cchTextMax = 256;
		CHECK(NativeSendMessage(Window, LVM_GETITEMTEXTW, 0, reinterpret_cast<LPARAM>(&Item)) == static_cast<LRESULT>(Subitem.size()));
		CHECK(std::wstring_view(Text) == Subitem);
		std::printf("7O_LIST_SEMANTICS client=%ld fixed=%d fill=%lld headers=2 subitem=1\n", Client.right, Fixed,
			static_cast<long long>(NativeSendMessage(Window, LVM_GETCOLUMNWIDTH, 1, 0)));
		if (Failures != Before)
			throw TScenarioFailure{};
	}
}
