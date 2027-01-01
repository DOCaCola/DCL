#include "accessibility_protocol_values.hpp"
#include <array>
#include <limits>
#include <utility>

namespace Dcl::Detail
{
	namespace
	{
		constexpr std::array<TAccessibleProtocolPattern, static_cast<std::size_t>(TAccessiblePattern::Count)> Patterns{
			{ { UIA_LegacyIAccessiblePatternId, UIA_IsLegacyIAccessiblePatternAvailablePropertyId },
				{ UIA_InvokePatternId, UIA_IsInvokePatternAvailablePropertyId }, { UIA_ValuePatternId, UIA_IsValuePatternAvailablePropertyId },
				{ UIA_RangeValuePatternId, UIA_IsRangeValuePatternAvailablePropertyId },
				{ UIA_SelectionPatternId, UIA_IsSelectionPatternAvailablePropertyId },
				{ UIA_SelectionItemPatternId, UIA_IsSelectionItemPatternAvailablePropertyId },
				{ UIA_ExpandCollapsePatternId, UIA_IsExpandCollapsePatternAvailablePropertyId },
				{ UIA_TogglePatternId, UIA_IsTogglePatternAvailablePropertyId }, { UIA_ScrollPatternId, UIA_IsScrollPatternAvailablePropertyId },
				{ UIA_ScrollItemPatternId, UIA_IsScrollItemPatternAvailablePropertyId }, { UIA_GridPatternId, UIA_IsGridPatternAvailablePropertyId },
				{ UIA_GridItemPatternId, UIA_IsGridItemPatternAvailablePropertyId }, { UIA_TablePatternId, UIA_IsTablePatternAvailablePropertyId },
				{ UIA_TableItemPatternId, UIA_IsTableItemPatternAvailablePropertyId },
				{ UIA_MultipleViewPatternId, UIA_IsMultipleViewPatternAvailablePropertyId },
				{ UIA_ItemContainerPatternId, UIA_IsItemContainerPatternAvailablePropertyId },
				{ UIA_VirtualizedItemPatternId, UIA_IsVirtualizedItemPatternAvailablePropertyId } }
		};

		struct TRole
		{
			CONTROLTYPEID Type;
			long Legacy;
		};

		constexpr std::array<TRole, 34> Roles{ { { 0, 0 }, { UIA_WindowControlTypeId, ROLE_SYSTEM_WINDOW },
			{ UIA_PaneControlTypeId, ROLE_SYSTEM_PANE }, { UIA_GroupControlTypeId, ROLE_SYSTEM_GROUPING },
			{ UIA_TextControlTypeId, ROLE_SYSTEM_STATICTEXT }, { UIA_ButtonControlTypeId, ROLE_SYSTEM_PUSHBUTTON },
			{ UIA_EditControlTypeId, ROLE_SYSTEM_TEXT }, { UIA_ComboBoxControlTypeId, ROLE_SYSTEM_COMBOBOX },
			{ UIA_ListControlTypeId, ROLE_SYSTEM_LIST }, { UIA_ListItemControlTypeId, ROLE_SYSTEM_LISTITEM },
			{ UIA_TreeControlTypeId, ROLE_SYSTEM_OUTLINE }, { UIA_TreeItemControlTypeId, ROLE_SYSTEM_OUTLINEITEM },
			{ UIA_TabControlTypeId, ROLE_SYSTEM_PAGETABLIST }, { UIA_TabItemControlTypeId, ROLE_SYSTEM_PAGETAB },
			{ UIA_MenuBarControlTypeId, ROLE_SYSTEM_MENUBAR }, { UIA_MenuControlTypeId, ROLE_SYSTEM_MENUPOPUP },
			{ UIA_MenuItemControlTypeId, ROLE_SYSTEM_MENUITEM }, { UIA_ToolBarControlTypeId, ROLE_SYSTEM_TOOLBAR },
			{ UIA_StatusBarControlTypeId, ROLE_SYSTEM_STATUSBAR }, { UIA_SeparatorControlTypeId, ROLE_SYSTEM_SEPARATOR },
			{ UIA_SliderControlTypeId, ROLE_SYSTEM_SLIDER }, { UIA_ProgressBarControlTypeId, ROLE_SYSTEM_PROGRESSBAR },
			{ UIA_TableControlTypeId, ROLE_SYSTEM_TABLE }, { UIA_DataItemControlTypeId, ROLE_SYSTEM_CELL },
			{ UIA_HeaderControlTypeId, ROLE_SYSTEM_COLUMNHEADER }, { UIA_HeaderItemControlTypeId, ROLE_SYSTEM_COLUMNHEADER },
			{ UIA_RadioButtonControlTypeId, ROLE_SYSTEM_RADIOBUTTON }, { UIA_CheckBoxControlTypeId, ROLE_SYSTEM_CHECKBUTTON },
			{ UIA_SpinnerControlTypeId, ROLE_SYSTEM_SPINBUTTON }, { UIA_ImageControlTypeId, ROLE_SYSTEM_GRAPHIC },
			{ UIA_CalendarControlTypeId, ROLE_SYSTEM_CLIENT }, { UIA_HyperlinkControlTypeId, ROLE_SYSTEM_LINK },
			{ UIA_DataGridControlTypeId, ROLE_SYSTEM_TABLE }, { UIA_ScrollBarControlTypeId, ROLE_SYSTEM_SCROLLBAR } } };
		static_assert(Roles.size() == static_cast<std::size_t>(TAccessibleRole::ScrollBar) + 1);

		const TRole& Role(TAccessibleRole Value)
		{
			const auto Index = static_cast<std::size_t>(Value);
			if (Index == 0 || Index >= Roles.size())
				throw std::invalid_argument("A protocol snapshot requires an actual accessible role.");
			return Roles[Index];
		}

		struct TVariant
		{
			VARIANT Value{};

			~TVariant()
			{
				VariantClear(&Value);
			}

			void Integer(long V)
			{
				Value.vt = VT_I4;
				Value.lVal = V;
			}

			void Boolean(bool V)
			{
				Value.vt = VT_BOOL;
				Value.boolVal = V ? VARIANT_TRUE : VARIANT_FALSE;
			}

			void Number(double V)
			{
				Value.vt = VT_R8;
				Value.dblVal = V;
			}

			void Text(std::wstring_view V)
			{
				if (V.size() > std::numeric_limits<UINT>::max())
					throw std::length_error("Accessible protocol text exceeds the COM string range.");
				auto Bstr = SysAllocStringLen(V.data(), static_cast<UINT>(V.size()));
				if (!Bstr)
					throw std::bad_alloc();
				Value.vt = VT_BSTR;
				Value.bstrVal = Bstr;
			}

			void Bounds(const TAccessibleBounds& B)
			{
				Value.vt = VT_ARRAY | VT_R8;
				Value.parray = SafeArrayCreateVector(VT_R8, 0, 4);
				if (!Value.parray)
					throw std::bad_alloc();
				double* Values = nullptr;
				if (FAILED(SafeArrayAccessData(Value.parray, reinterpret_cast<void**>(&Values))))
					throw std::runtime_error("Accessible bounds array access failed.");
				Values[0] = B.X;
				Values[1] = B.Y;
				Values[2] = B.Width;
				Values[3] = B.Height;
				if (FAILED(SafeArrayUnaccessData(Value.parray)))
					throw std::runtime_error("Accessible bounds array release failed.");
			}
		};
	}

	const TAccessibleProtocolPattern& AccessibleProtocolPattern(TAccessiblePattern Value)
	{
		const auto Index = static_cast<std::size_t>(Value);
		if (Index >= Patterns.size())
			throw std::invalid_argument("Unknown accessible pattern.");
		return Patterns[Index];
	}

	std::optional<TAccessiblePattern> AccessiblePatternFromProtocol(PATTERNID Id)
	{
		for (std::size_t I = 0; I < Patterns.size(); ++I)
			if (Patterns[I].Pattern == Id)
				return static_cast<TAccessiblePattern>(I);
		return {};
	}

	std::optional<TAccessiblePattern> AccessiblePatternFromAvailability(PROPERTYID Id)
	{
		for (std::size_t I = 0; I < Patterns.size(); ++I)
			if (Patterns[I].Available == Id)
				return static_cast<TAccessiblePattern>(I);
		return {};
	}

	CONTROLTYPEID AccessibleControlType(TAccessibleRole Value)
	{
		return Role(Value).Type;
	}

	long AccessibleLegacyRole(TAccessibleRole Value)
	{
		return Role(Value).Legacy;
	}

	long AccessibleLegacyState(const TAccessibleSnapshot& S)
	{
		long State = 0;
		if (!S.Enabled)
			State |= STATE_SYSTEM_UNAVAILABLE;
		if (S.Password)
			State |= STATE_SYSTEM_PROTECTED;
		if (S.ReadOnly)
			State |= STATE_SYSTEM_READONLY;
		if (!S.Visible)
			State |= STATE_SYSTEM_INVISIBLE;
		if (S.Offscreen)
			State |= STATE_SYSTEM_OFFSCREEN;
		if (S.Focusable)
			State |= STATE_SYSTEM_FOCUSABLE;
		if (S.Focused)
			State |= STATE_SYSTEM_FOCUSED;
		if (S.HasPopup)
			State |= STATE_SYSTEM_HASPOPUP;
		if (S.Selected)
			State |= STATE_SYSTEM_SELECTED;
		if (S.Expand == TAccessibleExpandState::Collapsed)
			State |= STATE_SYSTEM_COLLAPSED;
		if (S.Expand == TAccessibleExpandState::Expanded)
			State |= STATE_SYSTEM_EXPANDED;
		if (S.Toggle == TAccessibleToggleState::On)
			State |= STATE_SYSTEM_CHECKED;
		if (S.Toggle == TAccessibleToggleState::Indeterminate)
			State |= STATE_SYSTEM_MIXED;
		return State;
	}

	bool ReadAccessibleProperty(const TAccessibleSnapshot& S, PROPERTYID Id, VARIANT& Out)
	{
		VariantInit(&Out);
		TVariant V;
		if (const auto Pattern = AccessiblePatternFromAvailability(Id))
		{
			V.Boolean(S.Patterns.Contains(*Pattern));
			Out = std::exchange(V.Value, VARIANT{});
			return true;
		}
		switch (Id)
		{
			case UIA_ControlTypePropertyId:
				V.Integer(AccessibleControlType(S.Role));
				break;
			case UIA_NamePropertyId:
			case UIA_LegacyIAccessibleNamePropertyId:
				V.Text(S.Name);
				break;
			case UIA_AccessKeyPropertyId:
				V.Text(S.AccessKey);
				break;
			case UIA_AcceleratorKeyPropertyId:
				V.Text(S.KeyboardShortcut);
				break;
			case UIA_LegacyIAccessibleKeyboardShortcutPropertyId:
				V.Text(S.AccessKey.empty() ? S.KeyboardShortcut : S.AccessKey);
				break;
			case UIA_MultipleViewCurrentViewPropertyId:
				if (!S.Views)
					return false;
				V.Integer(S.Views->Current.Value);
				break;
			case UIA_FullDescriptionPropertyId:
			case UIA_LegacyIAccessibleDescriptionPropertyId:
				V.Text(S.Description);
				break;
			case UIA_LevelPropertyId:
				if (!S.Level)
					return false;
				V.Integer(S.Level);
				break;
			case UIA_PositionInSetPropertyId:
				if (!S.PositionInSet)
					return false;
				V.Integer(S.PositionInSet);
				break;
			case UIA_SizeOfSetPropertyId:
				if (!S.SizeOfSet)
					return false;
				V.Integer(S.SizeOfSet);
				break;
			case UIA_ItemStatusPropertyId:
				if (S.ItemStatus.empty())
					return false;
				V.Text(S.ItemStatus);
				break;
			case UIA_ItemTypePropertyId:
				if (S.ItemType.empty())
					return false;
				V.Text(S.ItemType);
				break;
			case UIA_HelpTextPropertyId:
			case UIA_LegacyIAccessibleHelpPropertyId:
				V.Text(S.HelpText);
				break;
			case UIA_IsControlElementPropertyId:
				V.Boolean(S.View != TAccessibleViewMembership::Raw);
				break;
			case UIA_IsContentElementPropertyId:
				V.Boolean(S.View == TAccessibleViewMembership::Content);
				break;
			case UIA_IsPasswordPropertyId:
				V.Boolean(S.Password);
				break;
			case UIA_IsEnabledPropertyId:
				V.Boolean(S.Enabled);
				break;
			case UIA_IsKeyboardFocusablePropertyId:
				V.Boolean(S.Focusable);
				break;
			case UIA_HasKeyboardFocusPropertyId:
				V.Boolean(S.Focused);
				break;
			case UIA_IsOffscreenPropertyId:
				V.Boolean(S.Offscreen);
				break;
			case UIA_BoundingRectanglePropertyId:
				V.Bounds(S.Bounds);
				break;
			case UIA_OrientationPropertyId:
				switch (S.Orientation)
				{
					case TAccessibleOrientation::None:
						V.Integer(OrientationType_None);
						break;
					case TAccessibleOrientation::Horizontal:
						V.Integer(OrientationType_Horizontal);
						break;
					case TAccessibleOrientation::Vertical:
						V.Integer(OrientationType_Vertical);
						break;
					default:
						throw std::invalid_argument("Unknown accessible orientation.");
				}
				break;
			case UIA_LegacyIAccessibleRolePropertyId:
				V.Integer(AccessibleLegacyRole(S.Role));
				break;
			case UIA_LegacyIAccessibleStatePropertyId:
				V.Integer(AccessibleLegacyState(S));
				break;
			case UIA_LegacyIAccessibleValuePropertyId:
				V.Text(S.Value);
				break;
			case UIA_ValueValuePropertyId:
				if (!S.Patterns.Contains(TAccessiblePattern::Value))
					return false;
				V.Text(S.Value);
				break;
			case UIA_ValueIsReadOnlyPropertyId:
				if (!S.Patterns.Contains(TAccessiblePattern::Value))
					return false;
				V.Boolean(S.ReadOnly);
				break;
			case UIA_RangeValueValuePropertyId:
			case UIA_RangeValueMinimumPropertyId:
			case UIA_RangeValueMaximumPropertyId:
			case UIA_RangeValueSmallChangePropertyId:
			case UIA_RangeValueLargeChangePropertyId:
			case UIA_RangeValueIsReadOnlyPropertyId:
				if (!S.Patterns.Contains(TAccessiblePattern::RangeValue) || !S.Range)
					return false;
				switch (Id)
				{
					case UIA_RangeValueValuePropertyId:
						V.Number(S.Range->Value);
						break;
					case UIA_RangeValueMinimumPropertyId:
						V.Number(S.Range->Minimum);
						break;
					case UIA_RangeValueMaximumPropertyId:
						V.Number(S.Range->Maximum);
						break;
					case UIA_RangeValueSmallChangePropertyId:
						V.Number(S.Range->SmallChange);
						break;
					case UIA_RangeValueLargeChangePropertyId:
						V.Number(S.Range->LargeChange);
						break;
					default:
						V.Boolean(S.Range->ReadOnly);
						break;
				}
				break;
			case UIA_SelectionCanSelectMultiplePropertyId:
			case UIA_SelectionIsSelectionRequiredPropertyId:
				if (!S.Patterns.Contains(TAccessiblePattern::Selection))
					return false;
				V.Boolean(Id == UIA_SelectionCanSelectMultiplePropertyId ? S.SelectionPolicy.Multiple : S.SelectionPolicy.Required);
				break;
			case UIA_SelectionItemIsSelectedPropertyId:
				if (!S.Patterns.Contains(TAccessiblePattern::SelectionItem))
					return false;
				V.Boolean(S.Selected);
				break;
			case UIA_ScrollHorizontalScrollPercentPropertyId:
			case UIA_ScrollVerticalScrollPercentPropertyId:
			case UIA_ScrollHorizontalViewSizePropertyId:
			case UIA_ScrollVerticalViewSizePropertyId:
			case UIA_ScrollHorizontallyScrollablePropertyId:
			case UIA_ScrollVerticallyScrollablePropertyId:
				if (!S.Patterns.Contains(TAccessiblePattern::Scroll) || !S.Scroll)
					return false;
				switch (Id)
				{
					case UIA_ScrollHorizontalScrollPercentPropertyId:
						V.Number(S.Scroll->HorizontalPercent);
						break;
					case UIA_ScrollVerticalScrollPercentPropertyId:
						V.Number(S.Scroll->VerticalPercent);
						break;
					case UIA_ScrollHorizontalViewSizePropertyId:
						V.Number(S.Scroll->HorizontalViewSize);
						break;
					case UIA_ScrollVerticalViewSizePropertyId:
						V.Number(S.Scroll->VerticalViewSize);
						break;
					case UIA_ScrollHorizontallyScrollablePropertyId:
						V.Boolean(S.Scroll->HorizontalScrollable);
						break;
					default:
						V.Boolean(S.Scroll->VerticalScrollable);
						break;
				}
				break;
			case UIA_ExpandCollapseExpandCollapseStatePropertyId:
				if (!S.Patterns.Contains(TAccessiblePattern::ExpandCollapse) || !S.Expand)
					return false;
				switch (*S.Expand)
				{
					case TAccessibleExpandState::Collapsed:
						V.Integer(ExpandCollapseState_Collapsed);
						break;
					case TAccessibleExpandState::Expanded:
						V.Integer(ExpandCollapseState_Expanded);
						break;
					case TAccessibleExpandState::PartiallyExpanded:
						V.Integer(ExpandCollapseState_PartiallyExpanded);
						break;
					case TAccessibleExpandState::Leaf:
						V.Integer(ExpandCollapseState_LeafNode);
						break;
					default:
						throw std::invalid_argument("Unknown accessible expansion state.");
				}
				break;
			case UIA_ToggleToggleStatePropertyId:
				if (!S.Patterns.Contains(TAccessiblePattern::Toggle) || !S.Toggle)
					return false;
				switch (*S.Toggle)
				{
					case TAccessibleToggleState::Off:
						V.Integer(ToggleState_Off);
						break;
					case TAccessibleToggleState::On:
						V.Integer(ToggleState_On);
						break;
					case TAccessibleToggleState::Indeterminate:
						V.Integer(ToggleState_Indeterminate);
						break;
					default:
						throw std::invalid_argument("Unknown accessible toggle state.");
				}
				break;
			case UIA_GridRowCountPropertyId:
			case UIA_GridColumnCountPropertyId:
				if (!S.Patterns.Contains(TAccessiblePattern::Grid) || !S.Grid)
					return false;
				V.Integer(Id == UIA_GridRowCountPropertyId ? S.Grid->Rows : S.Grid->Columns);
				break;
			case UIA_GridItemRowPropertyId:
			case UIA_GridItemColumnPropertyId:
			case UIA_GridItemRowSpanPropertyId:
			case UIA_GridItemColumnSpanPropertyId:
				if (!S.Patterns.Contains(TAccessiblePattern::GridItem) || !S.GridItem)
					return false;
				switch (Id)
				{
					case UIA_GridItemRowPropertyId:
						V.Integer(S.GridItem->Row);
						break;
					case UIA_GridItemColumnPropertyId:
						V.Integer(S.GridItem->Column);
						break;
					case UIA_GridItemRowSpanPropertyId:
						V.Integer(S.GridItem->RowSpan);
						break;
					default:
						V.Integer(S.GridItem->ColumnSpan);
						break;
				}
				break;
			case UIA_TableRowOrColumnMajorPropertyId:
				if (!S.Patterns.Contains(TAccessiblePattern::Table))
					return false;
				switch (S.TableOrder)
				{
					case TAccessibleTableOrder::RowMajor:
						V.Integer(RowOrColumnMajor_RowMajor);
						break;
					case TAccessibleTableOrder::ColumnMajor:
						V.Integer(RowOrColumnMajor_ColumnMajor);
						break;
					case TAccessibleTableOrder::Indeterminate:
						V.Integer(RowOrColumnMajor_Indeterminate);
						break;
					default:
						throw std::invalid_argument("Unknown accessible table order.");
				}
				break;
			default:
				return false;
		}
		Out = std::exchange(V.Value, VARIANT{});
		return true;
	}
}
