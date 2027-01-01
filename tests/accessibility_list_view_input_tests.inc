void CheckNativeListFocusEvent(TListView& List, IRawElementProviderSimple& Raw)
{
	using Microsoft::WRL::ComPtr;
	const HWND Window = List.GetHandle();
	constexpr long Row = 463;
	VARIANT Id{};
	Id.vt = VT_I4;
	Id.lVal = Row + 1;
	const auto Top = ListView_GetTopIndex(Window);
	CHECK(Row >= Top + ListView_GetCountPerPage(Window) && List.GetFocusedRow() != Row);
	ComPtr<IAccessible> Root;
	CHECK(Raw.QueryInterface(IID_PPV_ARGS(&Root)) == S_OK);
	long Count = 0;
	CHECK(Root->get_accChildCount(&Count) == S_OK && Count == List.GetItemCount());
	TAccessibleWinEvents Events;
	TProviderExceptionCounter Exceptions;
	NotifyWinEvent(EVENT_OBJECT_FOCUS, Window, OBJID_CLIENT, Id.lVal);
	const auto MatchingEvent = [&]()
	{
		return std::find_if(Events.Entries.begin(), Events.Entries.begin() + Events.Count,
			[&](const auto& Entry)
			{
				return Entry.Event == EVENT_OBJECT_FOCUS && Entry.Window == Window && Entry.Object == OBJID_CLIENT && Entry.Child == Id.lVal;
			});
	};
	const auto Deadline = GetTickCount64() + 5000;
	while (MatchingEvent() == Events.Entries.begin() + Events.Count && GetTickCount64() < Deadline)
		::DclTests::WaitWithTestMessages(GetCurrentProcess(), 50);
	const auto Received = MatchingEvent();
	CHECK(Received != Events.Entries.begin() + Events.Count);
	if (Received == Events.Entries.begin() + Events.Count)
		return;
	ComPtr<IAccessible> Event;
	VARIANT EventChild{}, Role{};
	CHECK(AccessibleObjectFromEvent(Received->Window, Received->Object, Received->Child, &Event, &EventChild) == S_OK && Event);
	ComPtr<IDispatch> Child;
	CHECK(Root->get_accChild(Id, &Child) == S_OK && Child);
	CHECK(Root->get_accRole(Id, &Role) == S_OK && Role.vt == VT_I4 && Role.lVal == ROLE_SYSTEM_CELL);
	BSTR Name{};
	CHECK(Event && Event->get_accName(EventChild, &Name) == S_OK && Name && std::wstring_view(Name) == L"463/0");
	SysFreeString(Name);
	VariantClear(&EventChild);
	CheckNativeRowNavigation(*Root.Get(), *Root.Get(), NAVDIR_FIRSTCHILD, CHILDID_SELF, 1);
	CheckNativeRowNavigation(*Root.Get(), *Root.Get(), NAVDIR_LASTCHILD, CHILDID_SELF, Count);
	CheckNativeRowNavigation(*Root.Get(), *Root.Get(), NAVDIR_NEXT, Id.lVal, Id.lVal + 1);
	CheckNativeRowNavigation(*Root.Get(), *Root.Get(), NAVDIR_PREVIOUS, 1, 0);
	CheckNativeRowNavigation(*Root.Get(), *Root.Get(), NAVDIR_NEXT, Count, 0);
	ComPtr<IAccessible> RowScope;
	CHECK(Child.As(&RowScope) == S_OK && RowScope);
	if (RowScope)
		CheckNativeRowNavigation(*Root.Get(), *RowScope.Get(), NAVDIR_PREVIOUS, CHILDID_SELF, Id.lVal - 1);
	Child.Reset();
	Id.lVal = Count + 1;
	CHECK(Root->get_accChild(Id, &Child) == E_INVALIDARG && !Child);
	CHECK(Root->get_accRole(Id, &Role) == E_INVALIDARG && Role.vt == VT_EMPTY);
	CHECK(Exceptions.Count == 0 && ListView_GetTopIndex(Window) == Top);
}

// Exercise a native count change that transfers focus to the last surviving row.
LRESULT CALLBACK FocusLastRowOnShrink(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR)
{
	const auto Result = DefSubclassProc(Window, Message, W, L);
	if (Message == LVM_SETITEMCOUNT && Result)
	{
		LVITEMW State{};
		State.state = State.stateMask = LVIS_FOCUSED;
		CHECK(SendMessageW(Window, LVM_SETITEMSTATE, W - 1, reinterpret_cast<LPARAM>(&State)));
	}
	return Result;
}

void CheckVirtualReportShrink(TListView& List, IRawElementProviderSimple& Root)
{
	using Microsoft::WRL::ComPtr;
	constexpr int Count = 520, Last = Count - 1;
	List.SetItemCount(Count);
	List.EnsureVisible(Last);
	List.SetSelectedRows(std::array{ Last });
	List.SetFocusedRow(Last);
	auto Held = AccessibleListViewRow(Root, Last);
	auto Grid = NativeAccessiblePattern<IGridProvider>(Root, UIA_GridPatternId);
	ComPtr<IRawElementProviderSimple> Cell, Kept;
	CHECK(Grid->GetItem(Last, 1, &Cell) == S_OK && Cell);
	CHECK(Grid->GetItem(Last - 1, 0, &Kept) == S_OK && Kept);
	TProviderExceptionCounter Exceptions;
	List.SetItemCount(Last);
	const HWND Window = List.GetHandle();
	const int Focus = ListView_GetNextItem(Window, -1, LVNI_FOCUSED);
	const int Selected = ListView_GetNextItem(Window, -1, LVNI_SELECTED);
	CHECK(List.GetFocusedRow() == Focus && Focus < Last);
	CHECK(List.GetSelectedRows() == (Selected >= 0 ? std::vector<int>{ Selected } : std::vector<int>{}));
	List.SetSelectedRows({});
	List.UpdateItems(Last - 2, Last - 1);
	Detail::TNativeAccessibilityTestAccess::Drain();
	ComPtr<IRawElementProviderSimple> Row;
	CHECK(Held.As(&Row) == S_OK);
	for (auto* Retired : { Row.Get(), Cell.Get() })
	{
		VARIANT Value{};
		CHECK(Retired->GetPropertyValue(UIA_NamePropertyId, &Value) == UIA_E_ELEMENTNOTAVAILABLE && Value.vt == VT_EMPTY);
		CHECK(Retired->GetPropertyValue(UIA_NativeWindowHandlePropertyId, &Value) == UIA_E_ELEMENTNOTAVAILABLE && Value.vt == VT_EMPTY);
		ComPtr<IUnknown> Pattern;
		CHECK(Retired->GetPatternProvider(UIA_LegacyIAccessiblePatternId, &Pattern) == UIA_E_ELEMENTNOTAVAILABLE && !Pattern);
		ComPtr<IRawElementProviderSimple> Host;
		CHECK(Retired->get_HostRawElementProvider(&Host) == UIA_E_ELEMENTNOTAVAILABLE && !Host);
		ProviderOptions Options{};
		CHECK(Retired->get_ProviderOptions(&Options) == UIA_E_ELEMENTNOTAVAILABLE && !Options);
		ComPtr<IRawElementProviderFragment> Fragment, Parent;
		CHECK(Retired->QueryInterface(IID_PPV_ARGS(&Fragment)) == S_OK);
		CHECK(Fragment->Navigate(NavigateDirection_Parent, &Parent) == UIA_E_ELEMENTNOTAVAILABLE && !Parent);
		ComPtr<IRawElementProviderFragmentRoot> RootFragment;
		CHECK(Fragment->get_FragmentRoot(&RootFragment) == UIA_E_ELEMENTNOTAVAILABLE && !RootFragment);
		UiaRect Bounds{};
		CHECK(Fragment->get_BoundingRectangle(&Bounds) == UIA_E_ELEMENTNOTAVAILABLE);
		SAFEARRAY* Id{};
		CHECK(Fragment->GetRuntimeId(&Id) == UIA_E_ELEMENTNOTAVAILABLE && !Id);
	}
	VARIANT Name{};
	CHECK(Kept->GetPropertyValue(UIA_NamePropertyId, &Name) == S_OK && Name.vt == VT_BSTR);
	VariantClear(&Name);
	List.SetItemCount(2000);
	CHECK(Row->GetPropertyValue(UIA_NamePropertyId, &Name) == UIA_E_ELEMENTNOTAVAILABLE && Name.vt == VT_EMPTY);
	std::printf("VIRTUAL_REPORT_SHRINK focus=%d selected=%d first_chance=%u\n", Focus, Selected, Exceptions.Count);
	CHECK(Exceptions.Count == 0);
}

struct TRowStateDisplayRead
{
	TListView& List;
	IRawElementProviderSimple& Row;
	bool Armed = false, Reading = false, Grow = false;
	unsigned Updates = 0;

	static LRESULT CALLBACK OnState(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR Data)
	{
		const auto Result = DefSubclassProc(Window, Message, W, L);
		auto& Read = *reinterpret_cast<TRowStateDisplayRead*>(Data);
		if (Message == LVM_SETITEMSTATE && std::exchange(Read.Armed, false))
		{
			const int Selected = ListView_GetNextItem(Window, -1, LVNI_SELECTED);
			CHECK(Read.List.GetSelectedRows() == (Selected >= 0 ? std::vector<int>{ Selected } : std::vector<int>{}));
			CHECK(Read.List.GetFocusedRow() == ListView_GetNextItem(Window, -1, LVNI_FOCUSED));
			Read.Reading = true;
			if (W == static_cast<WPARAM>(-1))
			{
				// The invalidated old row requests its display text before the selection write returns.
				wchar_t Text[32]{};
				LVITEMW Item{};
				Item.mask = LVIF_TEXT;
				Item.iItem = 1;
				Item.pszText = Text;
				Item.cchTextMax = static_cast<int>(std::size(Text));
				CHECK(SendMessageW(Window, LVM_GETITEMW, 0, reinterpret_cast<LPARAM>(&Item)) && std::wstring_view(Text) == L"Row 1");
				CHECK(!Read.Reading);
			}
			VARIANT Name{};
			CHECK(Read.Row.GetPropertyValue(UIA_NamePropertyId, &Name) == S_OK && Name.vt == VT_BSTR);
			VariantClear(&Name);
			Read.Reading = false;
			if (Read.Grow)
				Read.List.SetItemCount(Read.List.GetItemCount() + 1);
		}
		return Result;
	}
};

void CheckVirtualRowStateDuringDisplay(TListView& List, IRawElementProviderSimple& Root)
{
	List.SetItemCount(8);
	CHECK(!List.GetMultiSelect());
	auto& Images = List.GetOwner()->Create<TImageList>();
	List.SetSmallImages(TComponentRef<TImageList>(Images));
	const HWND Window = List.GetHandle();
	Detail::TFormAccess::Focus(List, Window);
	List.SetSelectedRows(std::array{ 1 });
	List.SetFocusedRow(1);
	auto Held = AccessibleListViewRow(Root, 1);
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> Row;
	CHECK(Held.As(&Row) == S_OK);
	TRowStateDisplayRead Read{ List, *Row.Get() };
	List.GetOnData().BindRuntime(List,
		[&](TComponent&, TListDataArgs& A)
		{
			if (std::exchange(Read.Reading, false))
			{
				A.ImageIndex = Images.AddIconResource(GetModuleHandleW(nullptr), L"BAR_TEST_ICON");
				++Read.Updates;
			}
			if (!A.Text.empty())
				swprintf_s(A.Text.data(), A.Text.size(), L"Row %d", A.Row);
		});
	int SelectedEvents = 0;
	List.GetOnRowSelectionChange().BindRuntime(List,
		[&](TComponent&, int, int, bool Selected)
		{
			if (Selected)
				++SelectedEvents;
		});
	const auto CheckState = [&](int Selected, int Focused)
	{
		CHECK(List.GetSelectedRows() == std::vector<int>{ Selected } && ListView_GetSelectedCount(Window) == 1);
		CHECK(ListView_GetNextItem(Window, -1, LVNI_SELECTED) == Selected);
		CHECK(List.GetFocusedRow() == Focused && ListView_GetNextItem(Window, -1, LVNI_FOCUSED) == Focused);
	};
	CHECK(SetWindowSubclass(Window, TRowStateDisplayRead::OnState, 1, reinterpret_cast<DWORD_PTR>(&Read)));
	TProviderExceptionCounter Exceptions;
	Read.Armed = true;
	List.SetSelectedRows(std::array{ 3 });
	CheckState(3, 1);
	Read.Armed = true;
	List.SetFocusedRow(3);
	CheckState(3, 3);
	Read.Grow = Read.Armed = true;
	List.SetSelectedRows(std::array{ 4 });
	CHECK(List.GetItemCount() == 9 && List.GetSelectedRows().empty() && ListView_GetSelectedCount(Window) == 0);
	CHECK(List.GetFocusedRow() == 3 && ListView_GetNextItem(Window, -1, LVNI_FOCUSED) == 3);
	CHECK(RemoveWindowSubclass(Window, TRowStateDisplayRead::OnState, 1));
	CHECK(Read.Updates == 3 && SelectedEvents == 0);
	List.GetOnDataFind().BindRuntime(List,
		[](TComponent&, TListFindArgs& A)
		{
			if (A.Prefix == L"z")
				A.Result = 6;
		});
	SendMessageW(Window, WM_CHAR, L'z', 1);
	CheckState(6, 6);
	CHECK(SelectedEvents == 1);
	List.SetSelectedRows(List.GetSelectedRows());
	CHECK(Exceptions.Count == 0);
	List.GetOnRowSelectionChange().Clear();
	List.GetOnDataFind().Clear();
	List.GetOnData().Clear();
	const std::wstring LongLabel(4097, L'n');
	List.GetOnData().BindRuntime(List,
		[&](TComponent&, TListDataArgs& A)
		{
			if (!A.Text.empty())
			{
				const auto N = LongLabel.copy(A.Text.data(), A.Text.size() - 1);
				A.Text[N] = 0;
			}
		});
	auto LongRow = AccessibleListViewRow(Root, 3);
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> Provider;
	CHECK(LongRow.As(&Provider) == S_OK);
	VARIANT Label{};
	CHECK(Provider->GetPropertyValue(UIA_NamePropertyId, &Label) == S_OK && Label.vt == VT_BSTR && Label.bstrVal == LongLabel);
	VariantClear(&Label);
	List.GetOnData().Clear();
}

void CheckVirtualReportFocus(TListView& List)
{
	using Microsoft::WRL::ComPtr;
	using V = Detail::TListViewAccessibilityAccess;
	auto Raw = NativeAccessibleRaw(List);
	ComPtr<IRawElementProviderFragmentRoot> Root;
	CHECK(Raw.As(&Root) == S_OK);
	TAccessibleInputEvents Emitted(List.GetHandle());
	TAccessibilityEventClient Events(List.GetHandle(), true);
	Detail::TFormAccess::Focus(List, List.GetHandle());
	CheckNativeListFocusEvent(List, *Raw.Get());
	CheckVirtualReportShrink(List, *Raw.Get());
	const HWND Window = List.GetHandle();
	const auto Shrink = [&](int Count)
	{
		const int Previous = List.GetFocusedRow();
		const auto Before = Emitted.Focus;
		List.SetItemCount(Count);
		const int NativeFocus = ListView_GetNextItem(Window, -1, LVNI_FOCUSED);
		CHECK(List.GetFocusedRow() == NativeFocus);
		CHECK(Emitted.Focus == Before + (Previous != NativeFocus));
		CHECK(Emitted.FocusPart == (NativeFocus < 0 ? 0 : V::VirtualPart(List, NativeFocus)));
		return NativeFocus;
	};
	List.SetFocusedRow(463);
	CHECK(Shrink(1000) == 463);
	CHECK(SetWindowSubclass(Window, FocusLastRowOnShrink, 1, 0));
	CHECK(Shrink(200) == 199);
	CHECK(RemoveWindowSubclass(Window, FocusLastRowOnShrink, 1));
	Shrink(100);
	List.SetFocusedRow(17);
	List.SetSelectedRows(std::array{ 17 });
	const auto Row = AccessibleListViewRow(*Raw.Get(), 17);
	ComPtr<IRawElementProviderFragment> Focus;
	CHECK(Root->GetFocus(&Focus) == S_OK && Focus == Row);
	CHECK(Emitted.Focus > 0 && Emitted.FocusPart == V::VirtualPart(List, 17) && Emitted.Selection > 0);
	const auto Header = ListView_GetHeader(List.GetHandle());
	Detail::TFormAccess::Focus(List, Header);
	Header_SetFocusedItem(Header, 1);
	Focus.Reset();
	CHECK(Root->GetFocus(&Focus) == S_OK && Focus && Focus != Row);
	ComPtr<IRawElementProviderSimple> FocusedHeader;
	CHECK(Focus.As(&FocusedHeader) == S_OK);
	int Clicked = -1;
	List.GetOnColumnClick().BindRuntime(List,
		[&](TComponent&, int Column)
		{
			Clicked = Column;
		});
	auto Invoke = NativeAccessiblePattern<IInvokeProvider>(*FocusedHeader.Get(), UIA_InvokePatternId);
	CHECK(Invoke->Invoke() == S_OK && Clicked == -1);
	DrainAccessibleSourceCommands();
	CHECK(Clicked == 1 && GetFocus() == Header);
	List.GetOnColumnClick().Clear();
	List.SetItemCount(0);
	CHECK(IsWindowVisible(Header));
	ComPtr<IAccessible> Legacy;
	CHECK(Raw.As(&Legacy) == S_OK);
	long Count = -1;
	CHECK(Legacy->get_accChildCount(&Count) == S_OK && Count == 0);
	CheckNativeRowNavigation(*Legacy.Get(), *Legacy.Get(), NAVDIR_FIRSTCHILD, CHILDID_SELF, 0);
	CheckNativeRowNavigation(*Legacy.Get(), *Legacy.Get(), NAVDIR_LASTCHILD, CHILDID_SELF, 0);
	CheckVirtualRowStateDuringDisplay(List, *Raw.Get());
}

void AccessibilityListViewInput(TPanel& Panel, TButton& Other)
{
	using Microsoft::WRL::ComPtr;
	using N = Detail::TNativeAccessibilityTestAccess;
	using V = Detail::TListViewAccessibilityAccess;
	const auto NativeState = [](const char*, HWND ExpectedFocus)
	{
		CHECK(GetFocus() == ExpectedFocus);
	};
	NativeState("listview-entry", Other.GetHandle());
	Detail::TFormAccess::Focus(Other, Other.GetHandle());
	auto& List = Panel.Create<TListView>();
	List.Parent = &Panel;
	List.SetGeometry(TChildGeometry{ { 5, 5 }, 175, 110 });
	List.SetShowColumnHeaders(false);
	List.SetData(TListColumnCollection(std::array{ TListViewColumn{ L"Name", 90 }, TListViewColumn{ L"Detail", 100 } }),
		TListItemCollection(std::array{ TListViewItem{ "a", L"Alpha", "", {}, { L"first" } }, TListViewItem{ "b", L"Beta", "", {}, { L"second" } } }),
		{});
	List.SetSelectedKey("a");
	List.SetFocusedKey("a");
	List.Realize();
	auto OldRaw = NativeAccessibleRaw(List);
	auto OldRow = AccessibleListViewRow(*OldRaw.Get(), 0);
	ComPtr<IAccessible> OldScope;
	CHECK(OldRow.As(&OldScope) == S_OK);
	const auto OldIdentity = AccessibleItemRuntime(*OldRow.Get());
	List.SetShowColumnHeaders(true);
	VARIANT Retired{};
	CHECK(OldScope->get_accFocus(&Retired) == CO_E_OBJNOTCONNECTED && Retired.vt == VT_EMPTY);
	CHECK(OldScope->accHitTest(0, 0, &Retired) == CO_E_OBJNOTCONNECTED && Retired.vt == VT_EMPTY);
	auto Raw = NativeAccessibleRaw(List);
	auto RowA = AccessibleListViewRow(*Raw.Get(), 0), RowB = AccessibleListViewRow(*Raw.Get(), 1);
	CHECK(AccessibleItemRuntime(*RowA.Get()) != OldIdentity);
	ComPtr<IRawElementProviderFragment> Fragment, Header;
	ComPtr<IRawElementProviderFragmentRoot> FragmentRoot;
	ComPtr<IAccessible> Legacy, RowScope;
	CHECK(Raw.As(&Fragment) == S_OK && Raw.As(&FragmentRoot) == S_OK && Raw.As(&Legacy) == S_OK && RowA.As(&RowScope) == S_OK);
	CHECK(Fragment->Navigate(NavigateDirection_FirstChild, &Header) == S_OK && Header);
	ComPtr<IRawElementProviderSimple> HeaderRaw;
	CHECK(Header.As(&HeaderRaw) == S_OK);
	VARIANT Name{};
	CHECK(HeaderRaw->GetPropertyValue(UIA_NamePropertyId, &Name) == S_OK && Name.vt == VT_BSTR && SysStringLen(Name.bstrVal) > 0);
	VariantClear(&Name);
	const auto NativeHeader = ListView_GetHeader(List.GetHandle());
	CHECK(SetWindowTextW(NativeHeader, L"Process columns"));
	CHECK(HeaderRaw->GetPropertyValue(UIA_NamePropertyId, &Name) == S_OK && Name.vt == VT_BSTR &&
		std::wstring_view(Name.bstrVal) == L"Process columns");
	VariantClear(&Name);
	ComPtr<IRawElementProviderFragment> Column;
	ComPtr<IRawElementProviderSimple> ColumnRaw;
	CHECK(Header->Navigate(NavigateDirection_FirstChild, &Column) == S_OK && Column && Column.As(&ColumnRaw) == S_OK);
	int Clicked = -1;
	List.GetOnColumnClick().BindRuntime(Panel,
		[&](TComponent&, int Index)
		{
			Clicked = Index;
		});
	auto InvokeColumn = NativeAccessiblePattern<IInvokeProvider>(*ColumnRaw.Get(), UIA_InvokePatternId);
	CHECK(InvokeColumn->Invoke() == S_OK && Clicked == -1);
	DrainAccessibleSourceCommands();
	CHECK(Clicked == 0);
	List.GetOnColumnClick().Clear();
	const auto HeaderWindow = V::HeaderWindow(List);
	CHECK(HeaderWindow && IsWindow(HeaderWindow->Window));
	ComPtr<IUnknown> HeaderIdentity;
	CHECK(Header.As(&HeaderIdentity) == S_OK);
	RECT HeaderBounds{};
	CHECK(GetWindowRect(HeaderWindow->Window, &HeaderBounds));
	const POINT HeaderPoint{ HeaderBounds.left + 8, (HeaderBounds.top + HeaderBounds.bottom) / 2 };
	const auto CheckHeader = [&](VARIANT& Value, const char* Phase)
	{
		ComPtr<IUnknown> Identity;
		const auto Code = Value.vt == VT_DISPATCH ? Value.pdispVal->QueryInterface(IID_PPV_ARGS(&Identity)) : E_NOINTERFACE;
		std::printf("ACCESSIBILITY_LISTVIEW_HEADER_TARGET phase=%s type=%u hr=%08lx same_identity=%d hwnd=%p\n", Phase, Value.vt,
			static_cast<unsigned long>(Code), Identity == HeaderIdentity, HeaderWindow->Window);
		CHECK(Code == S_OK && Identity == HeaderIdentity);
		if (Code != S_OK || Identity != HeaderIdentity)
			throw TScenarioFailure{};
	};
	VARIANT RootHit{}, RowHit{};
	CHECK(Legacy->accHitTest(HeaderPoint.x, HeaderPoint.y, &RootHit) == S_OK);
	CheckHeader(RootHit, "hit");
	UiaRect RowBounds{};
	CHECK(RowA->get_BoundingRectangle(&RowBounds) == S_OK);
	const auto RowHitCode = RowScope->accHitTest(HeaderPoint.x, HeaderPoint.y, &RowHit);
	std::printf("ACCESSIBILITY_LISTVIEW_ROW_HEADER_HIT hr=%08lx type=%u point=%ld,%ld row=%g,%g,%g,%g\n", static_cast<unsigned long>(RowHitCode),
		RowHit.vt, HeaderPoint.x, HeaderPoint.y, RowBounds.left, RowBounds.top, RowBounds.width, RowBounds.height);
	CHECK(HeaderPoint.y < RowBounds.top && RowHitCode == S_FALSE && RowHit.vt == VT_EMPTY);
	VariantClear(&RootHit);
	VariantClear(&RowHit);
	unsigned Changes = 0;
	List.GetOnSelectionChange().BindRuntime(Panel,
		[&](TComponent&)
		{
			++Changes;
		});
	{
		TAccessibleInputEvents Emitted(List.GetHandle());
		TAccessibilityEventClient Events(List.GetHandle(), true);
		CHECK(Events.Code == S_OK);
		const auto OtherRuntime = Events.WindowRuntime(Other.GetHandle());
		CHECK(Events.Code == S_OK && !OtherRuntime.empty());
		const auto Count = [](const auto& Values, const auto& Runtime)
		{
			return std::count_if(Values.begin(), Values.end(),
				[&](const auto& E)
				{
					return E.Kind == TAccessibleClientEvent::TKind::Automation && E.Id == UIA_AutomationFocusChangedEventId && E.Code == S_OK &&
						E.Runtime == Runtime;
				});
		};
		const auto MoveOut = [&]
		{
			const auto Before = Count(Events.Events(), OtherRuntime);
			Detail::TFormAccess::Focus(Other, Other.GetHandle());
			CHECK(GetFocus() == Other.GetHandle());
			Events.Wait(
				[&](const auto& Values)
				{
					return Count(Values, OtherRuntime) > Before;
				});
		};
		const auto CheckFocus =
			[&](IRawElementProviderFragment& Expected, TAccessiblePartId Part, std::size_t Begin, unsigned ExpectedRaises, const char* Phase)
		{
			Events.Wait(
				[&](const auto& Values)
				{
					return std::any_of(Values.begin() + Begin, Values.end(),
						[&](const auto& E)
						{
							return E.Kind == TAccessibleClientEvent::TKind::Automation && E.Id == UIA_AutomationFocusChangedEventId &&
								E.Code == S_OK && AccessibleClientPart(E.Runtime) == Part;
						});
				});
			const auto Values = Events.Events();
			const auto Delivered = std::find_if(Values.begin() + Begin, Values.end(),
				[&](const auto& E)
				{
					return E.Kind == TAccessibleClientEvent::TKind::Automation && E.Id == UIA_AutomationFocusChangedEventId && E.Code == S_OK &&
						AccessibleClientPart(E.Runtime) == Part;
				});
			CHECK(Delivered != Values.end());
			if (Delivered == Values.end())
				throw TScenarioFailure{};
			AccessibleFocusBoundary(Events, Begin, Delivered->Runtime, Phase);
			ComPtr<IRawElementProviderFragment> Focused;
			CHECK(FragmentRoot->GetFocus(&Focused) == S_OK && Focused.Get() == &Expected);
			VARIANT Focus{};
			CHECK(Legacy->get_accFocus(&Focus) == S_OK && Focus.vt == VT_DISPATCH);
			ComPtr<IRawElementProviderFragment> LegacyFocus;
			if (Focus.vt == VT_DISPATCH)
				CHECK(Focus.pdispVal->QueryInterface(IID_PPV_ARGS(&LegacyFocus)) == S_OK);
			CHECK(LegacyFocus == Focused);
			VariantClear(&Focus);
			std::printf("ACCESSIBILITY_LISTVIEW_FOCUS phase=%s expected_dcl=%u actual_dcl=%u part=%llu\n", Phase, ExpectedRaises, Emitted.Focus,
				static_cast<unsigned long long>(Emitted.FocusPart));
			CHECK(Emitted.Focus == ExpectedRaises && Emitted.FocusPart == Part && !Changes);
			NativeState(Phase, List.GetHandle());
		};
		auto Begin = Events.Events().size();
		Detail::TFormAccess::Focus(List, List.GetHandle());
		CheckFocus(*RowA.Get(), V::Members(List)->Items[0], Begin, 1, "listview-first-gain");
		const auto Mark = SendMessageW(List.GetHandle(), LVM_GETSELECTIONMARK, 0, 0);
		Begin = Events.Events().size();
		CHECK(RowB->SetFocus() == S_OK);
		DrainAccessibleSourceCommands();
		CheckFocus(*RowB.Get(), V::Members(List)->Items[1], Begin, 2, "listview-caret");
		CHECK(List.GetFocusedKey() == "b" && List.GetSelectedKey() == "a" && SendMessageW(List.GetHandle(), LVM_GETSELECTIONMARK, 0, 0) == Mark);
		MoveOut();
		CHECK(Emitted.Focus == 2);
		Begin = Events.Events().size();
		Detail::TFormAccess::Focus(List, List.GetHandle());
		CheckFocus(*RowB.Get(), V::Members(List)->Items[1], Begin, 3, "listview-held-gain");
		auto Grid = NativeAccessiblePattern<IGridProvider>(*Raw.Get(), UIA_GridPatternId);
		ComPtr<IRawElementProviderSimple> Cell;
		CHECK(Grid->GetItem(1, 0, &Cell) == S_OK && Cell);
		ComPtr<IRawElementProviderFragment> CellFragment, Hit;
		CHECK(Cell.As(&CellFragment) == S_OK);
		UiaRect Bounds{};
		CHECK(CellFragment->get_BoundingRectangle(&Bounds) == S_OK && Bounds.width > 8 && Bounds.height > 0);
		CHECK(FragmentRoot->ElementProviderFromPoint(Bounds.left + 8, Bounds.top + Bounds.height / 2, &Hit) == S_OK && Hit == CellFragment);
		MoveOut();
		CHECK(Emitted.Focus == 3);
		Events.Close();
	}
	NativeState("listview-before-header", Other.GetHandle());
	Detail::TFormAccess::Focus(List, HeaderWindow->Window);
	CHECK(GetFocus() == HeaderWindow->Window);
	NativeState("listview-header", HeaderWindow->Window);
	VARIANT RootFocus{}, RowFocus{};
	CHECK(Legacy->get_accFocus(&RootFocus) == S_OK);
	CheckHeader(RootFocus, "focus");
	CHECK(RowScope->get_accFocus(&RowFocus) == S_OK && RowFocus.vt == VT_EMPTY);
	ComPtr<IRawElementProviderFragment> HeaderFocus;
	CHECK(FragmentRoot->GetFocus(&HeaderFocus) == S_OK && HeaderFocus == Header);
	VariantClear(&RootFocus);
	VariantClear(&RowFocus);
	Detail::TFormAccess::Focus(Other, Other.GetHandle());
	NativeState("listview-return-button", Other.GetHandle());
	Panel.Erase(List);
	N::Drain();
	NativeState("listview-destroyed", Other.GetHandle());
	std::puts(
		"ACCESSIBILITY_LISTVIEW_INPUT retired_before_headers=1 root_header_identity=1 held_row_scope=1 first_held_gain=1 caret_focus=1 client_current=1 dcl_exact=1 positive_cell_hit=1");
}
