std::function<void()> TestAccessibleComboPopup(TComboBox& C, bool ChangeSelection, TWinControl& FragmentRootOwner)
{
	using Microsoft::WRL::ComPtr;
	using A = Detail::TComboAccessibilityAccess;
	COMBOBOXINFO Info{ sizeof(Info) };
	CHECK(GetComboBoxInfo(C.GetHandle(), &Info));
	CHECK(C.GetDropDownCount() == 8 && NativeSendMessage(C.GetHandle(), CB_GETMINVISIBLE, 0, 0) == 8);
	const auto Lease = A::State(C).Popup;
	CHECK(Lease && Lease->Presented && Lease->Window == Info.hwndList);

	const auto Focus = GetFocus(), Capture = GetCapture();
	{
		TAccessiblePublicationTrace PopupTransportTrace(Info.hwndList);
		ComPtr<IAccessible> PopupClient;
		const auto PopupTransport = AccessibleObjectFromWindow(Info.hwndList, static_cast<DWORD>(OBJID_CLIENT), IID_PPV_ARGS(&PopupClient));
		std::printf("ACCESSIBILITY_TRANSPORT_OWNED_LIST hwnd=%p hr=%08lx object=%p%c", Info.hwndList, static_cast<unsigned long>(PopupTransport),
			PopupClient.Get(), 10);
		CHECK(PopupTransport == S_OK && PopupClient);
		if (PopupTransport != S_OK || !PopupClient)
			throw TScenarioFailure{};
		unsigned PopupReturns = 0;
		for (const auto& Event : PopupTransportTrace.Entries())
			if (std::string_view(Event.Event) == "return" && Event.Object == OBJID_CLIENT)
			{
				++PopupReturns;
				CHECK(Event.Ready && Event.Canonical && Event.Accessible && Event.Result && !FAILED(static_cast<HRESULT>(Event.Result)));
			}
		CHECK(PopupReturns == 1 && !PopupTransportTrace.Overflow);
		std::puts("ACCESSIBILITY_TRANSPORT_OWNED_LIST_DCL returned_once=1 current=1");
	}
	const auto Revision = Lease->Revision;
	const auto Parts = A::State(C).Parts;
	const auto Original = C.GetCurrentIndex(), Configured = C.GetSelectedIndex();
	const auto Caption = C.GetText();
	CHECK(Original && C.GetItemCount() >= 2);
	if (!Original)
		throw std::runtime_error("The original popup selection is missing.");

	const auto Top = [&]
	{
		return static_cast<int>(NativeSendMessage(C.GetHandle(), CB_GETTOPINDEX, 0, 0));
	};
	const auto OriginalTop = Top();
	CHECK(OriginalTop >= 0);
	auto Root = NativeAccessibleRaw(C);
	ComPtr<IRawElementProviderFragment> RootFragment, ListFragment;
	const bool Member = &C != &FragmentRootOwner;
	auto ExpectedRoot = NativeAccessibleRaw(FragmentRootOwner);
	ComPtr<IRawElementProviderFragmentRoot> ExpectedIdentity, RootIdentity, EditorRoot;
	CHECK(ExpectedRoot.As(&ExpectedIdentity) == S_OK);
	CHECK(Root.As(&RootFragment) == S_OK);
	const auto RootCode = Root.As(&RootIdentity);
	const auto EditorRootCode = RootFragment->get_FragmentRoot(&EditorRoot);
	CHECK(RootCode == (Member ? E_NOINTERFACE : S_OK));
	CHECK(EditorRootCode == S_OK && EditorRoot == ExpectedIdentity);
	if (!Member)
		CHECK(RootIdentity == ExpectedIdentity);
	VARIANT RootHandle{};
	const auto HandleCode = Root->GetPropertyValue(UIA_NativeWindowHandlePropertyId, &RootHandle);
	ComPtr<IRawElementProviderSimple> RootHost;
	const auto HostCode = Root->get_HostRawElementProvider(&RootHost);
	std::printf(
		"ACCESSIBILITY_COMBO_POPUP_ROOT member=%d owner_hwnd=%p root_qi=%08lx editor_root_hr=%08lx expected=%p actual=%p handle_hr=%08lx handle_type=%u handle=%ld host_hr=%08lx host=%p\n",
		Member, FragmentRootOwner.GetHandle(), static_cast<unsigned long>(RootCode), static_cast<unsigned long>(EditorRootCode),
		ExpectedIdentity.Get(), EditorRoot.Get(), static_cast<unsigned long>(HandleCode), static_cast<unsigned>(RootHandle.vt),
		RootHandle.vt == VT_I4 ? RootHandle.lVal : 0, static_cast<unsigned long>(HostCode), RootHost.Get());
	CHECK(HandleCode == S_OK && RootHandle.vt == VT_I4 && RootHandle.lVal == (Member ? 0 : HandleToLong(C.GetHandle())));
	CHECK(HostCode == S_OK && static_cast<bool>(RootHost) == !Member);
	VariantClear(&RootHandle);
	CHECK(RootFragment->Navigate(NavigateDirection_LastChild, &ListFragment) == S_OK && ListFragment);
	ComPtr<IRawElementProviderSimple> List;
	CHECK(ListFragment.As(&List) == S_OK);
	ComPtr<IRawElementProviderFragmentRoot> ListIdentity, LogicalRoot;
	const auto ListCode = List.As(&ListIdentity);
	const auto LogicalRootCode = ListFragment->get_FragmentRoot(&LogicalRoot);
	std::printf("ACCESSIBILITY_COMBO_POPUP_LIST_ROOT qi=%08lx root_hr=%08lx expected=%p actual=%p\n", static_cast<unsigned long>(ListCode),
		static_cast<unsigned long>(LogicalRootCode), ExpectedIdentity.Get(), LogicalRoot.Get());
	CHECK(ListCode == S_OK && LogicalRootCode == S_OK && LogicalRoot == ExpectedIdentity);
	if (!ListIdentity)
		throw std::runtime_error("The popup HWND fragment root is missing.");
	VARIANT Native{};
	CHECK(List->GetPropertyValue(UIA_NativeWindowHandlePropertyId, &Native) == S_OK && Native.vt == VT_I4 &&
		Native.lVal == HandleToLong(Info.hwndList));
	VariantClear(&Native);
	ComPtr<IRawElementProviderSimple> Host;
	CHECK(List->get_HostRawElementProvider(&Host) == S_OK && Host);
	auto RootSelection = NativeAccessiblePattern<ISelectionProvider>(*Root.Get(), UIA_SelectionPatternId);
	auto ListSelection = NativeAccessiblePattern<ISelectionProvider>(*List.Get(), UIA_SelectionPatternId);
	BOOL Required = FALSE, Multiple = TRUE;
	CHECK(ListSelection->get_IsSelectionRequired(&Required) == S_OK && Required);
	CHECK(ListSelection->get_CanSelectMultiple(&Multiple) == S_OK && !Multiple);
	auto Selected = AccessibleComboSelected(*RootSelection.Get());
	CHECK(Selected == AccessibleComboSelected(*ListSelection.Get()));
	ComPtr<IRawElementProviderFragment> SelectedFragment;
	CHECK(Selected.As(&SelectedFragment) == S_OK);
	const auto SelectedRuntime = AccessibleItemRuntime(*SelectedFragment.Get());
	std::vector<ComPtr<IRawElementProviderSimple>> Items;
	ComPtr<IRawElementProviderFragment> Item;
	CHECK(ListFragment->Navigate(NavigateDirection_FirstChild, &Item) == S_OK && Item);
	while (Item)
	{
		ComPtr<IRawElementProviderSimple> Raw;
		CHECK(Item.As(&Raw) == S_OK);
		CHECK(AccessibleComboName(*Raw.Get()) == C.GetItem(Items.size()));
		Items.push_back(Raw);
		ComPtr<IRawElementProviderFragment> Next;
		CHECK(Item->Navigate(NavigateDirection_NextSibling, &Next) == S_OK);
		Item = Next;
	}
	CHECK(Items.size() == C.GetItemCount() && Selected == Items[*Original]);
	const auto CheckFocus = [&](IRawElementProviderSimple& Provider, bool Expected)
	{
		VARIANT Value{};
		CHECK(Provider.GetPropertyValue(UIA_HasKeyboardFocusPropertyId, &Value) == S_OK && Value.vt == VT_BOOL &&
			(Value.boolVal != VARIANT_FALSE) == Expected);
		VariantClear(&Value);
	};
	CheckFocus(*Root.Get(), Focus == C.GetHandle());
	CheckFocus(*Selected.Get(), Capture == Info.hwndList || Focus == C.GetHandle() || (A::State(C).Editor && Focus == A::State(C).Editor->Window));
	auto Shutdown = std::make_shared<TAccessibleClientShutdown>();
	auto Held = std::make_shared<TAccessibilityDiagnosticClient>(Info.hwndList, Shutdown.get());
	Held->Phase(1);
	CHECK(Held->Code == S_OK && Held->Framework == L"DCL");
	if (Held->Code != S_OK || Held->Framework != L"DCL")
		throw std::runtime_error("The popup MTA client did not reach the DCL provider.");
	Held->Phase(19);
	CHECK(Held->Code == S_OK);
	if (Held->Code != S_OK)
		throw std::runtime_error("The popup MTA child graph could not be read.");
	for (std::size_t I = 0; I < Items.size(); ++I)
	{
		const auto Name = C.GetItem(I);
		const auto Found = std::ranges::find(Held->ChildNames, Name);
		CHECK(Found != Held->ChildNames.end() && std::count(Held->ChildNames.begin(), Held->ChildNames.end(), Name) == 1);
		if (Found != Held->ChildNames.end())
		{
			const auto Index = static_cast<std::size_t>(Found - Held->ChildNames.begin());
			CHECK(Held->ChildRoles[Index] == UIA_ListItemControlTypeId && Held->ChildWindows[Index] == 0 && Held->ChildFrameworks[Index] == L"DCL");
		}
	}
	Held->Input = C.GetItem(*Original);
	Held->Phase(14);
	CHECK(Held->Code == S_OK && !Held->ItemRuntime.empty());
	TAccessiblePublicationTrace Trace(C.GetHandle(), Info.hwndList, TAccessiblePublicationTrace::Automation);
	TAccessibilityEventClient Events(Info.hwndList);
	CHECK(Events.Code == S_OK);
	Events.Selection();
	CHECK(Events.Code == S_OK && Events.SelectedIds == std::vector<std::vector<int>>{ Held->ItemRuntime });
	const auto RuntimeOriginal = Held->ItemRuntime;
	auto Scroll = NativeAccessiblePattern<IScrollProvider>(*List.Get(), UIA_ScrollPatternId);
	BOOL Vertical = FALSE, Horizontal = TRUE;
	double Percent = 0, View = 0, HorizontalPercent = 0;
	CHECK(Scroll->get_HorizontallyScrollable(&Horizontal) == S_OK && !Horizontal);
	CHECK(Scroll->get_HorizontalScrollPercent(&HorizontalPercent) == S_OK && HorizontalPercent == UIA_ScrollPatternNoScroll);
	const auto VerticalCode = Scroll->get_VerticallyScrollable(&Vertical);
	std::printf("POPUP_ATTRIBUTION_SCROLLABLE hr=%08lx value=%d rows=%zu\n", static_cast<unsigned long>(VerticalCode), Vertical, C.GetItemCount());
	CHECK(VerticalCode == S_OK && static_cast<bool>(Vertical) == (C.GetItemCount() == 20));
	CHECK(Scroll->get_VerticalScrollPercent(&Percent) == S_OK && Scroll->get_VerticalViewSize(&View) == S_OK);
	CHECK(Scroll->Scroll(ScrollAmount_NoAmount, ScrollAmount_NoAmount) == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Top() == OriginalTop);
	CHECK(Scroll->Scroll(ScrollAmount_SmallIncrement, ScrollAmount_NoAmount) == UIA_E_INVALIDOPERATION);
	CHECK(Scroll->SetScrollPercent(0, UIA_ScrollPatternNoScroll) == UIA_E_INVALIDOPERATION);
	RECT Client{};
	CHECK(GetClientRect(Info.hwndList, &Client));
	const auto Height = static_cast<int>(NativeSendMessage(C.GetHandle(), CB_GETITEMHEIGHT, 0, 0));
	CHECK(Height > 0);
	if (Height <= 0)
		throw std::runtime_error("The native popup item height is invalid.");
	const auto Page = (std::max)(1, static_cast<int>((Client.bottom - Client.top) / Height));
	const auto Last = (std::max)(0, static_cast<int>(C.GetItemCount()) - Page);
	const auto RestoreTop = [&]
	{
		CHECK(Scroll->SetScrollPercent(UIA_ScrollPatternNoScroll, Last ? 100.0 * OriginalTop / Last : UIA_ScrollPatternNoScroll) == S_OK);
		DrainAccessibleSourceCommands();
		CHECK(Top() == OriginalTop);
	};
	if (Vertical)
	{
		CHECK(Last > 0 && Percent >= 0 && Percent <= 100 && View > 0 && View < 100);
		CHECK(Scroll->SetScrollPercent(UIA_ScrollPatternNoScroll, 100) == S_OK);
		DrainAccessibleSourceCommands();
		CHECK(Top() == Last);
		CHECK(Scroll->Scroll(ScrollAmount_NoAmount, ScrollAmount_SmallDecrement) == S_OK);
		DrainAccessibleSourceCommands();
		CHECK(Top() == Last - 1);
		CHECK(Scroll->Scroll(ScrollAmount_NoAmount, ScrollAmount_LargeDecrement) == S_OK);
		DrainAccessibleSourceCommands();
		CHECK(Top() == (std::max)(0, Last - 1 - Page));
		const auto BeforeLarge = Top();
		CHECK(Scroll->Scroll(ScrollAmount_NoAmount, ScrollAmount_LargeIncrement) == S_OK);
		DrainAccessibleSourceCommands();
		CHECK(Top() == (std::min)(Last, BeforeLarge + Page));
		CHECK(Scroll->Scroll(ScrollAmount_NoAmount, ScrollAmount_SmallIncrement) == S_OK);
		const auto Before = Top();
		DrainAccessibleSourceCommands();
		CHECK(Top() == (std::min)(Last, Before + 1));
		CHECK(Scroll->SetScrollPercent(UIA_ScrollPatternNoScroll, 50) == S_OK);
		DrainAccessibleSourceCommands();
		CHECK(Top() == static_cast<int>(std::lround(Last * 0.5)));
		auto LastItem = NativeAccessiblePattern<IScrollItemProvider>(*Items.back().Get(), UIA_ScrollItemPatternId);
		CHECK(LastItem->ScrollIntoView() == S_OK);
		DrainAccessibleSourceCommands();
		CHECK(Top() == Last);
		VARIANT Offscreen{};
		CHECK(Items.back()->GetPropertyValue(UIA_IsOffscreenPropertyId, &Offscreen) == S_OK && Offscreen.vt == VT_BOOL &&
			Offscreen.boolVal == VARIANT_FALSE);
		VariantClear(&Offscreen);
		CHECK(Selected->GetPropertyValue(UIA_IsOffscreenPropertyId, &Offscreen) == S_OK && Offscreen.vt == VT_BOOL &&
			Offscreen.boolVal == VARIANT_TRUE);
		VariantClear(&Offscreen);
		ComPtr<IRawElementProviderFragment> LastFragment;
		CHECK(Items.back().As(&LastFragment) == S_OK);
		UiaRect Bounds{};
		CHECK(LastFragment->get_BoundingRectangle(&Bounds) == S_OK && Bounds.width > 0 && Bounds.height > 0);
		ComPtr<IRawElementProviderFragment> Hit;
		CHECK(ListIdentity->ElementProviderFromPoint(Bounds.left + Bounds.width / 2, Bounds.top + Bounds.height / 2, &Hit) == S_OK &&
			Hit == LastFragment);
		auto OriginalItem = NativeAccessiblePattern<IScrollItemProvider>(*Selected.Get(), UIA_ScrollItemPatternId);
		CHECK(OriginalItem->ScrollIntoView() == S_OK);
		DrainAccessibleSourceCommands();
		CHECK(Selected->GetPropertyValue(UIA_IsOffscreenPropertyId, &Offscreen) == S_OK && Offscreen.boolVal == VARIANT_FALSE);
		VariantClear(&Offscreen);
		RestoreTop();
	}
	else
	{
		CHECK(Last == 0 && Percent == UIA_ScrollPatternNoScroll && View == 100);
		CHECK(Scroll->Scroll(ScrollAmount_NoAmount, ScrollAmount_SmallIncrement) == UIA_E_INVALIDOPERATION);
		CHECK(Scroll->SetScrollPercent(UIA_ScrollPatternNoScroll, 0) == UIA_E_INVALIDOPERATION);
	}
	CHECK(C.GetCurrentIndex() == Original && C.GetSelectedIndex() == Configured && C.GetText() == Caption && C.GetDroppedDown());
	const auto Other = *Original == 0 ? std::size_t{ 1 } : std::size_t{ 0 };
	TAccessibilityDiagnosticClient Command(Info.hwndList);
	Command.Phase(1);
	CHECK(Command.Code == S_OK && Command.Framework == L"DCL");
	if (Command.Code != S_OK || Command.Framework != L"DCL")
		throw std::runtime_error("The selection client did not reach the DCL popup provider.");
	std::vector<int> RuntimeOther;
	const auto CheckEdit = [&](std::size_t Index)
	{
		if (C.GetStyle() != TComboBoxStyle::DropDown)
			return;
		DWORD Start{}, End{};
		SendMessageW(Info.hwndItem, EM_GETSEL, reinterpret_cast<WPARAM>(&Start), reinterpret_cast<LPARAM>(&End));
		CHECK(C.GetEditText() == C.GetItem(Index));
		CHECK(C.GetEditSelection() == (TTextSelection{ Start, End }));
	};
	const auto CurrentRevision = A::State(C).CurrentRevision;
	if (ChangeSelection)
	{
		Command.Input = C.GetItem(Other);
		Command.Phase(14);
		CHECK(Command.Code == S_OK);
		RuntimeOther = Command.ItemRuntime;
		Command.Phase(20);
		CHECK(Command.Code == S_OK);
		DrainAccessibleSourceCommands();
		CHECK(C.GetCurrentIndex() == Other && C.GetDroppedDown());
		CheckEdit(Other);
		CHECK(AccessibleComboSelected(*RootSelection.Get()) == Items[Other] && AccessibleComboSelected(*ListSelection.Get()) == Items[Other]);
	}
	Command.Input = C.GetItem(*Original);
	Command.Phase(14);
	CHECK(Command.Code == S_OK && Command.ItemRuntime == RuntimeOriginal);
	Command.Phase(20);
	CHECK(Command.Code == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(C.GetCurrentIndex() == Original && C.GetDroppedDown());
	CheckEdit(*Original);
	CHECK(A::State(C).CurrentRevision == CurrentRevision + (ChangeSelection ? 2 : 0));
	RestoreTop();
	std::vector<TAccessibleClientExpectedEvent> Server;
	std::vector<TAccessiblePartId> Raised;
	for (const auto& O : Trace.Entries())
		if (std::string_view(O.Event) == "automation-raised" &&
			(O.Result == UIA_SelectionItem_ElementSelectedEventId || O.Result == UIA_SelectionItem_ElementAddedToSelectionEventId ||
				O.Result == UIA_SelectionItem_ElementRemovedFromSelectionEventId))
		{
			CHECK(O.Result == UIA_SelectionItem_ElementSelectedEventId && O.Code == S_OK && O.OwnerIdentity == C.GetIdentity() &&
				O.SelectionEpoch != 0 && O.Depth == 0);
			std::printf("ACCESSIBILITY_COMBO_POPUP_RAISE rows=%zu window=%p part=%llu owner=%llu epoch=%llu id=%lld depth=%u\n", C.GetItemCount(),
				O.Window, static_cast<unsigned long long>(O.Part), static_cast<unsigned long long>(O.OwnerIdentity),
				static_cast<unsigned long long>(O.SelectionEpoch), static_cast<long long>(O.Result), O.Depth);
			Raised.push_back(O.Part);
			Server.push_back({ static_cast<int>(O.Result), O.Part == Parts[Other + 3] ? RuntimeOther : RuntimeOriginal });
		}
	const auto Expected =
		ChangeSelection ? std::vector<TAccessiblePartId>{ Parts[Other + 3], Parts[*Original + 3] } : std::vector<TAccessiblePartId>{};
	const bool SequenceMatches = Trace.Matches(Raised, Expected, "Combo popup");
	CHECK(SequenceMatches);
	if (!SequenceMatches)
		throw std::runtime_error("The popup selection raise sequence differs.");
	try
	{
		Events.Wait(
			[&](const auto& Values)
			{
				return AccessibleClientSequenceMatches(Values, UIA_SelectionItem_ElementSelectedEventId, Server);
			});
	}
	catch (...)
	{
		(void)AccessibleClientSequenceMatches(Events.Events(), UIA_SelectionItem_ElementSelectedEventId, Server, true);
		throw;
	}
	Events.Selection();
	CHECK(Events.Code == S_OK && Events.SelectedIds == std::vector<std::vector<int>>{ RuntimeOriginal });
	Events.Close();
	CHECK(Events.Code == S_OK && AccessibleClientSequenceMatches(Events.Events(), UIA_SelectionItem_ElementSelectedEventId, Server, true));
	CHECK(C.GetSelectedIndex() == Configured && C.GetText() == Caption && C.GetDroppedDown() && Top() == OriginalTop);
	CHECK(GetFocus() == Focus && GetCapture() == Capture);
	std::printf(
		"ACCESSIBILITY_COMBO_POPUP rows=%zu scrollable=%d actual_hwnd=1 logical_root=1 shared_selection=1 mta=1 selected_exact=%zu scroll_current_quiet=1 configured_unchanged=1 focus_quiet=1\n",
		C.GetItemCount(), Vertical, Expected.size());
	const auto Owner = TComponentRef<TComboBox>(C);
	return [Owner, Lease, Revision, List, Selected, SelectedRuntime, Held = std::move(Held), Shutdown]() mutable
	{
		CHECK(Owner && !Owner.Get()->GetDroppedDown() && !Lease->Presented && Lease->Revision > Revision);
		VARIANT Value{};
		CHECK(List->GetPropertyValue(UIA_NamePropertyId, &Value) == UIA_E_ELEMENTNOTAVAILABLE);
		VariantClear(&Value);
		CHECK(Selected->GetPropertyValue(UIA_NamePropertyId, &Value) == UIA_E_ELEMENTNOTAVAILABLE);
		VariantClear(&Value);
		ComPtr<IRawElementProviderFragment> Fragment;
		CHECK(Selected.As(&Fragment) == S_OK && AccessibleItemRuntime(*Fragment.Get()) == SelectedRuntime);
		Held->Phase(10);
		CHECK(Held->Code == UIA_E_ELEMENTNOTAVAILABLE);
		Held.reset();
		CHECK(Shutdown->Joined && Shutdown->ComUninitialized);
		std::puts("ACCESSIBILITY_COMBO_POPUP_CLOSED raw_and_mta_unavailable=1 revision_advanced=1 old_runtime_stable=1 client_joined=1");
	};
}
