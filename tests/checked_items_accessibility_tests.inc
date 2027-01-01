void CheckedItemsAccessibility()
{
	struct TCheckedRowsAccessibilityTag
	{
	};

	TNativeFixtureLease<TCheckedRowsAccessibilityTag> F;
	auto& Root = *F.Host();
	const std::array<std::wstring_view, 3> Labels{ L"Duplicate", L"Duplicate", L"" };
	auto& List = Root.Create<TCheckListBox>();
	List.Parent = &Root;
	List.SetItems(Labels, { 0 }, { 1 }, { 2 }, { 2 });
	auto& Group = Root.Create<TCheckGroup>();
	Group.Parent = &Root;
	Group.SetItems(Labels, { 1 }, { 2 });
	RealizeHost(Root, TDesktopPolicy::Hidden);
	auto L = NativeAccessibleRaw(List), G = NativeAccessibleRaw(Group);
	auto Row = ToolbarChild(*L.Get(), 1), Off = ToolbarChild(*L.Get(), 2), Member = ToolbarChild(*G.Get(), 1);
	ToolbarInteger(*Row.Get(), UIA_ControlTypePropertyId, UIA_ListItemControlTypeId);
	ToolbarInteger(*Member.Get(), UIA_ControlTypePropertyId, UIA_CheckBoxControlTypeId);
	auto Check = NativeAccessiblePattern<IToggleProvider>(*Row.Get(), UIA_TogglePatternId);
	auto Select = NativeAccessiblePattern<ISelectionItemProvider>(*Row.Get(), UIA_SelectionItemPatternId);
	auto DisabledCheck = NativeAccessiblePattern<IToggleProvider>(*Off.Get(), UIA_TogglePatternId);
	auto DisabledSelect = NativeAccessiblePattern<ISelectionItemProvider>(*Off.Get(), UIA_SelectionItemPatternId);
	auto MemberCheck = NativeAccessiblePattern<IToggleProvider>(*Member.Get(), UIA_TogglePatternId);
	Microsoft::WRL::ComPtr<IAccessible> Legacy;
	CHECK(Off.As(&Legacy) == S_OK);
	VARIANT Self{}, LegacyState{};
	Self.vt = VT_I4;
	Self.lVal = CHILDID_SELF;
	CHECK(Legacy->get_accState(Self, &LegacyState) == S_OK && LegacyState.vt == VT_I4 && (LegacyState.lVal & STATE_SYSTEM_MIXED));
	VariantClear(&LegacyState);
	ToggleState State{};
	BOOL Selected = TRUE;
	CHECK(Check->get_ToggleState(&State) == S_OK && State == ToggleState_On && Select->get_IsSelected(&Selected) == S_OK && !Selected);
	CHECK(Check->Toggle() == S_OK && List.GetCheckedIndices().Contains(1));
	DrainAccessibleSourceCommands();
	CHECK(!List.GetCheckedIndices().Contains(1) && List.GetCurrentIndex() == 0);
	CHECK(DisabledCheck->get_ToggleState(&State) == S_OK && State == ToggleState_Indeterminate);
	CHECK(DisabledCheck->Toggle() == UIA_E_INVALIDOPERATION && DisabledSelect->Select() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(List.GetCurrentIndex() == 2 && List.GetGrayedIndices().Contains(2));
	List.InsertItem(0, L"Duplicate");
	CHECK(DisabledSelect->get_IsSelected(&Selected) == S_OK && Selected && List.GetSelectedIndex() == 1 && List.GetCurrentIndex() == 3);
	CHECK(DisabledCheck->get_ToggleState(&State) == S_OK && State == ToggleState_Indeterminate);
	List.MoveItem(3, 0);
	CHECK(DisabledSelect->get_IsSelected(&Selected) == S_OK && Selected && List.GetCurrentIndex() == 0);
	List.DeleteItem(0);
	CHECK(DisabledCheck->get_ToggleState(&State) == UIA_E_ELEMENTNOTAVAILABLE);
	CHECK(Check->get_ToggleState(&State) == S_OK && State == ToggleState_Off);
	CHECK(MemberCheck->Toggle() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(!Group.GetCheckedIndices().Contains(1));
	List.RecreateHandle();
	Group.RecreateHandle();
	CHECK(Check->get_ToggleState(&State) == UIA_E_ELEMENTNOTAVAILABLE && MemberCheck->get_ToggleState(&State) == UIA_E_ELEMENTNOTAVAILABLE);
}
