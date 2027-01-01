struct TProtocolValue
{
	VARIANT Value{};
	bool Known;

	TProtocolValue(const TAccessibleSnapshot& S, PROPERTYID Id)
		: Known(Detail::ReadAccessibleProperty(S, Id, Value))
	{
	}

	~TProtocolValue()
	{
		VariantClear(&Value);
	}

	TProtocolValue(const TProtocolValue&) = delete;
	TProtocolValue& operator=(const TProtocolValue&) = delete;
};

void AccessibilityProtocolValues()
{
	using Detail::TreeScrollPosition;
	CHECK(TreeScrollPosition(0, 99, 10, 0) == 0 && TreeScrollPosition(0, 99, 10, 100) == 90);
	CHECK(TreeScrollPosition(0, 99, 10, 50) == 45);
	CHECK(TreeScrollPosition(10, 109, 10, 0) == 10 && TreeScrollPosition(10, 109, 10, 100) == 100);
	CHECK(TreeScrollPosition(10, 109, 10, 50) == 55);
	CHECK(TreeScrollPosition(0, 65535, 1, 100) == 65535 && TreeScrollPosition(0, 65535, 0, 50) == 32768);
	CHECK(TreeScrollPosition(0, 65536, 2, 100) == 65535);
	CHECK(TreeScrollPosition(65535, 65535, 1, 100) == 65535);
	CHECK(TreeScrollPosition(0, 99, 100, 50) == 0);
	CHECK(TreeScrollPosition(0, 99999, 10, 100) == 99990);
	for (const auto Percent : { 0.0, 25.0, 100.0 })
		CHECK(Throws<std::logic_error>(
			[&]
			{
				TreeScrollPosition(0, 65536, 1, Percent, true);
			}));
	CHECK(Throws<std::logic_error>(
		[]
		{
			TreeScrollPosition(-1, 100, 1, 50);
		}));
	CHECK(Throws<std::logic_error>(
		[]
		{
			TreeScrollPosition(100, 99, 1, 50);
		}));
	CHECK(Throws<std::logic_error>(
		[]
		{
			TreeScrollPosition(0, 99, 101, 50);
		}));
	CHECK(Throws<std::logic_error>(
		[]
		{
			TreeScrollPosition(INT_MIN, INT_MAX, 0, 50);
		}));
	CHECK(Throws<std::logic_error>(
		[]
		{
			TreeScrollPosition(0, INT_MAX, 1, 0, true);
		}));
	for (const auto Percent : { -1.0, 100.01, std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN() })
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				TreeScrollPosition(0, 99, 1, Percent);
			}));
	std::puts("TREE_SCROLL_PLANNER pure=1 boundaries=65535 nonzero_min=1 invalid_page=1 safe_arithmetic=1 no_native=1");
	TAccessibleSnapshot S;
	S.Role = TAccessibleRole::Button;
	S.Enabled = true;
	S.Visible = true;
	S.Offscreen = false;
	S.Name = L"&explicit \U0001F600";
	S.Description = L"Description\n\u2713";
	S.Value = L"current draft";
	S.Bounds = { -123.5, 42.25, 200.75, 96.5 };
	S.ReadOnly = true;
	const auto Text = [&](PROPERTYID Id, std::wstring_view Expected)
	{
		TProtocolValue V(S, Id);
		CHECK(V.Known && V.Value.vt == VT_BSTR);
		CHECK(V.Value.bstrVal && std::wstring_view(V.Value.bstrVal, SysStringLen(V.Value.bstrVal)) == Expected);
	};
	const auto Boolean = [&](PROPERTYID Id, bool Expected)
	{
		TProtocolValue V(S, Id);
		CHECK(V.Known && V.Value.vt == VT_BOOL);
		CHECK(V.Value.boolVal == (Expected ? VARIANT_TRUE : VARIANT_FALSE));
	};
	const auto Number = [&](PROPERTYID Id, double Expected)
	{
		TProtocolValue V(S, Id);
		CHECK(V.Known && V.Value.vt == VT_R8 && V.Value.dblVal == Expected);
	};
	const auto Integer = [&](PROPERTYID Id, long Expected)
	{
		TProtocolValue V(S, Id);
		CHECK(V.Known && V.Value.vt == VT_I4 && V.Value.lVal == Expected);
	};
	Text(UIA_NamePropertyId, S.Name);
	Text(UIA_LegacyIAccessibleNamePropertyId, S.Name);
	S.AccessKey = L"Alt+N";
	S.KeyboardShortcut = L"Ctrl+N";
	Text(UIA_AccessKeyPropertyId, S.AccessKey);
	Text(UIA_AcceleratorKeyPropertyId, S.KeyboardShortcut);
	Text(UIA_LegacyIAccessibleKeyboardShortcutPropertyId, S.AccessKey);
	S.AccessKey.clear();
	Text(UIA_LegacyIAccessibleKeyboardShortcutPropertyId, S.KeyboardShortcut);
	S.KeyboardShortcut.clear();
	Text(UIA_AccessKeyPropertyId, L"");
	Text(UIA_AcceleratorKeyPropertyId, L"");
	S.Views = TAccessibleViews{ TAccessibleViewId{ 1 }, { { { 0 }, L"Report" }, { { 1 }, L"Icon" } } };
	Integer(UIA_MultipleViewCurrentViewPropertyId, 1);
	S.Views.reset();
	Text(UIA_FullDescriptionPropertyId, S.Description);
	Text(UIA_LegacyIAccessibleDescriptionPropertyId, S.Description);
	S.HelpText = L"Cell help";
	Text(UIA_HelpTextPropertyId, S.HelpText);
	Text(UIA_LegacyIAccessibleHelpPropertyId, S.HelpText);
	S.Name.clear();
	Text(UIA_NamePropertyId, L"");
	Integer(UIA_ControlTypePropertyId, UIA_ButtonControlTypeId);
	Integer(UIA_LegacyIAccessibleRolePropertyId, ROLE_SYSTEM_PUSHBUTTON);
	Boolean(UIA_IsEnabledPropertyId, true);
	Boolean(UIA_HasKeyboardFocusPropertyId, false);
	S.Focusable = true;
	S.Focused = true;
	S.Selected = true;
	S.Toggle = TAccessibleToggleState::Indeterminate;
	const auto State = Detail::AccessibleLegacyState(S);
	CHECK((State & STATE_SYSTEM_READONLY) && (State & STATE_SYSTEM_FOCUSABLE) && (State & STATE_SYSTEM_FOCUSED));
	CHECK((State & STATE_SYSTEM_SELECTED) && (State & STATE_SYSTEM_MIXED) && !(State & STATE_SYSTEM_UNAVAILABLE));
	S.Enabled = false;
	S.Visible = false;
	S.Offscreen = true;
	CHECK((Detail::AccessibleLegacyState(S) & (STATE_SYSTEM_UNAVAILABLE | STATE_SYSTEM_INVISIBLE | STATE_SYSTEM_OFFSCREEN)) ==
		(STATE_SYSTEM_UNAVAILABLE | STATE_SYSTEM_INVISIBLE | STATE_SYSTEM_OFFSCREEN));
	{
		TProtocolValue V(S, UIA_BoundingRectanglePropertyId);
		CHECK(V.Known && V.Value.vt == (VT_ARRAY | VT_R8));
		CHECK(SafeArrayGetDim(V.Value.parray) == 1);
		LONG Last = -1;
		CHECK(SafeArrayGetUBound(V.Value.parray, 1, &Last) == S_OK && Last == 3);
		const std::array Expected{ -123.5, 42.25, 200.75, 96.5 };
		for (LONG I = 0; I < 4; ++I)
		{
			double Actual = 0;
			CHECK(SafeArrayGetElement(V.Value.parray, &I, &Actual) == S_OK && Actual == Expected[static_cast<std::size_t>(I)]);
		}
	}
	std::set<CONTROLTYPEID> Types;
	for (int I = 1; I <= static_cast<int>(TAccessibleRole::ScrollBar); ++I)
	{
		const auto Role = static_cast<TAccessibleRole>(I);
		CHECK(Types.insert(Detail::AccessibleControlType(Role)).second && Detail::AccessibleLegacyRole(Role) > 0);
	}
	CHECK(Detail::AccessibleControlType(TAccessibleRole::DataGrid) == UIA_DataGridControlTypeId);
	CHECK(Detail::AccessibleControlType(TAccessibleRole::Link) == UIA_HyperlinkControlTypeId &&
		Detail::AccessibleControlType(TAccessibleRole::Edit) == UIA_EditControlTypeId);
	CHECK(Detail::AccessibleControlType(TAccessibleRole::RadioButton) == UIA_RadioButtonControlTypeId &&
		Detail::AccessibleLegacyRole(TAccessibleRole::RadioButton) == ROLE_SYSTEM_RADIOBUTTON);
	CHECK(Detail::AccessibleControlType(TAccessibleRole::CheckBox) == UIA_CheckBoxControlTypeId &&
		Detail::AccessibleLegacyRole(TAccessibleRole::CheckBox) == ROLE_SYSTEM_CHECKBUTTON);
	CHECK(Throws<std::invalid_argument>(
		[]
		{
			Detail::AccessibleControlType(TAccessibleRole::Auto);
		}));
	CHECK(Throws<std::invalid_argument>(
		[]
		{
			Detail::AccessibleLegacyRole(static_cast<TAccessibleRole>(999));
		}));
	CHECK(Throws<std::invalid_argument>(
		[]
		{
			Detail::AccessibleProtocolPattern(TAccessiblePattern::Count);
		}));
	CHECK(!Detail::AccessiblePatternFromProtocol(UIA_WindowPatternId) && !Detail::AccessiblePatternFromProtocol(UIA_TransformPatternId));
	for (std::size_t I = 0; I < static_cast<std::size_t>(TAccessiblePattern::Count); ++I)
	{
		const auto P = static_cast<TAccessiblePattern>(I);
		const auto& Protocol = Detail::AccessibleProtocolPattern(P);
		CHECK(Detail::AccessiblePatternFromProtocol(Protocol.Pattern) == P);
		Boolean(Protocol.Available, false);
		S.Patterns.Add(P);
		Boolean(Protocol.Available, true);
		S.Patterns.Remove(P);
	}
	{
		TProtocolValue V(S, UIA_ValueValuePropertyId);
		CHECK(!V.Known && V.Value.vt == VT_EMPTY);
	}
	S.Patterns = { TAccessiblePattern::Legacy, TAccessiblePattern::Value, TAccessiblePattern::RangeValue };
	S.Range = TAccessibleRange{ 12.5, -10, 100, 0.5, 10, false };
	Text(UIA_ValueValuePropertyId, L"current draft");
	Boolean(UIA_ValueIsReadOnlyPropertyId, true);
	Boolean(UIA_RangeValueIsReadOnlyPropertyId, false);
	Number(UIA_RangeValueValuePropertyId, 12.5);
	Number(UIA_RangeValueMinimumPropertyId, -10);
	Number(UIA_RangeValueMaximumPropertyId, 100);
	S.Patterns.Add(TAccessiblePattern::Scroll);
	S.Scroll = TAccessibleScroll{ -1, 25, 100, 40, false, true };
	Number(UIA_ScrollHorizontalScrollPercentPropertyId, -1);
	Number(UIA_ScrollVerticalScrollPercentPropertyId, 25);
	Boolean(UIA_ScrollHorizontallyScrollablePropertyId, false);
	Boolean(UIA_ScrollVerticallyScrollablePropertyId, true);
	S.Patterns.Add(TAccessiblePattern::Selection);
	S.Patterns.Add(TAccessiblePattern::SelectionItem);
	Boolean(UIA_SelectionCanSelectMultiplePropertyId, false);
	Boolean(UIA_SelectionIsSelectionRequiredPropertyId, false);
	Boolean(UIA_SelectionItemIsSelectedPropertyId, true);
	S.Patterns.Add(TAccessiblePattern::Grid);
	S.Patterns.Add(TAccessiblePattern::GridItem);
	S.Grid = TAccessibleGrid{ 3, 7 };
	S.GridItem = TAccessibleGridItem{ {}, 2, 4, 1, 2 };
	Integer(UIA_GridRowCountPropertyId, 3);
	Integer(UIA_GridColumnCountPropertyId, 7);
	Integer(UIA_GridItemRowPropertyId, 2);
	Integer(UIA_GridItemColumnSpanPropertyId, 2);
	S.Patterns.Add(TAccessiblePattern::Table);
	Integer(UIA_TableRowOrColumnMajorPropertyId, RowOrColumnMajor_Indeterminate);
	S.Patterns.Add(TAccessiblePattern::ExpandCollapse);
	S.Expand = TAccessibleExpandState::Leaf;
	Integer(UIA_ExpandCollapseExpandCollapseStatePropertyId, ExpandCollapseState_LeafNode);
	S.Patterns.Add(TAccessiblePattern::Toggle);
	Integer(UIA_ToggleToggleStatePropertyId, ToggleState_Indeterminate);
	const std::array<PROPERTYID, 4> BindingProperties{ UIA_RuntimeIdPropertyId, UIA_SelectionSelectionPropertyId,
		UIA_GridItemContainingGridPropertyId, -1 };
	for (const auto Id : BindingProperties)
	{
		TProtocolValue V(S, Id);
		CHECK(!V.Known && V.Value.vt == VT_EMPTY);
	}
	std::puts(
		"ACCESSIBILITY_PROTOCOL_VALUES roles=28 patterns=15 typed_variants=1 empty_text=1 description_distinct_help=1 physical_bounds=1 independent_readonly=1 unsupported_empty=1 no_native=1");
}
