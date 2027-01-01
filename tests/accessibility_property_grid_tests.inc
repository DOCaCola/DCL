Microsoft::WRL::ComPtr<IAccessible> AccessibleGridChild(IAccessible& Parent, LONG Index)
{
	using Microsoft::WRL::ComPtr;
	VARIANT Child{};
	Child.vt = VT_I4;
	Child.lVal = Index;
	ComPtr<IDispatch> Dispatch;
	CHECK(Parent.get_accChild(Child, &Dispatch) == S_OK && Dispatch);
	ComPtr<IAccessible> Result;
	CHECK(Dispatch.As(&Result) == S_OK && Result);
	if (!Result)
		throw TScenarioFailure{};
	return Result;
}

void AccessibilityPropertyGridDialogCancel(TPropertyGrid& Grid)
{
	using Microsoft::WRL::ComPtr;
	CHECK(Grid.SelectRow("property:AccessibleDescription"));
	auto Raw = NativeAccessibleRaw(Grid);
	auto Selection = NativeAccessiblePattern<ISelectionProvider>(*Raw.Get(), UIA_SelectionPatternId);
	SAFEARRAY* Items = nullptr;
	CHECK(Selection->GetSelection(&Items) == S_OK && Items && Items->rgsabound[0].cElements == 1);
	if (!Items)
		throw TScenarioFailure{};
	IUnknown* Value = nullptr;
	LONG Index = 0;
	CHECK(SafeArrayGetElement(Items, &Index, &Value) == S_OK && Value);
	ComPtr<IUnknown> Item;
	Item.Attach(Value);
	SafeArrayDestroy(Items);
	ComPtr<IRawElementProviderSimple> Row;
	CHECK(Item.As(&Row) == S_OK && Row);
	auto Invoke = NativeAccessiblePattern<IInvokeProvider>(*Row.Get(), UIA_InvokePatternId);
	CHECK(Invoke->Invoke() == S_OK && !Grid.HasPendingEdit() && Detail::TNativeAccessibilityTestAccess::PendingCommands(Grid) == 1);
	DrainAccessibleSourceCommands();
	CHECK(!Grid.HasPendingEdit());
	std::puts("ACCESSIBILITY_PROPERTY_GRID_DIALOG queued=1 outside_com=1 real_window=1 ordinary_cancel=1 no_commit=1");
}

void AccessibilityPropertyGridMembers(TPropertyGrid& Grid)
{
	using Microsoft::WRL::ComPtr;
	using A = Detail::TPropertyGridAccessibilityAccess;
	using N = Detail::TNativeAccessibilityTestAccess;
	const auto SavedTarget = Grid.GetTarget();
	Grid.SetTarget({});
	std::vector<TPropertyGridRow> Rows;
	Rows.reserve(6);
	for (unsigned Category = 0; Category < 2; ++Category)
	{
		TPropertyGridRow Parent;
		Parent.Key = "section:" + std::to_string(Category);
		Parent.Name = L"Category " + std::to_wstring(Category);
		Parent.Editor = TPropertyEditorKind::Parent;
		Rows.push_back(Parent);
		for (unsigned I = 0; I < 2; ++I)
		{
			TPropertyGridRow Row;
			Row.Key = "value:" + std::to_string(Category * 2 + I);
			Row.Parent = Parent.Key;
			Row.Name = L"Property " + std::to_wstring(Category * 2 + I);
			Row.Value = L"Value";
			Rows.push_back(std::move(Row));
		}
	}
	Grid.SetRows(Rows);
	CHECK(!Detail::TAccessibilityAccess::Peer(Grid) && N::DomainCount(Grid) == 0 && Grid.GetControlCount() == 0);
	auto Raw = NativeAccessibleRaw(Grid);
	ComPtr<IRawElementProviderFragmentRoot> Root;
	CHECK(Raw.As(&Root) == S_OK);
	ComPtr<IRawElementProviderFragment> Fragment;
	CHECK(Raw.As(&Fragment) == S_OK);
	VARIANT Type{};
	CHECK(Raw->GetPropertyValue(UIA_ControlTypePropertyId, &Type) == S_OK && Type.vt == VT_I4 && Type.lVal == UIA_TreeControlTypeId);
	VariantClear(&Type);
	ComPtr<IUnknown> Unsupported;
	CHECK(Raw->GetPatternProvider(UIA_GridPatternId, &Unsupported) == S_OK && !Unsupported);
	CHECK(N::DomainCount(Grid) == 1 && Grid.GetControlCount() == 0);
	TAccessibilityDiagnosticClient OldClient(Grid.GetHandle()), CurrentClient(Grid.GetHandle());
	CurrentClient.DiscoverIdentity(Grid.GetHandle());
	CHECK(CurrentClient.Code == S_OK && CurrentClient.Framework == L"DCL" && N::DomainCount(Grid) == 1);
	ComPtr<IAccessible> Legacy;
	CHECK(Raw.As(&Legacy) == S_OK);
	long Count = 0;
	CHECK(Legacy->get_accChildCount(&Count) == S_OK && Count == 2 && N::DomainCount(Grid) == 1);
	auto Category = AccessibleGridChild(*Legacy.Get(), 2);
	auto Last = AccessibleGridChild(*Category.Get(), 2);
	VARIANT Self{};
	Self.vt = VT_I4;
	Self.lVal = CHILDID_SELF;
	BSTR Text = nullptr;
	CHECK(Last->get_accName(Self, &Text) == S_OK && Text && std::wstring_view(Text, SysStringLen(Text)) == L"Property 3");
	SysFreeString(Text);
	CHECK(N::DomainCount(Grid) == 3 && Grid.GetControlCount() == 0);
	ComPtr<IRawElementProviderFragment> Hit;
	CHECK(Root->GetFocus(&Hit) == S_OK && !Hit);
	CHECK(Root->ElementProviderFromPoint(-100000, -100000, &Hit) == S_OK && !Hit);
	CHECK(N::HitTarget(Grid, -100000, -100000) == S_OK && N::DomainCount(Grid) == 3);
	TPropertyGridRow Value;
	Value.Key = "text";
	Value.Name = L"Text property";
	Value.Value = L"Original";
	TPropertyGridRow Parent;
	Parent.Key = "category";
	Parent.Name = L"Category";
	Parent.Editor = TPropertyEditorKind::Parent;
	TPropertyGridRow Choice;
	Choice.Key = "choice";
	Choice.Parent = Parent.Key;
	Choice.Name = L"Choice property";
	Choice.Editor = TPropertyEditorKind::Choice;
	Choice.Value = L"First";
	Choice.Choices = { { L"First", L"1" }, { L"Second", L"2" } };
	TPropertyGridRow ReadOnly;
	ReadOnly.Key = "read-only";
	ReadOnly.Name = L"Read-only property";
	ReadOnly.Value = L"Fixed";
	ReadOnly.ReadOnly = true;
	TPropertyGridRow Reference;
	Reference.Key = "reference";
	Reference.Name = L"Reference property";
	Reference.Editor = TPropertyEditorKind::Reference;
	Reference.Value = L"Alpha reference";
	Reference.ChoiceToken = L"ref-a";
	Reference.Choices = { { L"None", L"" }, { L"Alpha reference", L"ref-a" }, { L"Beta reference", L"ref-b" } };
	Grid.SetRows(std::array{ Value, Parent, Choice, ReadOnly, Reference });
	Text = nullptr;
	CHECK(Last->get_accName(Self, &Text) == CO_E_OBJNOTCONNECTED && !Text);
	ComPtr<IRawElementProviderFragment> First, Next, ChoiceFragment;
	CHECK(Fragment->Navigate(NavigateDirection_FirstChild, &First) == S_OK && First);
	CHECK(First->Navigate(NavigateDirection_NextSibling, &Next) == S_OK && Next);
	ComPtr<IRawElementProviderSimple> ValueRaw, ParentRaw;
	CHECK(First.As(&ValueRaw) == S_OK && Next.As(&ParentRaw) == S_OK);
	auto ValuePattern = NativeAccessiblePattern<IValueProvider>(*ValueRaw.Get(), UIA_ValuePatternId);
	auto Selection = NativeAccessiblePattern<ISelectionItemProvider>(*ParentRaw.Get(), UIA_SelectionItemPatternId);
	auto Expand = NativeAccessiblePattern<IExpandCollapseProvider>(*ParentRaw.Get(), UIA_ExpandCollapsePatternId);
	BOOL Flag = TRUE;
	CHECK(ValuePattern->get_IsReadOnly(&Flag) == S_OK && !Flag);
	CHECK(ParentRaw->GetPatternProvider(UIA_ValuePatternId, &Unsupported) == S_OK && !Unsupported);
	CHECK(Next->Navigate(NavigateDirection_FirstChild, &ChoiceFragment) == S_OK && ChoiceFragment);
	const auto ChoiceIdentity = AccessibleItemRuntime(*ChoiceFragment.Get());
	CHECK(Expand->Collapse() == S_OK);
	DrainAccessibleSourceCommands();
	ComPtr<IRawElementProviderFragment> Missing;
	CHECK(Next->Navigate(NavigateDirection_FirstChild, &Missing) == S_OK && !Missing);
	CHECK(AccessibleItemRuntime(*ChoiceFragment.Get()) == ChoiceIdentity);
	CHECK(Expand->Expand() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Next->Navigate(NavigateDirection_FirstChild, &Missing) == S_OK && Missing == ChoiceFragment);
	CHECK(Selection->Select() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Grid.GetSelectedKey() == "category");
	ComPtr<IRawElementProviderFragment> ReadOnlyFragment, ReferenceFragment;
	CHECK(Next->Navigate(NavigateDirection_NextSibling, &ReadOnlyFragment) == S_OK && ReadOnlyFragment);
	CHECK(ReadOnlyFragment->Navigate(NavigateDirection_NextSibling, &ReferenceFragment) == S_OK && ReferenceFragment);
	ComPtr<IRawElementProviderSimple> ReadOnlyRaw, ReferenceRaw, ChoiceRaw;
	CHECK(ReadOnlyFragment.As(&ReadOnlyRaw) == S_OK && ReferenceFragment.As(&ReferenceRaw) == S_OK && ChoiceFragment.As(&ChoiceRaw) == S_OK);
	auto ReadOnlyValue = NativeAccessiblePattern<IValueProvider>(*ReadOnlyRaw.Get(), UIA_ValuePatternId);
	CHECK(ReadOnlyValue->get_IsReadOnly(&Flag) == S_OK && Flag && ReadOnlyValue->SetValue(L"Forbidden") == UIA_E_INVALIDOPERATION &&
		!N::PendingCommands(Grid));
	auto ChoiceValue = NativeAccessiblePattern<IValueProvider>(*ChoiceRaw.Get(), UIA_ValuePatternId);
	const auto ChoiceRefusal = ChoiceValue->SetValue(L"Unlisted");
	std::printf(
		"ACCESSIBILITY_PROPERTY_GRID_CHOICE_REFUSAL hr=%08lx pending=%zu\n", static_cast<unsigned long>(ChoiceRefusal), N::PendingCommands(Grid));
	CHECK(ChoiceRefusal == E_INVALIDARG && !N::PendingCommands(Grid));
	CHECK(ChoiceValue->SetValue(L"Second") == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Grid.FindRow("choice")->Value == L"Second" && !Grid.HasPendingEdit());
	auto ReferenceValue = NativeAccessiblePattern<IValueProvider>(*ReferenceRaw.Get(), UIA_ValuePatternId);
	const auto ReferenceRefusal = ReferenceValue->SetValue(L"Unlisted token");
	std::printf("ACCESSIBILITY_PROPERTY_GRID_REFERENCE_REFUSAL hr=%08lx pending=%zu\n", static_cast<unsigned long>(ReferenceRefusal),
		N::PendingCommands(Grid));
	CHECK(ReferenceRefusal == E_INVALIDARG && !N::PendingCommands(Grid));
	CHECK(ReferenceValue->SetValue(L"ref-b") == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Grid.FindRow("reference")->ChoiceToken == L"ref-b" && Grid.FindRow("reference")->Value == L"Beta reference");
	CHECK(Grid.SelectRow("text") && Grid.BeginEdit());
	auto* Editor = Grid.GetEditControl();
	const auto EditorWindow = Editor->GetHandle();
	auto EditorRaw = NativeAccessibleRaw(*Editor);
	ComPtr<IRawElementProviderFragment> EditorFragment;
	CHECK(EditorRaw.As(&EditorFragment) == S_OK);
	auto OldEditorValue = NativeAccessiblePattern<IValueProvider>(*EditorRaw.Get(), UIA_ValuePatternId);
	const auto FirstLease = AccessibleItemRuntime(*EditorFragment.Get());
	ComPtr<IRawElementProviderSimple> Host;
	CHECK(EditorRaw->get_HostRawElementProvider(&Host) == S_OK && !Host);
	Type = {};
	CHECK(EditorRaw->GetPropertyValue(UIA_NativeWindowHandlePropertyId, &Type) == S_OK && Type.vt == VT_I4 && Type.lVal == 0);
	VariantClear(&Type);
	ComPtr<IRawElementProviderFragmentRoot> WrongRoot;
	CHECK(EditorRaw.As(&WrongRoot) == E_NOINTERFACE && !WrongRoot);
	ComPtr<IRawElementProviderFragment> EditorParent, RowEditor;
	CHECK(EditorFragment->Navigate(NavigateDirection_Parent, &EditorParent) == S_OK && EditorParent == First);
	CHECK(First->Navigate(NavigateDirection_FirstChild, &RowEditor) == S_OK && RowEditor == EditorFragment);
	ComPtr<IRawElementProviderFragmentRoot> EditorRoot;
	CHECK(EditorFragment->get_FragmentRoot(&EditorRoot) == S_OK && EditorRoot == Root);
	ComPtr<IAccessible> EditorLegacy;
	CHECK(EditorRaw.As(&EditorLegacy) == S_OK);
	ComPtr<IDispatch> EditorMsaaParent;
	CHECK(EditorLegacy->get_accParent(&EditorMsaaParent) == S_OK);
	ComPtr<IUnknown> ExpectedParent, ActualParent;
	CHECK(First.As(&ExpectedParent) == S_OK && EditorMsaaParent.As(&ActualParent) == S_OK && ActualParent == ExpectedParent);
	ComPtr<IAccessible> WindowClient;
	CHECK(Detail::TNativeAccessibilityTestAccess::ClientObject(*Editor, IID_PPV_ARGS(&WindowClient)) == S_OK);
	Text = nullptr;
	CHECK(WindowClient->get_accName(Self, &Text) == S_OK && Text && std::wstring_view(Text, SysStringLen(Text)) == Value.Name);
	SysFreeString(Text);
	OldClient.DiscoverIdentity(EditorWindow);
	const auto FirstHwndRuntime = OldClient.ElementRuntime;
	const auto TraceLease = [&](const char* Phase, const auto& ProviderId, const TAccessibilityDiagnosticClient& Client)
	{
		std::printf(
			"ACCESSIBILITY_PROPERTY_GRID_LEASE phase=%s hwnd=%p native_presentation=%llu client_hr=%08lx framework=[%ls] name=[%ls] description=[%ls] provider_runtime=",
			Phase, EditorWindow, static_cast<unsigned long long>(N::Presentation(*Editor)), static_cast<unsigned long>(Client.Code),
			Client.Framework.c_str(), Client.Name.c_str(), Client.Description.c_str());
		for (const auto V : ProviderId)
			std::printf("%ld,", static_cast<long>(V));
		std::printf(" client_runtime=");
		for (const auto V : Client.ElementRuntime)
			std::printf("%d,", V);
		std::printf(" description_hwnd_proxy=%d description_msaa_proxy=%d description_dcl_label=%d description_unmanaged=%d\n",
			Client.Description.find(L"HWND Proxy") != std::wstring::npos, Client.Description.find(L"MSAA Proxy") != std::wstring::npos,
			Client.Description.find(L"DCL") != std::wstring::npos, Client.Description.find(L"unmanaged") != std::wstring::npos);
	};
	TraceLease("hwnd-first", FirstLease, OldClient);
	CHECK(OldClient.Code == S_OK && OldClient.Framework == L"DCL");
	OldClient.DiscoverLogicalEditor(Grid.GetHandle(), Value.Name);
	const auto FirstClientLease = OldClient.ElementRuntime;
	TraceLease("logical-first", FirstLease, OldClient);
	CHECK(OldClient.Code == S_OK && OldClient.Framework == L"DCL" && FirstClientLease == FirstHwndRuntime && FirstClientLease.size() >= 4 &&
		std::equal(FirstLease.end() - 4, FirstLease.end(), FirstClientLease.end() - 4));
	Grid.CancelEdit();
	CHECK(!Grid.HasPendingEdit() && IsWindow(EditorWindow) && N::DomainCount(*Editor) == 0);
	CHECK(Grid.BeginEdit() && Grid.GetEditControl() == Editor && Grid.GetEditControl()->GetHandle() == EditorWindow);
	auto Reused = NativeAccessibleRaw(*Editor);
	ComPtr<IRawElementProviderFragment> ReusedFragment;
	CHECK(Reused.As(&ReusedFragment) == S_OK);
	const auto SecondLease = AccessibleItemRuntime(*ReusedFragment.Get());
	CHECK(SecondLease != FirstLease);
	CurrentClient.DiscoverIdentity(EditorWindow);
	const auto SecondHwndRuntime = CurrentClient.ElementRuntime;
	TraceLease("hwnd-second", SecondLease, CurrentClient);
	CHECK(CurrentClient.Code == S_OK && CurrentClient.Framework == L"DCL" && SecondHwndRuntime != FirstHwndRuntime && SecondHwndRuntime.size() >= 4 &&
		std::equal(SecondLease.end() - 4, SecondLease.end(), SecondHwndRuntime.end() - 4));
	CurrentClient.DiscoverLogicalEditor(Grid.GetHandle(), Value.Name);
	TraceLease("logical-second", SecondLease, CurrentClient);
	CHECK(CurrentClient.Code == S_OK && CurrentClient.Framework == L"DCL" && CurrentClient.ElementRuntime == SecondHwndRuntime &&
		CurrentClient.ElementRuntime != FirstClientLease && CurrentClient.ElementRuntime.size() >= 4 &&
		std::equal(SecondLease.end() - 4, SecondLease.end(), CurrentClient.ElementRuntime.end() - 4));
	CurrentClient.ReadWindowComposition();
	CHECK(CurrentClient.Code == S_OK && !CurrentClient.CompositionWindow && CurrentClient.CompositionRuntime == SecondHwndRuntime &&
		CurrentClient.CompositionValueCode == S_OK);
	OldClient.Phase(5);
	std::printf("ACCESSIBILITY_PROPERTY_GRID_OLD_CLIENT hr=%08lx value=[%ls] readonly=%d\n", static_cast<unsigned long>(OldClient.Code),
		OldClient.TextValue.c_str(), OldClient.ReadOnly);
	CHECK(OldClient.Code == UIA_E_ELEMENTNOTAVAILABLE);
	OldClient.ReadWindowComposition();
	std::printf("ACCESSIBILITY_PROPERTY_GRID_HWND_COMPOSITION hr=%08lx hwnd=%p live_native_hwnd=%p value_hr=%08lx retained_runtime=%d\n",
		static_cast<unsigned long>(OldClient.Code), OldClient.CompositionWindow, EditorWindow,
		static_cast<unsigned long>(OldClient.CompositionValueCode), OldClient.CompositionRuntime == FirstHwndRuntime);
	CHECK(OldClient.Code == UIA_E_ELEMENTNOTAVAILABLE && IsWindow(EditorWindow));
	CHECK(OldEditorValue->SetValue(L"Stale write") == UIA_E_ELEMENTNOTAVAILABLE && !N::PendingCommands(Grid));
	Type = {};
	CHECK(EditorRaw->GetPropertyValue(UIA_NamePropertyId, &Type) == UIA_E_ELEMENTNOTAVAILABLE);
	VariantClear(&Type);
	Text = nullptr;
	CHECK(WindowClient->get_accName(Self, &Text) == CO_E_OBJNOTCONNECTED && !Text);
	Grid.CancelEdit();
	CHECK(ValuePattern->SetValue(L"Accepted") == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Grid.FindRow("text")->Value == L"Accepted" && !Grid.HasPendingEdit());
	std::vector<TPropertyGridRow> MixedRows;
	for (std::size_t I = 0; I < Grid.GetRowCount(); ++I)
		MixedRows.push_back(Grid.GetRow(I));
	MixedRows[0].Mixed = true;
	Grid.SetRows(MixedRows);
	CHECK(Grid.BeginEdit());
	CurrentClient.DiscoverIdentity(Grid.GetEditControl()->GetHandle());
	CurrentClient.Input = L"Mixed write";
	CurrentClient.Phase(6);
	CHECK(CurrentClient.Code == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Grid.AcceptEdit(TPropertyAcceptCause::Explicit));
	CHECK(Grid.FindRow("text")->Value == L"Mixed write" && !Grid.FindRow("text")->Mixed && !Grid.HasPendingEdit());
	CHECK(Grid.SelectRow("choice") && Grid.BeginEdit());
	auto& Combo = dynamic_cast<Dcl::Detail::TGridPickEdit&>(*Grid.GetEditControl());
	auto ComboRaw = NativeAccessibleRaw(Combo);
	auto FieldValue = NativeAccessiblePattern<IValueProvider>(*ComboRaw.Get(), UIA_ValuePatternId);
	BSTR Display = nullptr;
	CHECK(FieldValue->get_Value(&Display) == S_OK && Display && std::wstring_view(Display) == Combo.GetEditText());
	SysFreeString(Display);
	auto ExpandField = NativeAccessiblePattern<IExpandCollapseProvider>(*ComboRaw.Get(), UIA_ExpandCollapsePatternId);
	CHECK(ExpandField->Expand() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Combo.GetDroppedDown() && Combo.GetPopupList());
	ComPtr<IRawElementProviderFragment> FieldFragment, OpenList;
	CHECK(ComboRaw.As(&FieldFragment) == S_OK && FieldFragment->Navigate(NavigateDirection_FirstChild, &OpenList) == S_OK && OpenList);
	if (!OpenList)
		throw TScenarioFailure{};
	ComPtr<IRawElementProviderSimple> ListRaw;
	CHECK(OpenList.As(&ListRaw) == S_OK);
	auto ListSelection = NativeAccessiblePattern<ISelectionProvider>(*ListRaw.Get(), UIA_SelectionPatternId);
	SAFEARRAY* Items = nullptr;
	CHECK(ListSelection->GetSelection(&Items) == S_OK && Items && Items->rgsabound[0].cElements == 1);
	if (Items)
	{
		LONG Index = 0;
		ComPtr<IUnknown> Entry;
		CHECK(SafeArrayGetElement(Items, &Index, Entry.GetAddressOf()) == S_OK);
		ComPtr<IRawElementProviderSimple> RowRaw;
		CHECK(Entry.As(&RowRaw) == S_OK);
		auto SelectionItem = NativeAccessiblePattern<ISelectionItemProvider>(*RowRaw.Get(), UIA_SelectionItemPatternId);
		BOOL IsSelected = FALSE;
		CHECK(SelectionItem->get_IsSelected(&IsSelected) == S_OK && IsSelected);
		SafeArrayDestroy(Items);
	}
	CHECK(ExpandField->Collapse() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(!Combo.GetDroppedDown());
	Grid.CancelEdit();
	CHECK(&Grid.GetClassIdentity() == &TPropertyGrid::StaticIdentity());
	CHECK(&Editor->GetClassIdentity() == &TTextEdit::StaticIdentity());
	CHECK(&Combo.GetClassIdentity() == &TTextEdit::StaticIdentity());
	TPropertyGridRow VisibleParent = Parent;
	VisibleParent.Key = "visible";
	VisibleParent.Name = L"Visible parent";
	TPropertyGridRow HiddenParent = Parent;
	HiddenParent.Key = "hidden";
	HiddenParent.Name = L"Collapsed parent";
	HiddenParent.Expanded = false;
	Value.Parent = VisibleParent.Key;
	Grid.SetRows(std::array{ VisibleParent, HiddenParent, Value });
	CHECK(Grid.SelectRow("text") && Grid.BeginEdit());
	Value.Parent = HiddenParent.Key;
	Grid.SetRows(std::array{ VisibleParent, HiddenParent, Value });
	CHECK(!Grid.HasPendingEdit() && !Grid.GetError().empty() && !Grid.GetRowRect("text") && Grid.GetSelectedKey() == "hidden");
	Value.Parent.clear();
	auto Replacement = std::array{ Value, ReadOnly };
	Grid.SetRows(Replacement);
	CHECK(Grid.SelectRow("read-only"));
	ComPtr<IRawElementProviderFragment> CallbackTarget;
	CHECK(Fragment->Navigate(NavigateDirection_FirstChild, &CallbackTarget) == S_OK && CallbackTarget);
	ComPtr<IRawElementProviderSimple> CallbackRaw;
	CHECK(CallbackTarget.As(&CallbackRaw) == S_OK);
	auto CallbackSelection = NativeAccessiblePattern<ISelectionItemProvider>(*CallbackRaw.Get(), UIA_SelectionItemPatternId);
	bool Reentered = false;
	Grid.GetOnSelectionChange().BindRuntime(Grid,
		[&](TComponent&)
		{
			if (!Reentered)
			{
				Reentered = true;
				Grid.Clear();
			}
		});
	CHECK(CallbackSelection->Select() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Reentered && Grid.GetRowCount() == 0 && !Grid.HasPendingEdit() && !N::PendingCommands(Grid));
	Grid.GetOnSelectionChange().Clear();
	auto& Owner = *Grid.GetParent();
	auto& Numeric = Owner.Create<TPropertyGrid>();
	Numeric.SetPropertySort(TPropertySort::Unsorted);
	Grid.SetTarget(TComponentRef<TComponent>(Numeric));
	CHECK(Grid.SelectRow("property:Divider"));
	auto BoundSelection = NativeAccessiblePattern<ISelectionProvider>(*Raw.Get(), UIA_SelectionPatternId);
	Items = nullptr;
	CHECK(BoundSelection->GetSelection(&Items) == S_OK && Items && Items->rgsabound[0].cElements == 1);
	if (!Items)
		throw TScenarioFailure{};
	IUnknown* SelectedItem = nullptr;
	LONG SelectedIndex = 0;
	CHECK(SafeArrayGetElement(Items, &SelectedIndex, &SelectedItem) == S_OK);
	ComPtr<IUnknown> Selected;
	Selected.Attach(SelectedItem);
	SafeArrayDestroy(Items);
	ComPtr<IRawElementProviderSimple> BoundRow;
	CHECK(Selected.As(&BoundRow) == S_OK);
	auto BoundValue = NativeAccessiblePattern<IValueProvider>(*BoundRow.Get(), UIA_ValuePatternId);
	const auto OriginalDivider = Numeric.GetDivider();
	const auto BoundCode = BoundValue->SetValue(L"not an integer");
	std::printf("ACCESSIBILITY_PROPERTY_GRID_BOUND_INPUT hr=%08lx row_readonly=%d editor=%u divider=%d pending=%zu\n",
		static_cast<unsigned long>(BoundCode), Grid.GetSelectedRow()->ReadOnly, static_cast<unsigned>(Grid.GetSelectedRow()->Editor), OriginalDivider,
		N::PendingCommands(Grid));
	CHECK(BoundCode == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Grid.HasPendingEdit() && !Grid.GetError().empty() && Numeric.GetDivider() == OriginalDivider);
	Grid.CancelEdit();
	CHECK(Grid.GetError().empty() && !Grid.HasPendingEdit());
	Grid.SetTarget(SavedTarget);
	Owner.Erase(Numeric);
	auto& Temporary = Owner.Create<TPropertyGrid>();
	Temporary.Parent = &Owner;
	Temporary.SetPropertySort(TPropertySort::Unsorted);
	Temporary.SetRows(Replacement);
	Temporary.Realize();
	CHECK(Temporary.SelectRow("read-only"));
	const TComponentRef<TPropertyGrid> Weak(Temporary);
	auto TemporaryRaw = NativeAccessibleRaw(Temporary);
	ComPtr<IRawElementProviderFragment> TemporaryRoot, TemporaryFirst;
	CHECK(TemporaryRaw.As(&TemporaryRoot) == S_OK && TemporaryRoot->Navigate(NavigateDirection_FirstChild, &TemporaryFirst) == S_OK);
	ComPtr<IRawElementProviderSimple> TemporaryRow;
	CHECK(TemporaryFirst.As(&TemporaryRow) == S_OK);
	auto Destructive = NativeAccessiblePattern<ISelectionItemProvider>(*TemporaryRow.Get(), UIA_SelectionItemPatternId);
	Temporary.GetOnSelectionChange().BindRuntime(Owner,
		[&](TComponent&)
		{
			Owner.Erase(Temporary);
		});
	CHECK(Destructive->Select() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(!Weak && !N::PendingCommands(Grid));
	Type = {};
	CHECK(TemporaryRaw->GetPropertyValue(UIA_NamePropertyId, &Type) == UIA_E_ELEMENTNOTAVAILABLE);
	VariantClear(&Type);
	std::puts(
		"ACCESSIBILITY_PROPERTY_GRID_MEMBERS tree_shape=1 categories_selectable=1 collapse_identity=1 value_commit=1 actual_editor=1 logical_parent=1 root=1 same_hwnd_new_lease=1 real_client_aba=1 retired_msaa=1 combo_delegated=1 no_query_editors=1");
}

class TPresentationsGrid final : public TPropertyGrid
{
public:
	using TPropertyGrid::TPropertyGrid;

protected:
	TPropertyAcceptResult AcceptValue(const TPropertyGridEdit& Edit) override
	{
		if (Edit.Key == "1" && Edit.Text == L"60")
			return { false, L"Reserved position" };
		return TPropertyGrid::AcceptValue(Edit);
	}
};

void CheckPropertyStyleGlyphs(TColorMode Mode, TDpi Dpi)
{
	using Glyph = TPropertyGridButtonGlyph;
	const std::array Icons{ Glyph::Bold, Glyph::Italic, Glyph::Underline, Glyph::Strikeout };
	const std::array<UINT, 4> States{ 0, CDIS_CHECKED, CDIS_DISABLED, CDIS_CHECKED | CDIS_DISABLED };
	const int Size = MulDiv(20, Dpi.GetValue(), 96);
	TImageBitmap Shot(Size * 4, Size * 4);
	RECT Area{ 0, 0, Shot.Width, Shot.Height };
	FillRect(Shot.Dc, &Area, static_cast<HBRUSH>(GetStockObject(Mode == TColorMode::Dark ? BLACK_BRUSH : WHITE_BRUSH)));
	for (int Row = 0; Row < 4; ++Row)
	{
		std::array<std::vector<COLORREF>, 4> Pixels;
		for (int I = 0; I < 4; ++I)
		{
			const RECT Box{ I * Size, Row * Size, (I + 1) * Size - 1, (Row + 1) * Size - 1 };
			Detail::DrawPropertyGridButtonGlyph(Shot.Dc, Box, Dpi, Icons[I], States[Row]);
			const auto Fill = GetPixel(Shot.Dc, Box.left + 1, Box.top + 1);
			const auto Edge = GetPixel(Shot.Dc, Box.left, Box.top);
			if (Row < 2)
				CHECK((Edge != Fill) == (Row == 1));
			unsigned Ink = 0;
			for (int Y = Box.top + 2; Y < Box.bottom - 2; ++Y)
				for (int X = Box.left + 2; X < Box.right - 2; ++X)
				{
					const auto Pixel = GetPixel(Shot.Dc, X, Y);
					Pixels[I].push_back(Pixel);
					const int Contrast = int(GetGValue(Pixel)) - int(GetGValue(Fill));
					if ((Mode == TColorMode::Dark ? Contrast : -Contrast) > 35)
						++Ink;
				}
			CHECK(Ink >= 5);
			for (int Prior = 0; Prior < I; ++Prior)
				CHECK(Pixels[I] != Pixels[Prior]);
		}
	}
}

void PropertyGridPresentations()
{
	using Microsoft::WRL::ComPtr;
	using Face = TPropertyGridPresentation;
	using Access = Detail::TPropertyGridAccessibilityAccess;
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	Form.Name = "InspectorHost";
	Form.SetGeometry(TFormGeometry{ { 30, 30 }, { 540, 380 } });
	auto& Grid = Form.Adopt(MakeComponent<TPresentationsGrid>(TConstructionContext(Form.GetContext(), {}, GetBuiltinFormComponents())));
	Grid.Parent = &Form;
	Grid.Name = "Inspector";
	Grid.SetPropertySort(TPropertySort::Unsorted);
	Grid.SetGeometry(TChildGeometry{ { 0, 0 }, 510, 300 });
	auto& Track = Form.Create<TTrackBar>();
	Track.Name = "Track";
	auto& Guests = Form.Create<TNumericUpDown>();
	Guests.Name = "Guests";
	Guests.Parent = &Form;
	Guests.SetDecimalPlaces(2);
	Guests.SetRange(1, 21, 4);
	Guests.SetIncrement(2);
	auto& Budget = Form.Create<TNumberBox>();
	Budget.Name = "Budget";
	Budget.Parent = &Form;
	Budget.Mode = TNumberBoxMode::Float;
	auto& Topics = Form.Create<TCheckComboBox>();
	Topics.Name = "Topics";
	Topics.Parent = &Form;
	Topics.SetChecks(TStringList(std::array<std::wstring_view, 3>{ L"One", L"Two, three", L"Four" }), { 0, 2 }, {});
	Track.Parent = &Form;
	Track.SetGeometry(TChildGeometry{ { 10, 310 }, 180, 24 });
	auto& Preview = Form.Create<TLabel>();
	Preview.Parent = &Form;
	Preview.Caption = L"Preview";
	Preview.SetGeometry(TChildGeometry{ { 410, 310 }, 100, 26 });
	auto& Edit = Form.Create<TTextEdit>();
	Edit.Name = "Target";
	Edit.Parent = &Form;
	Edit.SetGeometry(TChildGeometry{ { 220, 310 }, 180, 24 });
	std::array<TPropertyGridRow, 5> Rows;
	for (std::size_t I = 0; I < Rows.size(); ++I)
	{
		Rows[I].Key = std::to_string(I);
		Rows[I].Name = L"Field " + std::to_wstring(I);
	}
	Rows[0].Presentation = Face::CheckBox;
	Rows[0].Mixed = true;
	Rows[1].Presentation = Face::Slider;
	Rows[1].Value = L"20";
	Rows[1].Step = 5;
	Rows[2].Presentation = Face::Buttons;
	Rows[2].Value = L"8";
	Rows[2].Buttons = { { L"Bold", {}, 1, {}, TPropertyGridButtonGlyph::Bold }, { L"Reset", {}, 0, L"Reset" } };
	Rows[3].CueText = L"Enter name";
	Rows[4].Presentation = Face::CheckBox;
	Rows[4].Value = L"false";
	Rows[4].ReadOnly = true;
	Grid.SetRows(Rows);
	int Clicked = 0, Accepted = 0;
	Grid.GetOnAccepted().BindRuntime(Form,
		[&](TComponent&)
		{
			++Accepted;
			if (auto* Row = Grid.GetSelectedRow(); Row && Row->Key == "1")
			{
				auto Updated = *Row;
				const int Value = std::stoi(Row->Value);
				Updated.CueText = L"Size " + Updated.Value;
				Grid.UpdateRow(std::move(Updated));
				Preview.SetFont(TExplicitFont{ L"Segoe UI", (9 + Value / 10) * 64, 400 });
			}
		});
	Grid.GetOnButtonClick().BindRuntime(Form,
		[&](TComponent&, const TPropertyGridButtonClick& Click)
		{
			CHECK(Click.Key == "2" && Click.Index == 1);
			++Clicked;
		});
	RealizeHost(Form, TDesktopPolicy::VisibleNoActivate);
	const auto W = Grid.GetHandle();
	const auto Key = [&](WPARAM Code)
	{
		SendMessageW(W, WM_KEYDOWN, Code, 1);
	};
	const auto Click = [&](int Row, int Part = 0)
	{
		const auto R = Access::PartRect(Grid, Grid.GetRow(Row), Part);
		const auto Point = MAKELPARAM((R.left + R.right) / 2, (R.top + R.bottom) / 2);
		SendMessageW(W, WM_LBUTTONDOWN, MK_LBUTTON, Point);
		SendMessageW(W, WM_LBUTTONUP, 0, Point);
	};
	for (const auto Mode : { TColorMode::Light, TColorMode::Dark })
	{
		Lease.App().SetColorMode(Mode);
		for (auto Dpi : { TDpi(96), TDpi(144) })
			CheckPropertyStyleGlyphs(Mode, Dpi);
		RedrawWindow(W, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
		Click(0);
		CHECK(Grid.GetRow(0).Value == L"true" && !Grid.GetRow(0).Mixed && !Grid.HasPendingEdit());
		Key(VK_SPACE);
		CHECK(Grid.GetRow(0).Value == L"false");
	}
	Click(4);
	Key(VK_SPACE);
	CHECK(Grid.GetRow(4).Value == L"false" && Accepted == 4);
	Click(1);
	CHECK(Grid.GetRow(1).Value == L"50");
	Key(VK_RIGHT);
	CHECK(Grid.GetRow(1).Value == L"55");
	Key(VK_RIGHT);
	CHECK(Grid.GetRow(1).Value == L"55" && Grid.GetError() == L"Reserved position");
	const auto Drag = [&](bool Forward)
	{
		const auto R = Access::PartRect(Grid, *Grid.GetSelectedRow(), 0);
		const auto Point = [&](int Step)
		{
			return MAKELPARAM(R.left + 1 + (R.right - R.left - 2) * (Forward ? Step : 4 - Step) / 4, (R.top + R.bottom) / 2);
		};
		SendMessageW(W, WM_LBUTTONDOWN, MK_LBUTTON, Point(0));
		CHECK(GetCapture() == W);
		for (int Step = 1; Step <= 4; ++Step)
		{
			if (Step == 2)
				Grid.SetGeometry(TChildGeometry{ { 0, 0 }, 510, Forward ? 290 : 300 });
			const auto Before = Grid.GetSelectedRow()->Value;
			SendMessageW(W, WM_MOUSEMOVE, MK_LBUTTON, Point(Step));
			CHECK(GetCapture() == W && Grid.GetSelectedRow()->Value != Before);
		}
		SendMessageW(W, WM_LBUTTONUP, 0, Point(4));
		CHECK(GetCapture() != W);
	};
	Drag(true);
	CHECK(Grid.GetRow(1).Value == L"100" && Grid.GetError().empty());
	Click(2);
	CHECK(Grid.GetRow(2).Value == L"9");
	Click(2, 1);
	CHECK(Clicked == 1);
	auto Raw = NativeAccessibleRaw(Grid);
	const auto Navigate = [](IRawElementProviderSimple& Item, NavigateDirection Direction)
	{
		ComPtr<IRawElementProviderFragment> From, To;
		ComPtr<IRawElementProviderSimple> Next;
		CHECK(SUCCEEDED(Item.QueryInterface(IID_PPV_ARGS(&From))) && From);
		CHECK(From->Navigate(Direction, &To) == S_OK && To && To.As(&Next) == S_OK);
		if (!Next)
			throw TScenarioFailure{};
		return Next;
	};
	auto First = Navigate(*Raw.Get(), NavigateDirection_FirstChild);
	auto Toggle = NativeAccessiblePattern<IToggleProvider>(*First.Get(), UIA_TogglePatternId);
	CHECK(Toggle && Toggle->Toggle() == S_OK);
	Lease.App().ProcessMessages();
	CHECK(Grid.GetRow(0).Value == L"true");
	auto Slider = Navigate(*First.Get(), NavigateDirection_NextSibling);
	auto Range = NativeAccessiblePattern<IRangeValueProvider>(*Slider.Get(), UIA_RangeValuePatternId);
	CHECK(Range && FAILED(Range->SetValue(42)) && Range->SetValue(45) == S_OK);
	Lease.App().ProcessMessages();
	CHECK(Grid.GetRow(1).Value == L"45");
	auto Buttons = Navigate(*Slider.Get(), NavigateDirection_NextSibling);
	auto Bold = Navigate(*Buttons.Get(), NavigateDirection_FirstChild);
	VARIANT Name{};
	CHECK(Bold->GetPropertyValue(UIA_NamePropertyId, &Name) == S_OK && Name.vt == VT_BSTR && std::wstring_view(Name.bstrVal) == L"Bold");
	VariantClear(&Name);
	auto Style = NativeAccessiblePattern<IToggleProvider>(*Bold.Get(), UIA_TogglePatternId);
	CHECK(Style && Style->Toggle() == S_OK);
	Lease.App().ProcessMessages();
	CHECK(Grid.GetRow(2).Value == L"8");
	auto Reset = Navigate(*Bold.Get(), NavigateDirection_NextSibling);
	auto Action = NativeAccessiblePattern<IInvokeProvider>(*Reset.Get(), UIA_InvokePatternId);
	CHECK(Action && Action->Invoke() == S_OK);
	Lease.App().ProcessMessages();
	CHECK(Clicked == 2);
	Grid.Clear();
	Grid.SetTarget(TComponentRef<TComponent>(Track));
	CHECK(Grid.SelectRow("property:Position") && Grid.GetSelectedRow()->Presentation == Face::Slider);
	Key(VK_RIGHT);
	CHECK(Track.GetPosition() == 1);
	const auto Write = [&](std::string_view Name, const wchar_t* Value)
	{
		CHECK(Grid.SelectRow(Name) && Grid.BeginEdit());
		if (auto* C = Grid.GetEditControl())
			SetWindowTextW(C->GetHandle(), Value);
		CHECK(Grid.AcceptEdit());
	};
	const auto Value = [&]
	{
		return Grid.FindRow("property:Value");
	};
	Grid.SetTarget(TComponentRef<TComponent>(Guests));
	CHECK(Grid.SelectRow("property:Value") && Value()->Presentation == Face::Slider && Value()->Min == 1 && Value()->Max == 21 && Value()->Step == 2);
	Key(VK_RIGHT);
	CHECK(Guests.GetValue() == TDecimal(600, 2));
	Drag(false);
	CHECK(Guests.GetValue() == TDecimal(100, 2));
	Write("property:Maximum", L"15");
	CHECK(Value()->Max == 15);
	Write("property:Increment", L"0.25");
	CHECK(Value()->Presentation == Face::Default);
	Write("property:Value", L"4.25");
	Write("property:Increment", L"1");
	CHECK(Value()->Presentation == Face::Default);
	Grid.SetTarget(TComponentRef<TComponent>(Budget));
	CHECK(Value()->Presentation == Face::Default);
	Write("property:MaxValue", L"100");
	Write("property:SmallStep", L"5");
	CHECK(Grid.SelectRow("property:Value") && Value()->Presentation == Face::Slider && Value()->Step == 5);
	Key(VK_RIGHT);
	CHECK(Budget.GetValue() == 5);
	Drag(true);
	CHECK(Budget.GetValue() == 100);
	Write("property:MinValue", L"1.5");
	CHECK(Value()->Presentation == Face::Default);
	Grid.SetTarget(TComponentRef<TComponent>(Topics));
	const auto* Parent = Grid.FindRow("property:CheckedIndices");
	CHECK(Parent && Parent->IsExpandable() && Parent->Value == L"One, Four");
	const auto* Option = Grid.FindRow("property:CheckedIndices.1");
	CHECK(Option && Option->Name == L"Two, three" && Option->Presentation == Face::CheckBox);
	if (Option)
	{
		CHECK(Grid.SelectRow(Parent->Key));
		{
			TScopedKeyboardState Control;
			TKeyboardTable State{};
			State[VK_CONTROL] = 0x80;
			Control.Set(State);
			const bool Initial = Grid.GetSelectedRow()->Expanded;
			Key(VK_RETURN);
			CHECK(Grid.GetSelectedRow()->Expanded != Initial);
			Key(VK_RETURN);
			CHECK(Grid.GetSelectedRow()->Expanded == Initial);
		}
		CHECK(Grid.SetExpanded("property:CheckedIndices", true) && Grid.SelectRow("property:CheckedIndices.1"));
		Key(VK_SPACE);
		CHECK(Topics.GetCheckedIndices() == TIndexSet({ 0, 1, 2 }));
		CHECK(Grid.FindRow("property:CheckedIndices")->Value == Topics.GetText());
		Topics.SetItems(TStringList(std::array<std::wstring_view, 1>{ L"New" }));
		Grid.RefreshView();
		CHECK(!Grid.FindRow("property:CheckedIndices.1") && Grid.FindRow("property:CheckedIndices.0")->Name == L"New");
	}
	Grid.SetTarget(TComponentRef<TComponent>(Edit));
	CHECK(Grid.SelectRow("property:ReadOnly") && Grid.GetSelectedRow()->Presentation == Face::CheckBox);
	Key(VK_SPACE);
	CHECK(Edit.GetReadOnly());
	CHECK(Grid.SelectRow("property:Anchors") && Grid.GetSelectedRow()->Presentation == Face::Buttons);
	const auto Before = Edit.GetAnchors();
	Key(VK_SPACE);
	CHECK(Edit.GetAnchors() != Before);
	CHECK(Grid.SelectRow("property:Font") && Grid.GetSelectedRow()->Presentation == Face::Buttons);
	using Glyph = TPropertyGridButtonGlyph;
	const std::array ExpectedGlyphs{ Glyph::Bold, Glyph::Italic, Glyph::Underline, Glyph::Strikeout };
	CHECK(Grid.GetSelectedRow()->Buttons.size() == ExpectedGlyphs.size());
	for (std::size_t Index = 0; Index < ExpectedGlyphs.size(); ++Index)
	{
		if (Index)
			Key(VK_RIGHT);
		const auto& FontRow = *Grid.GetSelectedRow();
		CHECK(FontRow.Buttons.at(Index).Glyph == ExpectedGlyphs[Index]);
		const auto Button = Access::PartRect(Grid, FontRow, Index);
		CHECK(Button.right - Button.left == Button.bottom - Button.top);
		const bool Checked = Access::Checked(FontRow, Index);
		Key(VK_SPACE);
		CHECK(Access::Checked(*Grid.GetSelectedRow(), Index) != Checked);
	}
	CHECK(std::holds_alternative<TExplicitFont>(Edit.GetFont()));
	CHECK(Grid.SelectRow("property:BackgroundColor") && !Grid.GetSelectedRow()->ChoicePreviews.empty());
	const auto Box = Grid.GetRowRect("property:BackgroundColor").value();
	const auto At = MAKELPARAM(Box.Width - Box.Height - 6, Box.Top + Box.Height / 2);
	SendMessageW(W, WM_LBUTTONDOWN, MK_LBUTTON, At);
	SendMessageW(W, WM_LBUTTONUP, 0, At);
	auto* Pick = dynamic_cast<Detail::TGridPickEdit*>(Grid.GetEditControl());
	CHECK(Pick && Pick->GetDroppedDown() && Pick->GetPopupList());
	if (Pick && Pick->GetPopupList())
	{
		CHECK(GetWindowLongPtrW(Pick->GetPopupList()->GetHandle(), GWL_STYLE) & LBS_OWNERDRAWFIXED);
		const auto Color = Grid.GetSelectedRow()->ChoicePreviews[2].Color;
		const auto RGBColor = std::get<TRgbColor>(Color);
		const auto Expected = RGB(RGBColor.Red, RGBColor.Green, RGBColor.Blue);
		const auto List = Pick->GetPopupList()->GetHandle();
		Pick->SetSelectedIndex(2);
		CHECK(SendMessageW(List, LB_SETTOPINDEX, 0, 0) != LB_ERR);
		RECT Client{}, Item{};
		GetClientRect(List, &Client);
		TImageBitmap Shot(Client.right, Client.bottom);
		SendMessageW(List, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Shot.Dc), PRF_CLIENT | PRF_ERASEBKGND);
		CHECK(SendMessageW(List, LB_GETITEMRECT, 2, reinterpret_cast<LPARAM>(&Item)) != LB_ERR);
		CHECK(Item.top >= 0 && Item.bottom <= Client.bottom);
		const auto Pixel = GetPixel(Shot.Dc, Item.left + 6, (Item.top + Item.bottom) / 2);
		CHECK(Pixel == Expected);

		CHECK(Grid.AcceptEdit(TPropertyAcceptCause::Enter));
		CHECK(Edit.GetBackgroundColor() == Color);
		GetClientRect(W, &Client);
		TImageBitmap Closed(Client.right, Client.bottom);
		SendMessageW(W, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Closed.Dc), PRF_CLIENT | PRF_ERASEBKGND);
		const auto Selected = Grid.GetRowRect("property:BackgroundColor").value();
		CHECK(GetPixel(Closed.Dc, MulDiv(Grid.GetDivider() + 8, GetDpiForWindow(W), 96), Selected.Top + Selected.Height / 2) == Expected);
	}
	std::puts("PROPERTY_GRID_PRESENTATIONS checkbox slider actions toggles previews metadata");
}
