#pragma once
#include "accessibility_native_source.hpp"
#include <dcl/windows_list_view.hpp>
#include <algorithm>
#include <array>
#include <unordered_map>

namespace Dcl::Detail
{
	// View IDs follow the native list view. The persisted Style order starts with Report.
	inline constexpr std::array ListViewStyles{ TListViewStyle::Icon, TListViewStyle::Report, TListViewStyle::SmallIcon, TListViewStyle::List };

	constexpr int ListViewId(TListViewStyle Style) noexcept
	{
		return static_cast<int>(std::find(ListViewStyles.begin(), ListViewStyles.end(), Style) - ListViewStyles.begin());
	}

	enum class TListAccessiblePartKind
	{
		Column,
		Group,
		Item,
		Cell
	};

	struct TListAccessiblePart
	{
		TListAccessiblePartKind Kind;
		std::size_t Index = 0, Column = 0;
	};

	struct TListAccessibleMembers
	{
		bool Report = false;
		std::vector<TAccessiblePartId> Columns, Groups, Items, Cells, Published;
		std::unordered_map<TAccessiblePartId, TListAccessiblePart> Parts;
	};

	struct TListSelectionRange
	{
		int First, End;
		bool operator==(const TListSelectionRange&) const = default;
	};

	struct TListViewAccessibilityAccess
	{
		DCL_API static std::shared_ptr<const TListAccessibleMembers> Members(const TListView&);
		DCL_API static TAccessiblePartId Header(const TListView&);
		DCL_API static std::shared_ptr<TNativeAccessibleOwnedWindow> HeaderWindow(const TListView&);
		DCL_API static std::uint64_t Revision(const TListView&);
		DCL_API static std::shared_ptr<const TListViewSelection> Selection(const TListView&);
		DCL_API static int ItemGroup(const TListView&, std::size_t);
		DCL_API static int ItemIndex(const TListView&, std::string_view);
		DCL_API static TListAccessiblePart Part(TListView&, TAccessiblePartId);
		DCL_API static TAccessiblePartId VirtualPart(TListView&, int Row, int Column = -1);
		DCL_API static std::vector<TListSelectionRange> SelectedRanges(const TListView&);
		DCL_API static bool Selected(const TListView&, int Row);
		DCL_API static int ReadData(TListView&, int Row, int Column, std::span<wchar_t> Text);
		DCL_API static std::pair<int, int> Viewport(TListView&);
		DCL_API static int AdjacentRow(const TListView&, std::pair<int, int> Viewport, int From, bool Next);
		DCL_API static RECT VirtualBounds(TListView&, int Row, int Column);
		DCL_API static LPARAM ItemCookie(const TListView&, std::size_t);
		DCL_API static LRESULT Query(TListView&, HWND, UINT, WPARAM, LPARAM);
		DCL_API static TAccessibleScroll Scroll(const TListView&);
		DCL_API static void ValidateRequest(TListView&, const TAccessibleRequest&);
		DCL_API static void Execute(TListView&, const TAccessibleRequest&);
	};
}
