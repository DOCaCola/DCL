HRESULT AccessibilityReadListViewGrid(IUIAutomation& Automation, HWND Window, int Row, int Column, int& Rows, int& Columns)
{
	using Microsoft::WRL::ComPtr;
	ComPtr<IUIAutomationElement> Root, Cell, Container;
	auto Code = Automation.ElementFromHandle(Window, &Root);
	if (FAILED(Code))
		return Code;
	ComPtr<IUIAutomationGridPattern> Grid;
	ComPtr<IUIAutomationTablePattern> Table;
	Code = Root->GetCurrentPatternAs(UIA_GridPatternId, IID_PPV_ARGS(&Grid));
	if (FAILED(Code) || !Grid)
		return FAILED(Code) ? Code : E_NOINTERFACE;
	Code = Root->GetCurrentPatternAs(UIA_TablePatternId, IID_PPV_ARGS(&Table));
	if (FAILED(Code) || !Table)
		return FAILED(Code) ? Code : E_NOINTERFACE;
	Code = Grid->get_CurrentRowCount(&Rows);
	if (FAILED(Code))
		return Code;
	Code = Grid->get_CurrentColumnCount(&Columns);
	if (FAILED(Code))
		return Code;
	Code = Grid->GetItem(Row, Column, &Cell);
	if (FAILED(Code) || !Cell)
		return FAILED(Code) ? Code : E_POINTER;
	ComPtr<IUIAutomationGridItemPattern> Item;
	ComPtr<IUIAutomationTableItemPattern> TableItem;
	Code = Cell->GetCurrentPatternAs(UIA_GridItemPatternId, IID_PPV_ARGS(&Item));
	if (FAILED(Code) || !Item)
		return FAILED(Code) ? Code : E_NOINTERFACE;
	Code = Cell->GetCurrentPatternAs(UIA_TableItemPatternId, IID_PPV_ARGS(&TableItem));
	if (FAILED(Code) || !TableItem)
		return FAILED(Code) ? Code : E_NOINTERFACE;
	int Actual = -1;
	Code = Item->get_CurrentRow(&Actual);
	if (FAILED(Code) || Actual != Row)
		return FAILED(Code) ? Code : E_UNEXPECTED;
	Code = Item->get_CurrentColumn(&Actual);
	if (FAILED(Code) || Actual != Column)
		return FAILED(Code) ? Code : E_UNEXPECTED;
	Code = Item->get_CurrentRowSpan(&Actual);
	if (FAILED(Code) || Actual != 1)
		return FAILED(Code) ? Code : E_UNEXPECTED;
	Code = Item->get_CurrentColumnSpan(&Actual);
	if (FAILED(Code) || Actual != 1)
		return FAILED(Code) ? Code : E_UNEXPECTED;
	Code = Item->get_CurrentContainingGrid(&Container);
	if (FAILED(Code) || !Container)
		return FAILED(Code) ? Code : E_POINTER;
	BOOL Same = FALSE;
	Code = Automation.CompareElements(Root.Get(), Container.Get(), &Same);
	if (FAILED(Code) || !Same)
		return FAILED(Code) ? Code : E_UNEXPECTED;
	RowOrColumnMajor Order = RowOrColumnMajor_Indeterminate;
	Code = Table->get_CurrentRowOrColumnMajor(&Order);
	if (FAILED(Code) || Order != RowOrColumnMajor_RowMajor)
		return FAILED(Code) ? Code : E_UNEXPECTED;
	ComPtr<IUIAutomationElementArray> Headers, ItemHeaders, RowHeaders;
	Code = Table->GetCurrentColumnHeaders(&Headers);
	if (FAILED(Code) || !Headers)
		return FAILED(Code) ? Code : E_POINTER;
	Code = Headers->get_Length(&Actual);
	if (FAILED(Code) || Actual != Columns)
		return FAILED(Code) ? Code : E_UNEXPECTED;
	Code = TableItem->GetCurrentColumnHeaderItems(&ItemHeaders);
	if (FAILED(Code) || !ItemHeaders)
		return FAILED(Code) ? Code : E_POINTER;
	Code = ItemHeaders->get_Length(&Actual);
	if (FAILED(Code) || Actual != 1)
		return FAILED(Code) ? Code : E_UNEXPECTED;
	ComPtr<IUIAutomationElement> Header, ItemHeader;
	Code = Headers->GetElement(Column, &Header);
	if (FAILED(Code))
		return Code;
	Code = ItemHeaders->GetElement(0, &ItemHeader);
	if (FAILED(Code))
		return Code;
	Code = Automation.CompareElements(Header.Get(), ItemHeader.Get(), &Same);
	if (FAILED(Code) || !Same)
		return FAILED(Code) ? Code : E_UNEXPECTED;
	Code = Table->GetCurrentRowHeaders(&RowHeaders);
	if (FAILED(Code) || !RowHeaders)
		return FAILED(Code) ? Code : E_POINTER;
	Code = RowHeaders->get_Length(&Actual);
	if (FAILED(Code) || Actual)
		return FAILED(Code) ? Code : E_UNEXPECTED;
	Code = TableItem->GetCurrentRowHeaderItems(&RowHeaders);
	if (FAILED(Code) || !RowHeaders)
		return FAILED(Code) ? Code : E_POINTER;
	Code = RowHeaders->get_Length(&Actual);
	if (FAILED(Code) || Actual)
		return FAILED(Code) ? Code : E_UNEXPECTED;
	ComPtr<IUIAutomationElement> Invalid;
	const auto InvalidRow = Grid->GetItem(-1, Column, &Invalid);
	if (InvalidRow != E_INVALIDARG || Invalid)
		return E_UNEXPECTED;
	const auto InvalidColumn = Grid->GetItem(Row, Columns, &Invalid);
	if (InvalidColumn != E_INVALIDARG || Invalid)
		return E_UNEXPECTED;
	return S_OK;
}

struct TAccessibleListViewTag
{
};

Microsoft::WRL::ComPtr<IRawElementProviderFragment> AccessibleListViewRow(IRawElementProviderSimple& Raw, int Row)
{
	using Microsoft::WRL::ComPtr;
	auto Grid = NativeAccessiblePattern<IGridProvider>(Raw, UIA_GridPatternId);
	ComPtr<IRawElementProviderSimple> Cell;
	CHECK(Grid->GetItem(Row, 0, &Cell) == S_OK && Cell);
	if (!Cell)
		throw TScenarioFailure{};
	ComPtr<IRawElementProviderFragment> Fragment, Parent;
	CHECK(Cell.As(&Fragment) == S_OK);
	CHECK(Fragment->Navigate(NavigateDirection_Parent, &Parent) == S_OK && Parent);
	if (!Parent)
		throw TScenarioFailure{};
	return Parent;
}

void CheckNativeRowNavigation(IAccessible& Root, IAccessible& Source, long Direction, long Start, long ExpectedId)
{
	VARIANT Id{}, Destination{};
	Id.vt = VT_I4;
	Id.lVal = Start;
	const HRESULT Code = Source.accNavigate(Direction, Id, &Destination);
	if (ExpectedId)
	{
		Microsoft::WRL::ComPtr<IDispatch> Expected;
		Id.lVal = ExpectedId;
		CHECK(Root.get_accChild(Id, &Expected) == S_OK && Expected);
		CHECK(Code == S_OK && Destination.vt == VT_DISPATCH && Destination.pdispVal == Expected.Get());
	}
	else
		CHECK(Code == S_FALSE && Destination.vt == VT_EMPTY);
	VariantClear(&Destination);
}

void AccessibilityListViewCommands()
{
	using Microsoft::WRL::ComPtr;
	using N = Detail::TNativeAccessibilityTestAccess;
	using V = Detail::TListViewAccessibilityAccess;
	using A = Detail::TAccessibilityAccess;
	TNativeFixtureLease<TAccessibleListViewTag> F;
	auto& Root = *F.Host();
	auto& List = Root.Create<TListView>();
	List.Parent = &Root;
	List.SetGeometry(TChildGeometry{ { 0, 0 }, 260, 140 });
	List.SetData(TListColumnCollection(std::array{ TListViewColumn{ L"Name", 140 }, TListViewColumn{ L"Details", 160 } }),
		TListItemCollection(std::array{ TListViewItem{ "a", L"Alpha", "g", {}, { L"Detail A" } }, TListViewItem{ "b", L"Beta", "fixed", {}, {} } }),
		TListGroupCollection(
			std::array{ TListViewGroup{ "g", L"Group" }, TListViewGroup{ "fixed", L"Fixed", false }, TListViewGroup{ "empty", L"Empty" } }));
	List.SetCurrentSelection({ {}, "", "a" });
	unsigned Changes = 0, Activations = 0;
	List.GetOnSelectionChange().BindRuntime(Root,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &List && N::ComDepth() == 0 && !List.GetSelectionChangeContext());
			++Changes;
		});
	List.GetOnActivate().BindRuntime(Root,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &List && N::ComDepth() == 0 && !List.GetSelectionChangeContext());
			++Activations;
		});
	RealizeHost(Root, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(List);
	auto RowA = AccessibleListViewRow(*Raw.Get(), 0), RowB = AccessibleListViewRow(*Raw.Get(), 1);
	{
		const auto Original = List.GetItems();
		auto Items = std::vector<TListViewItem>(Original.GetValues().begin(), Original.GetValues().end());
		Items[1].Enabled = false;
		List.SetItems(TListItemCollection(Items));
		auto Disabled = AccessibleListViewRow(*Raw.Get(), 1);
		ComPtr<IRawElementProviderSimple> Item;
		CHECK(Disabled.As(&Item) == S_OK);
		VARIANT Enabled{};
		CHECK(Item->GetPropertyValue(UIA_IsEnabledPropertyId, &Enabled) == S_OK && Enabled.vt == VT_BOOL && Enabled.boolVal == VARIANT_FALSE);
		CHECK(FAILED(NativeAccessiblePattern<ISelectionItemProvider>(*Item.Get(), UIA_SelectionItemPatternId)->Select()));
		CHECK(FAILED(NativeAccessiblePattern<IInvokeProvider>(*Item.Get(), UIA_InvokePatternId)->Invoke()));
		CHECK(!N::PendingCommands(List));
		List.SetItems(Original);
	}
	{
		ComPtr<IAccessible> Legacy, FirstRow;
		ComPtr<IDispatch> ListDispatch, RowParent;
		CHECK(Raw.As(&Legacy) == S_OK && Raw.As(&ListDispatch) == S_OK && RowA.As(&FirstRow) == S_OK);
		CHECK(FirstRow->get_accParent(&RowParent) == S_OK && RowParent == ListDispatch);
		CheckNativeRowNavigation(*Legacy.Get(), *FirstRow.Get(), NAVDIR_NEXT, CHILDID_SELF, 2);
	}
	ComPtr<IRawElementProviderSimple> RawA, RawB;
	CHECK(RowA.As(&RawA) == S_OK && RowB.As(&RawB) == S_OK);
	auto SelectA = NativeAccessiblePattern<ISelectionItemProvider>(*RawA.Get(), UIA_SelectionItemPatternId);
	auto SelectB = NativeAccessiblePattern<ISelectionItemProvider>(*RawB.Get(), UIA_SelectionItemPatternId);
	auto InvokeB = NativeAccessiblePattern<IInvokeProvider>(*RawB.Get(), UIA_InvokePatternId);
	auto Selection = NativeAccessiblePattern<ISelectionProvider>(*Raw.Get(), UIA_SelectionPatternId);
	BOOL Multiple = TRUE, Required = TRUE;
	CHECK(Selection->get_CanSelectMultiple(&Multiple) == S_OK && !Multiple);
	CHECK(Selection->get_IsSelectionRequired(&Required) == S_OK && !Required);
	CHECK(SelectA->Select() == S_OK && Changes == 0);
	DrainAccessibleSourceCommands();
	CHECK((List.GetCurrentSelection() == TListViewSelection{ { "a" }, "a", "a" }) && Changes == 1 && List.GetConfiguredSelectedKey().empty());
	const auto Mark = SendMessageW(List.GetHandle(), LVM_GETSELECTIONMARK, 0, 0);
	CHECK(SelectA->Select() == S_OK && SelectA->AddToSelection() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Changes == 1);
	CHECK(SelectB->AddToSelection() == UIA_E_INVALIDOPERATION && !N::PendingCommands(List));
	CHECK(SelectA->RemoveFromSelection() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(List.GetCurrentSelection().Keys.empty() && List.GetFocusedKey() == "a" && Changes == 2);
	List.SetMultiSelect(true);
	Raw = NativeAccessibleRaw(List);
	RowA = AccessibleListViewRow(*Raw.Get(), 0);
	RowB = AccessibleListViewRow(*Raw.Get(), 1);
	CHECK(RowA.As(&RawA) == S_OK && RowB.As(&RawB) == S_OK);
	SelectA = NativeAccessiblePattern<ISelectionItemProvider>(*RawA.Get(), UIA_SelectionItemPatternId);
	SelectB = NativeAccessiblePattern<ISelectionItemProvider>(*RawB.Get(), UIA_SelectionItemPatternId);
	InvokeB = NativeAccessiblePattern<IInvokeProvider>(*RawB.Get(), UIA_InvokePatternId);
	CHECK(SelectB->AddToSelection() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK((List.GetCurrentSelection() == TListViewSelection{ { "b" }, "b", "a" }) && Changes == 3);
	CHECK(SendMessageW(List.GetHandle(), LVM_GETSELECTIONMARK, 0, 0) == Mark);
	CHECK(SelectA->AddToSelection() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK((List.GetCurrentSelection().Keys == std::vector<std::string>{ "a", "b" }) && Changes == 4 && List.GetFocusedKey() == "a");
	CHECK(SelectB->RemoveFromSelection() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK((List.GetCurrentSelection().Keys == std::vector<std::string>{ "a" }) && Changes == 5);
	const auto BeforeInvoke = List.GetCurrentSelection();
	CHECK(InvokeB->Invoke() == S_OK && Activations == 0);
	DrainAccessibleSourceCommands();
	CHECK(Activations == 1 && List.GetActivatedKey() == "b" && List.GetCurrentSelection() == BeforeInvoke && Changes == 5);
	const auto Members = V::Members(List);
	auto Peer = A::Peer(List);
	CHECK(Peer->Read(Members->Groups[2]).Offscreen && Peer->Children(Members->Groups[2]).empty());
	ComPtr<IRawElementProviderFragment> RootFragment, Header, Group, Fixed;
	CHECK(Raw.As(&RootFragment) == S_OK && RootFragment->Navigate(NavigateDirection_FirstChild, &Header) == S_OK && Header);
	CHECK(Header->Navigate(NavigateDirection_NextSibling, &Group) == S_OK && Group);
	CHECK(Group->Navigate(NavigateDirection_NextSibling, &Fixed) == S_OK && Fixed);
	ComPtr<IRawElementProviderSimple> GroupRaw, FixedRaw;
	CHECK(Group.As(&GroupRaw) == S_OK && Fixed.As(&FixedRaw) == S_OK);
	auto Expand = NativeAccessiblePattern<IExpandCollapseProvider>(*GroupRaw.Get(), UIA_ExpandCollapsePatternId);
	IUnknown* Unsupported = nullptr;
	CHECK(FixedRaw->GetPatternProvider(UIA_ExpandCollapsePatternId, &Unsupported) == S_OK && !Unsupported);
	const auto Identity = AccessibleItemRuntime(*RowA.Get());
	CHECK(Expand->Collapse() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(List.GetGroupCollapsed("g") && !List.GetGroups().Get(0).Collapsed);
	ComPtr<IRawElementProviderFragment> Missing;
	CHECK(Group->Navigate(NavigateDirection_FirstChild, &Missing) == S_OK && !Missing);
	CHECK(Peer->Read(Members->Items[0]).Offscreen && AccessibleItemRuntime(*RowA.Get()) == Identity);
	CHECK(Expand->Expand() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(!List.GetGroupCollapsed("g"));
	CHECK(SelectB->Select() == S_OK);
	List.Enabled = false;
	List.Enabled = true;
	DrainAccessibleSourceCommands();
	CHECK(List.GetCurrentSelection() == BeforeInvoke && Changes == 5);
	List.GetOnSelectionChange().BindRuntime(Root,
		[&](TComponent&)
		{
			CHECK(N::ComDepth() == 0 && !List.GetSelectionChangeContext());
			++Changes;
			List.SetItems(TListItemCollection(std::array{ TListViewItem{ "replacement", L"Replacement", "g", {} } }));
		});
	CHECK(SelectB->Select() == S_OK);
	DrainAccessibleSourceCommands();
	BOOL Selected = FALSE;
	CHECK(Changes == 6 && SelectB->get_IsSelected(&Selected) == UIA_E_ELEMENTNOTAVAILABLE);
	CHECK(List.GetItems().GetCount() == 1 && List.GetItems().Get(0).Key == "replacement" && List.GetCurrentSelection().Keys.empty());
	Raw = NativeAccessibleRaw(List);
	auto Views = NativeAccessiblePattern<IMultipleViewProvider>(*Raw.Get(), UIA_MultipleViewPatternId);
	SAFEARRAY* Supported = nullptr;
	CHECK(Views->GetSupportedViews(&Supported) == S_OK && Supported);
	LONG Last = -1;
	CHECK(SafeArrayGetUBound(Supported, 1, &Last) == S_OK && Last == 3);
	int View = -1;
	LONG Index = 0;
	CHECK(SafeArrayGetElement(Supported, &Index, &View) == S_OK && View == 1);
	Index = 1;
	CHECK(SafeArrayGetElement(Supported, &Index, &View) == S_OK && View == 0);
	CHECK(SafeArrayDestroy(Supported) == S_OK);
	const std::array Names{ L"Icon", L"Report", L"Small icon", L"List" };
	for (const int Id : { 0, 1, 2, 3 })
	{
		BSTR Name = nullptr;
		CHECK(Views->GetViewName(Id, &Name) == S_OK && Name && std::wstring_view(Name) == Names[Id]);
		SysFreeString(Name);
	}
	CHECK(Views->SetCurrentView(0) == S_OK && List.GetStyle() == TListViewStyle::Report);
	DrainAccessibleSourceCommands();
	CHECK(List.GetStyle() == TListViewStyle::Icon && Changes == 6 && Activations == 1);
	VARIANT OldView{};
	CHECK(Raw->GetPropertyValue(UIA_NamePropertyId, &OldView) == UIA_E_ELEMENTNOTAVAILABLE);
	VariantClear(&OldView);
	Raw = NativeAccessibleRaw(List);
	Views = NativeAccessiblePattern<IMultipleViewProvider>(*Raw.Get(), UIA_MultipleViewPatternId);
	CHECK(Views->get_CurrentView(&View) == S_OK && View == 0);
	for (const int Id : { 2, 3 })
	{
		CHECK(Views->SetCurrentView(Id) == S_OK);
		DrainAccessibleSourceCommands();
		CHECK(List.GetStyle() == (Id == 2 ? TListViewStyle::SmallIcon : TListViewStyle::List));
		Raw = NativeAccessibleRaw(List);
		Views = NativeAccessiblePattern<IMultipleViewProvider>(*Raw.Get(), UIA_MultipleViewPatternId);
		CHECK(Views->get_CurrentView(&View) == S_OK && View == Id);
	}
	std::vector<TListViewItem> Rows;
	for (int I = 0; I < 60; ++I)
		Rows.push_back({ std::to_string(I), L"Label", "g" });
	const auto Existing = List.GetItems();
	List.SetItems(TListItemCollection(Rows));
	auto Scroll = NativeAccessiblePattern<IScrollProvider>(*Raw.Get(), UIA_ScrollPatternId);
	CHECK(Scroll->SetScrollPercent(100, -1) == S_OK);
	DrainAccessibleSourceCommands();
	double Position = -1;
	CHECK(Scroll->get_HorizontalScrollPercent(&Position) == S_OK && Position == 100);
	List.SetItems(Existing);
	CHECK(Views->SetCurrentView(1) == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(List.GetStyle() == TListViewStyle::Report && List.GetItems().Get(0).Key == "replacement" && Changes == 6 && Activations == 1);
	CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure() && !N::PendingCommands(List));
	std::puts(
		"ACCESSIBILITY_LISTVIEW_COMMANDS singleton=1 multiple=1 optional=1 anchor_preserved=1 quiet_equal=1 origin_null=1 activation_once=1 current_collapse=1 empty_group=1 held_identity=1 enabled_aba=1 replacement=1 view_commands=1");
}

void AccessibilityVirtualSelectionRanges()
{
	using V = Detail::TListViewAccessibilityAccess;
	TNativeFixtureLease<TAccessibleListViewTag> F;
	auto& List = F.Host()->Create<TListView>();
	List.SetOwnerData(true);
	List.SetMultiSelect(true);
	List.SetColumns(TListColumnCollection(std::array{ TListViewColumn{ L"Name", 140 } }));
	List.SetItemCount(100);
	List.SetSelectedRows(std::array{ 99, 2, 1, 0, 98, 97, 95 });
	const auto Peer = Detail::TAccessibilityAccess::Create(List);
	const auto Check = [&](std::span<const int> Expected)
	{
		const auto Selected = Peer->Selection(0);
		CHECK(Selected.size() == Expected.size());
		for (size_t I = 0; I < Selected.size(); ++I)
			CHECK(V::Part(List, Selected[I].Part).Index == static_cast<size_t>(Expected[I]));
	};
	Check(std::array{ 0, 1, 2, 95, 97, 98, 99 });
	CHECK(V::AdjacentRow(List, {}, 95, true) == 97 && V::AdjacentRow(List, {}, 97, false) == 95);
	CHECK(V::AdjacentRow(List, {}, 97, true) == 98 && V::AdjacentRow(List, {}, 99, false) == 98);
	List.SetItemCount(98);
	List.SetItemCount(100);
	Check(std::array{ 0, 1, 2, 95, 97 });
	List.SetMultiSelect(false);
	Check(std::array{ 0 });
}

void AccessibilityListViewHidden()
{
	AccessibilityVirtualSelectionRanges();
	using Microsoft::WRL::ComPtr;
	using A = Detail::TAccessibilityAccess;
	using V = Detail::TListViewAccessibilityAccess;
	using N = Detail::TNativeAccessibilityTestAccess;
	TNativeFixtureLease<TAccessibleListViewTag> F;
	auto& Root = *F.Host();
	auto& List = Root.Create<TListView>();
	List.Parent = &Root;
	List.SetGeometry(TChildGeometry{ { 0, 0 }, 260, 140 });
	List.SetData(TListColumnCollection(std::array{ TListViewColumn{ L"Name", 140 }, TListViewColumn{ L"Details", 160 } }),
		TListItemCollection(std::array{ TListViewItem{ "a", L"Alpha", "", {}, { L"Detail A" } }, TListViewItem{ "b", L"Beta", "", {} } }), {});
	const auto Members = V::Members(List);
	auto Peer = A::Create(List);
	CHECK((Peer && Peer->Read(0).Role == TAccessibleRole::DataGrid && Peer->Read(0).Grid == TAccessibleGrid{ 2, 2 }));
	CHECK(Peer->Read(Members->Cells[1]).Name == L"Detail A" && Peer->Read(Members->Cells[3]).Name.empty());
	CHECK(Peer->Parent(Members->Cells[1])->Part == Members->Items[0]);
	CHECK(Peer->Children(Members->Items[0]).size() == 2 && !List.HandleAllocated());
	RealizeHost(Root, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(List);
	auto Grid = NativeAccessiblePattern<IGridProvider>(*Raw.Get(), UIA_GridPatternId);
	auto Table = NativeAccessiblePattern<ITableProvider>(*Raw.Get(), UIA_TablePatternId);
	TAccessiblePublicationTrace Created(List.GetHandle(), ListView_GetHeader(List.GetHandle()),
		[](const auto& O) noexcept
		{
			return std::string_view(O.Event) == "provider-created";
		});
	const auto HasProvider = [&](TAccessiblePartId Id)
	{
		return std::ranges::any_of(Created.Entries(),
			[&](const auto& O)
			{
				return O.Part == Id;
			});
	};
	ComPtr<IRawElementProviderSimple> Cell;
	CHECK(Grid->GetItem(0, 1, &Cell) == S_OK && Cell);
	if (!Cell)
		throw TScenarioFailure{};
	CHECK(Grid->GetItem(-1, 0, &Cell) == E_INVALIDARG && !Cell && !N::PendingCommands(List));
	CHECK(Grid->GetItem(1, 1, &Cell) == S_OK && Cell);
	const auto Held = Cell;
	auto Views = NativeAccessiblePattern<IMultipleViewProvider>(*Raw.Get(), UIA_MultipleViewPatternId);
	CHECK(Views->SetCurrentView(9) == E_INVALIDARG && !N::PendingCommands(List));
	const auto DomainsBefore = N::DomainCount(List);
	CHECK(HasProvider(Members->Items[0]) && HasProvider(Members->Items[1]));
	CHECK(HasProvider(Members->Cells[1]) && HasProvider(Members->Cells[3]));
	CHECK(!HasProvider(Members->Cells[0]) && !HasProvider(Members->Cells[2]) && !HasProvider(V::Header(List)));
	TAccessibilityDiagnosticClient Client(List.GetHandle());
	Client.GridRow = 1;
	Client.GridColumn = 1;
	Client.Phase(26);
	std::printf("ACCESSIBILITY_LISTVIEW_GRID_MTA hr=%08lx rows=%d columns=%d domains_before=%zu domains_after=%zu\n",
		static_cast<unsigned long>(Client.Code), Client.GridRows, Client.GridColumns, DomainsBefore, N::DomainCount(List));
	CHECK(Client.Code == S_OK && Client.GridRows == 2 && Client.GridColumns == 2);
	CHECK(HasProvider(V::Header(List)) && HasProvider(Members->Columns[0]) && HasProvider(Members->Columns[1]));
	CHECK(!HasProvider(Members->Cells[0]) && !HasProvider(Members->Cells[2]));
	if (Client.Code != S_OK)
		throw TScenarioFailure{};
	ComPtr<IRawElementProviderFragment> Fragment, First;
	CHECK(Raw.As(&Fragment) == S_OK && Fragment->Navigate(NavigateDirection_FirstChild, &First) == S_OK && First);
	CHECK(A::Peer(List)->Read(V::Header(List)).Role == TAccessibleRole::Header);
	SAFEARRAY* Headings = nullptr;
	CHECK(Table->GetColumnHeaders(&Headings) == S_OK && Headings);
	if (!Headings)
		throw TScenarioFailure{};
	LONG LastHeading = -1;
	CHECK(SafeArrayGetUBound(Headings, 1, &LastHeading) == S_OK && LastHeading == 1);
	LONG Column = 1;
	ComPtr<IUnknown> Heading;
	CHECK(SafeArrayGetElement(Headings, &Column, Heading.GetAddressOf()) == S_OK && Heading);
	CHECK(SafeArrayDestroy(Headings) == S_OK);
	ComPtr<IRawElementProviderSimple> HeaderItem;
	CHECK(Heading.As(&HeaderItem) == S_OK);
	VARIANT Label{};
	CHECK(HeaderItem->GetPropertyValue(UIA_NamePropertyId, &Label) == S_OK && Label.vt == VT_BSTR && std::wstring_view(Label.bstrVal) == L"Details");
	VariantClear(&Label);
	List.SetItems(TListItemCollection(std::array{ TListViewItem{ "a", L"Alpha", "", {}, { L"Detail A" } } }));
	VARIANT Value{};
	CHECK(Held->GetPropertyValue(UIA_NamePropertyId, &Value) == UIA_E_ELEMENTNOTAVAILABLE);
	VariantClear(&Value);
	List.SetStyle(TListViewStyle::Icon);
	Raw = NativeAccessibleRaw(List);
	IUnknown* Pattern = nullptr;
	CHECK(Raw->GetPatternProvider(UIA_GridPatternId, &Pattern) == S_OK && !Pattern);
	CHECK(Raw->GetPatternProvider(UIA_TablePatternId, &Pattern) == S_OK && !Pattern);
	CHECK(V::Members(List)->Items[0] == Members->Items[0] && V::Members(List)->Cells.empty());
	List.SetStyle(TListViewStyle::Report);
	CHECK(V::Members(List)->Cells[0] != Members->Cells[0]);
	List.SetData({}, TListItemCollection(std::array{ TListViewItem{ "zero", L"No visible cell", "", {} } }), {});
	Raw = NativeAccessibleRaw(List);
	Grid = NativeAccessiblePattern<IGridProvider>(*Raw.Get(), UIA_GridPatternId);
	int Rows = -1, Columns = -1;
	CHECK(Grid->get_RowCount(&Rows) == S_OK && Grid->get_ColumnCount(&Columns) == S_OK && Rows == 1 && Columns == 0);
	CHECK(Grid->GetItem(0, 0, &Cell) == E_INVALIDARG && !Cell && !N::PendingCommands(List));
	Table = NativeAccessiblePattern<ITableProvider>(*Raw.Get(), UIA_TablePatternId);
	SAFEARRAY* Headers = nullptr;
	CHECK(Table->GetColumnHeaders(&Headers) == S_OK && Headers);
	LONG Last = 0;
	CHECK(SafeArrayGetUBound(Headers, 1, &Last) == S_OK && Last == -1);
	CHECK(SafeArrayDestroy(Headers) == S_OK);
	CHECK(A::Peer(List)->Read(V::Members(List)->Items[0]).Offscreen);
	CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
	std::puts(
		"ACCESSIBILITY_LISTVIEW_GRID report=1 icon_absence=1 dimensions=1 cells=1 blank=1 headers=1 containing_grid=1 invalid_coordinates=1 retirement=1 zero_columns=1");
}
