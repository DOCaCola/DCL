#pragma once
#include "accessibility_native_source.hpp"
#include <dcl/windows_bars.hpp>

namespace Dcl::Detail
{
	struct TToolbarGroupValue
	{
		TToolBarButtonStyle Kind;
		bool Checked;
	};

	struct TToolbarGroupRange
	{
		std::size_t First, Count;
	};

	struct TToolbarAccessibleItemIdentity
	{
		mutable std::weak_ptr<const TNativeAccessibleSourceAdapter> Adapter;
	};

	template<class F>
	void ToolbarGroups(std::span<const TToolbarGroupValue> Values, F&& Group)
	{
		std::optional<std::size_t> First;
		bool Checked = false;
		for (std::size_t I = 0; I <= Values.size(); ++I)
		{
			if (I == Values.size() || Values[I].Kind != TToolBarButtonStyle::CheckGroup)
			{
				if (First)
				{
					Group(TToolbarGroupRange{ *First, I - *First });
					First.reset();
				}
				Checked = false;
				continue;
			}
			if (!First)
				First = I;
			if (Values[I].Checked)
			{
				if (Checked)
					throw std::invalid_argument("Toolbar check group has more than one checked item.");
				Checked = true;
			}
		}
	}

	struct TToolbarAccessibleMembers
	{
		struct TItem
		{
			TComponentRef<TToolBarButton> Item;
			TAccessiblePartId Part, Group;
			TToolBarButtonStyle Kind;
			std::shared_ptr<const TToolbarAccessibleItemIdentity> Identity;
		};

		struct TGroup
		{
			TAccessiblePartId Part;
			TComponentRef<TToolBarButton> Anchor;
			std::size_t First, Count;
		};

		std::vector<TItem> Items;
		std::vector<TGroup> Groups;
		std::vector<TAccessiblePartId> GroupParts;
	};

	struct TToolbarAccessibleRead
	{
		TComponentRef<TToolBar> Owner;
		HWND Window;
		std::uint64_t Native, Meaning, Generation;
		RECT WindowBounds{}, Client{};
		bool GeometryRead = false;
		bool TrackBusy = false, MenuLoop = false;
		std::shared_ptr<const TToolbarAccessibleMembers> Members;
		std::shared_ptr<const void> State, Installed, Completing;
	};

	struct TToolbarAccessibleItem
	{
		std::wstring_view Caption, Shortcut, Hint;
		bool Enabled, Checked, HasPopup, Expanded, TrackBusy;
		wchar_t Mnemonic = 0;
	};

	struct TToolbarAccessibilityAccess
	{
		DCL_API static TToolbarAccessibleRead Capture(TToolBar&);
		DCL_API static bool Current(const TToolbarAccessibleRead&);
		DCL_API static TToolbarAccessibleItem Item(const TToolbarAccessibleRead&, std::size_t);
		DCL_API static TPixelBounds Bounds(const TToolbarAccessibleRead&, std::size_t);
		DCL_API static std::optional<std::size_t> Hot(const TToolbarAccessibleRead&);
		DCL_API static std::optional<std::size_t> Hit(const TToolbarAccessibleRead&, TPixelPoint);
		DCL_API static void Execute(TToolBar&, TToolBarButton&, TAccessibleOperation);
	};
}
