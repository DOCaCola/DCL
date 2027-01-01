#pragma once
#include "accessibility_native_source.hpp"
#include <dcl/windows_property_grid.hpp>
#include <unordered_map>

namespace Dcl::Detail
{
	struct TPropertyGridKeyHash
	{
		using is_transparent = void;

		std::size_t operator()(std::string_view Key) const noexcept
		{
			return std::hash<std::string_view>{}(Key);
		}
	};

	struct TPropertyGridAccessibleMembers
	{
		std::vector<TAccessiblePartId> Rows;
		std::unordered_map<TAccessiblePartId, std::size_t> Parts;
		std::unordered_map<std::string, std::size_t, TPropertyGridKeyHash, std::equal_to<>> Keys;
		std::vector<TAccessiblePartId> All;
		std::unordered_map<TAccessiblePartId, std::vector<TAccessiblePartId>> Buttons;
		std::unordered_map<TAccessiblePartId, std::size_t> ButtonIndex;
		TAccessiblePartId Next = 1;
	};

	struct TPropertyGridAccessibleClaim
	{
		TComponentRef<TPropertyGrid> Grid;
		HWND Window;
		std::uint64_t Native, Binding, Generation, Arrangement;
		std::shared_ptr<const TPropertyGridAccessibleMembers> Members;
		DCL_API explicit TPropertyGridAccessibleClaim(TPropertyGrid&);
		DCL_API bool Current() const;
	};

	struct TPropertyGridEditorClaim
	{
		TPropertyGridAccessibleClaim Grid;
		TComponentRef<TWinControl> Editor;
		HWND Window;
		std::uint64_t Native;
		TAccessiblePartId Row;
		std::string Key;
		std::shared_ptr<TGridEditLease> Lease;
		DCL_API TPropertyGridEditorClaim(TPropertyGrid&, TWinControl&);
		DCL_API bool Current() const;
	};

	struct TPropertyGridAccessibilityAccess
	{
		DCL_API static std::shared_ptr<const TPropertyGridAccessibleMembers> Members(const TPropertyGrid&);
		DCL_API static RECT PartRect(const TPropertyGrid&, const TPropertyGridRow&, std::size_t);
		DCL_API static bool Checked(const TPropertyGridRow&, std::size_t);
		DCL_API static TAccessiblePartId Selected(const TPropertyGrid&);
		DCL_API static std::optional<std::size_t> VisibleIndex(const TPropertyGrid&, TAccessiblePartId);
		DCL_API static const std::vector<std::size_t>& Visible(const TPropertyGrid&);
		DCL_API static int RowHeight(const TPropertyGrid&);
		DCL_API static int ScrollPixels(const TPropertyGrid&);
		DCL_API static std::uint64_t Binding(const TPropertyGrid&);
		DCL_API static std::uint64_t Generation(const TPropertyGrid&);
		DCL_API static std::uint64_t Arrangement(const TPropertyGrid&);
		DCL_API static std::vector<TComponentRef<TWinControl>> Editors(const TPropertyGrid&, TAccessiblePartId);
		DCL_API static bool IsEditor(const TPropertyGrid&, const TWinControl&);
		DCL_API static std::shared_ptr<TGridEditLease> EditLease(const TPropertyGrid&);
		static void EditorChanged(TPropertyGrid&);
		DCL_API static void ValidateRequest(TPropertyGrid&, const TAccessibleRequest&);
		DCL_API static void Execute(TPropertyGrid&, const TAccessibleRequest&);
	};
}
