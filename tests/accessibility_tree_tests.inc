int TreeClickOnPrivateDesktop()
{
	TUiContext Ui;
	TApplication App(Ui);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& Tree = Form->Create<TTreeView>();
	Tree.Parent = Form.get();
	Tree.Align = TAlign::Client;
	auto& First = Tree.AddNode({}, L"First");
	auto& Second = Tree.AddNode({}, L"Second");
	Tree.SetSelectedNode(TComponentRef<TTreeNode>(First));
	Form->Show(SW_SHOWNORMAL);
	const auto W = Tree.GetHandle();
	SetFocus(W);
	unsigned Changes = 0, Clicks = 0, Releases = 0;
	TPixelPoint Release{};
	Tree.GetOnSelectionChange().BindRuntime(*Form,
		[&](TComponent&)
		{
			++Changes;
		});
	Tree.GetOnClick().BindRuntime(*Form,
		[&](TComponent&)
		{
			++Clicks;
		});
	Tree.GetOnMouseUp().BindRuntime(*Form,
		[&](TComponent&, const TMouseEventArgs& Args)
		{
			CHECK(Args.Button == TMouseButton::Left);
			Release = Args.ClientPosition;
			++Releases;
		});
	const auto Item = TreeView_GetNextSibling(W, TreeView_GetRoot(W));
	RECT R{};
	CHECK(TreeView_GetItemRect(W, Item, &R, TRUE));
	const auto Point = MAKELPARAM((R.left + R.right) / 2, (R.top + R.bottom) / 2);
	CHECK(PostMessageW(W, WM_LBUTTONUP, 0, Point));
	MSG Up{};
	CHECK(PeekMessageW(&Up, W, WM_LBUTTONUP, WM_LBUTTONUP, PM_NOREMOVE));
	CHECK(ScreenToClient(W, &Up.pt));
	SendMessageW(W, WM_LBUTTONDOWN, MK_LBUTTON, Point);
	App.ProcessMessages();
	CHECK(TreeView_GetSelection(W) == Item && Tree.GetSelectedNode().Get() == &Second);
	CHECK(Changes == 1 && Clicks == 1 && Releases == 1);
	CHECK(Release.X == Up.pt.x && Release.Y == Up.pt.y);
	CHECK(!App.GetLastException() && !App.GetLastDeferredFailure());
	return 0;
}

int FocusedTreeRemoval()
{
	for (int Route = 0; Route != 3; ++Route)
	{
		TUiContext Ui;
		TApplication App(Ui);
		auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
		auto& Tree = Form->Create<TTreeView>();
		Tree.Parent = Form.get();
		Tree.Align = TAlign::Client;
		Tree.AddNode({}, L"Survivor");
		auto& Branch = Tree.AddNode({}, L"Branch");
		auto& Child = Tree.AddNode(TComponentRef<TTreeNode>(Branch), L"Selected");
		Branch.SetExpanded(true);
		Tree.SetSelectedNode(TComponentRef<TTreeNode>(Child));
		Form->Show(SW_SHOWNORMAL);
		const auto W = Tree.GetHandle();
		SetActiveWindow(Form->GetHandle());
		SetFocus(W);
		auto Raw = NativeAccessibleRaw(Tree);
		TAccessibilityEventClient Client(W);
		CHECK(Client.Code == S_OK && GetFocus() == W && TreeView_GetSelection(W));
		Tree.BeginUpdate();
		if (Route == 0)
			Tree.EraseNode(Child);
		else if (Route == 1)
			Tree.EraseNode(Branch);
		else
			Tree.ClearNodes();
		CHECK(TreeView_GetCount(W) == static_cast<UINT>(2 - Route));
		CHECK(!Tree.GetSelectedNode() && !TreeView_GetSelection(W));
		Tree.EndUpdate();
		CHECK(!App.GetLastException() && !App.GetLastDeferredFailure());
	}
	return 0;
}

struct TAccessibleTreeTag
{
};

Microsoft::WRL::ComPtr<IRawElementProviderFragment> AccessibleSelectedFragment(IRawElementProviderSimple& Raw)
{
	using Microsoft::WRL::ComPtr;
	auto Selection = NativeAccessiblePattern<ISelectionProvider>(Raw, UIA_SelectionPatternId);
	SAFEARRAY* Items = nullptr;
	CHECK(Selection->GetSelection(&Items) == S_OK && Items);
	if (!Items)
		throw TScenarioFailure{};

	struct TArray
	{
		SAFEARRAY* Value;

		~TArray()
		{
			CHECK(SafeArrayDestroy(Value) == S_OK);
		}
	} Owned{ Items };

	LONG Last = -1;
	CHECK(SafeArrayGetUBound(Items, 1, &Last) == S_OK && Last == 0);
	if (Last != 0)
		throw TScenarioFailure{};
	LONG Index = 0;
	IUnknown* Value = nullptr;
	CHECK(SafeArrayGetElement(Items, &Index, &Value) == S_OK && Value);
	ComPtr<IUnknown> Unknown;
	Unknown.Attach(Value);
	ComPtr<IRawElementProviderFragment> Fragment;
	CHECK(Unknown.As(&Fragment) == S_OK && Fragment);
	if (!Fragment)
		throw TScenarioFailure{};
	return Fragment;
}

struct TAccessibleTreeScrollMessages
{
	unsigned Horizontal = 0, Vertical = 0, Ensure = 0;

	static void Print(HWND Window, const char* Phase, UINT Message = 0, WPARAM Word = 0)
	{
		const auto Style = GetWindowLongPtrW(Window, GWL_STYLE);
		for (const auto Axis : { SB_HORZ, SB_VERT })
		{
			SCROLLINFO S{ sizeof(S), SIF_RANGE | SIF_PAGE | SIF_POS };
			const auto Ok = GetScrollInfo(Window, Axis, &S);
			std::printf(
				"ACCESSIBILITY_TREE_SCROLL_NATIVE phase=%s message=%u word=%llu command=%u target=%u axis=%d ok=%d min=%d max=%d page=%u pos=%d hbar=%d vbar=%d\n",
				Phase, Message, static_cast<unsigned long long>(Word), LOWORD(Word), HIWORD(Word), Axis, Ok, S.nMin, S.nMax, S.nPage, S.nPos,
				(Style & WS_HSCROLL) != 0, (Style & WS_VSCROLL) != 0);
		}
	}

	static LRESULT CALLBACK Hook(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& S = *reinterpret_cast<TAccessibleTreeScrollMessages*>(Data);
		if (Message == WM_HSCROLL)
			++S.Horizontal;
		if (Message == WM_VSCROLL)
			++S.Vertical;
		if (Message == TVM_ENSUREVISIBLE)
			++S.Ensure;
		if (Message == WM_NCDESTROY)
			RemoveWindowSubclass(Window, Hook, Id);
		if (Message == WM_HSCROLL || Message == WM_VSCROLL)
			Print(Window, "before", Message, W);
		const auto Result = DefSubclassProc(Window, Message, W, L);
		if (Message == WM_HSCROLL || Message == WM_VSCROLL)
			Print(Window, "after", Message, W);
		return Result;
	}
};

void AccessibilityLazyTree()
{
	using Microsoft::WRL::ComPtr;
	TNativeFixtureLease<TAccessibleTreeTag> F;
	auto& Root = *F.Host();
	auto& Tree = Root.Create<TTreeView>();
	Tree.Parent = &Root;
	auto& Branch = Tree.AddNode({}, L"Unloaded");
	Branch.HasChildren = true;
	unsigned Requests = 0;
	Tree.GetOnExpanding().BindRuntime(Root,
		[&](TComponent&, TTreeExpansion& E)
		{
			CHECK(E.Node.Get() == &Branch);
			++Requests;
			if (!Branch.GetChildCount())
				Tree.AddNode(E.Node, L"Child");
		});
	RealizeHost(Root, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(Tree);
	ComPtr<IRawElementProviderFragment> Fragment, Item;
	CHECK(Raw.As(&Fragment) == S_OK);
	CHECK(Fragment->Navigate(NavigateDirection_FirstChild, &Item) == S_OK && Item);
	ComPtr<IRawElementProviderSimple> Provider;
	CHECK(Item.As(&Provider) == S_OK);
	auto Pattern = NativeAccessiblePattern<IExpandCollapseProvider>(*Provider.Get(), UIA_ExpandCollapsePatternId);
	ExpandCollapseState State{};
	CHECK(Pattern->get_ExpandCollapseState(&State) == S_OK && State == ExpandCollapseState_Collapsed);
	for (unsigned I = 1; I <= 2; ++I)
	{
		CHECK(Pattern->Expand() == S_OK);
		DrainAccessibleSourceCommands();
		CHECK(Branch.GetExpanded() && !Branch.GetConfiguredExpanded() && Branch.GetChildCount() == 1 && Requests == I);
		CHECK(Pattern->get_ExpandCollapseState(&State) == S_OK && State == ExpandCollapseState_Expanded);
		CHECK(Pattern->Collapse() == S_OK);
		DrainAccessibleSourceCommands();
		CHECK(!Branch.GetExpanded());
	}
}

void AccessibilityTreeMembers()
{
	using Microsoft::WRL::ComPtr;
	using A = Detail::TNativeAccessibilityTestAccess;
	TNativeFixtureLease<TAccessibleTreeTag> F;
	auto& Root = *F.Host();
	auto& Tree = Root.Create<TTreeView>();
	Tree.Parent = &Root;
	Tree.SetGeometry(TChildGeometry{ { 0, 0 }, 240, 120 });
	auto& Parent = Tree.AddNode({}, L"branch");
	auto& Child = Tree.AddNode(TComponentRef<TTreeNode>(Parent), L"child");
	auto& Leaf = Tree.AddNode({}, L"leaf");
	auto& Untouched = Tree.AddNode({}, L"untouched");
	unsigned Selections = 0, Expansions = 0, Activations = 0;
	Tree.GetOnSelectionChange().BindRuntime(Root,
		[&](TComponent&)
		{
			++Selections;
		});
	Parent.GetOnExpandedChange().BindRuntime(Root,
		[&](TComponent&)
		{
			++Expansions;
		});
	Tree.GetOnActivate().BindRuntime(Root,
		[&](TComponent&)
		{
			++Activations;
		});
	RealizeHost(Root, TDesktopPolicy::Hidden);
	CHECK(!Detail::TAccessibilityAccess::Peer(Parent) && !Detail::TAccessibilityAccess::Peer(Child) && !Detail::TAccessibilityAccess::Peer(Leaf) &&
		!Detail::TAccessibilityAccess::Peer(Untouched));
	auto Raw = NativeAccessibleRaw(Tree);
	auto Scroll = NativeAccessiblePattern<IScrollProvider>(*Raw.Get(), UIA_ScrollPatternId);
	BOOL Horizontal = TRUE, Vertical = TRUE;
	CHECK(Scroll->get_HorizontallyScrollable(&Horizontal) == S_OK && !Horizontal);
	CHECK(Scroll->get_VerticallyScrollable(&Vertical) == S_OK && !Vertical);
	auto Selection = NativeAccessiblePattern<ISelectionProvider>(*Raw.Get(), UIA_SelectionPatternId);
	BOOL Multiple = TRUE, Required = TRUE;
	CHECK(Selection->get_CanSelectMultiple(&Multiple) == S_OK && !Multiple);
	CHECK(Selection->get_IsSelectionRequired(&Required) == S_OK && !Required);
	ComPtr<IRawElementProviderFragment> Fragment;
	ComPtr<IRawElementProviderFragmentRoot> FragmentRoot;
	CHECK(Raw.As(&Fragment) == S_OK && Raw.As(&FragmentRoot) == S_OK);
	ComPtr<IRawElementProviderFragment> Focused;
	CHECK(FragmentRoot->GetFocus(&Focused) == S_OK && !Focused);
	CHECK(A::DomainCount(Parent) == 0 && A::DomainCount(Child) == 0 && A::DomainCount(Untouched) == 0);
	ComPtr<IRawElementProviderFragment> ParentProvider, ChildProvider, Missing;
	CHECK(Fragment->Navigate(NavigateDirection_FirstChild, &ParentProvider) == S_OK && ParentProvider);
	CHECK(ParentProvider->Navigate(NavigateDirection_FirstChild, &Missing) == S_OK && !Missing);
	ComPtr<IRawElementProviderSimple> ParentRaw;
	CHECK(ParentProvider.As(&ParentRaw) == S_OK);
	auto Expand = NativeAccessiblePattern<IExpandCollapseProvider>(*ParentRaw.Get(), UIA_ExpandCollapsePatternId);
	const auto ParentIdentity = AccessibleItemRuntime(*ParentProvider.Get());
	const std::array<PROPERTYID, 1> Properties{ UIA_ExpandCollapseExpandCollapseStatePropertyId };
	TAccessibilityEventClient Client(Tree.GetHandle(), false, nullptr, {}, Properties);
	CHECK(Client.Code == S_OK);
	const auto ParentRuntime = Client.FirstChildRuntime();
	CHECK(Client.Code == S_OK && !ParentRuntime.empty());
	CHECK(!ParentIdentity.empty() && ParentIdentity.front() == UiaAppendRuntimeId && ParentRuntime.size() >= ParentIdentity.size() - 1 &&
		std::equal(ParentIdentity.begin() + 1, ParentIdentity.end(), ParentRuntime.end() - static_cast<std::ptrdiff_t>(ParentIdentity.size() - 1)));
	const auto ParentPart = AccessibleClientPart(ParentRuntime);
	TAccessiblePublicationTrace Trace(
		Tree.GetHandle(), nullptr,
		+[](const A::TObservation& O) noexcept
		{
			const std::string_view Event = O.Event;
			return Event == "automation-raise" || Event == "automation-raised" || Event == "property-raise" || Event == "property-raised" ||
				Event == "structure-raise" || Event == "structure-raised" || Event == "window-disconnect-begin" || Event == "destroy-notify" ||
				Event == "disconnect-end";
		});
	const auto Raises = [&](const char* Event, TAccessiblePartId Part, LRESULT Id)
	{
		return std::count_if(Trace.Entries().begin(), Trace.Entries().end(),
			[&](const auto& O)
			{
				return std::string_view(O.Event) == Event && O.Part == Part && O.Result == Id;
			});
	};
	const auto ExpansionDelivered = [&](ExpandCollapseState Expected)
	{
		Client.Wait(
			[&](const auto& Values)
			{
				const bool Property = std::any_of(Values.begin(), Values.end(),
					[&](const auto& E)
					{
						return E.Kind == TAccessibleClientEvent::TKind::Property && E.Code == S_OK && E.Runtime == ParentRuntime &&
							E.Id == UIA_ExpandCollapseExpandCollapseStatePropertyId && E.Type == VT_I4 && E.Number == static_cast<double>(Expected);
					});
				const bool Structure = std::any_of(Values.begin(), Values.end(),
					[&](const auto& E)
					{
						return E.Kind == TAccessibleClientEvent::TKind::Structure && E.Code == S_OK && E.Runtime == ParentRuntime &&
							E.Id == StructureChangeType_ChildrenInvalidated;
					});
				return Property && Structure;
			});
	};
	CHECK(Expand->Expand() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Parent.GetExpanded() && !Parent.GetConfiguredExpanded() && Expansions == 1);
	CHECK(Raises("property-raise", ParentPart, UIA_ExpandCollapseExpandCollapseStatePropertyId) == 1 &&
		Raises("structure-raise", ParentPart, StructureChangeType_ChildrenInvalidated) == 1);
	ExpansionDelivered(ExpandCollapseState_Expanded);
	const auto ExpandedEvents = Trace.Entries().size();
	CHECK(Expand->Expand() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Trace.Entries().size() == ExpandedEvents && Expansions == 1);
	CHECK(ParentProvider->Navigate(NavigateDirection_FirstChild, &ChildProvider) == S_OK && ChildProvider);
	if (!ChildProvider)
		throw std::runtime_error("Accessible Tree child missing.");
	const auto Identity = AccessibleItemRuntime(*ChildProvider.Get());
	ComPtr<IRawElementProviderSimple> ChildRaw;
	CHECK(ChildProvider.As(&ChildRaw) == S_OK);
	auto Item = NativeAccessiblePattern<ISelectionItemProvider>(*ChildRaw.Get(), UIA_SelectionItemPatternId);
	auto Invoke = NativeAccessiblePattern<IInvokeProvider>(*ChildRaw.Get(), UIA_InvokePatternId);
	auto ChildExpand = NativeAccessiblePattern<IExpandCollapseProvider>(*ChildRaw.Get(), UIA_ExpandCollapsePatternId);
	ExpandCollapseState State = ExpandCollapseState_Expanded;
	CHECK(ChildExpand->get_ExpandCollapseState(&State) == S_OK && State == ExpandCollapseState_LeafNode);
	CHECK(ChildExpand->Expand() == UIA_E_INVALIDOPERATION && A::PendingCommands(Tree) == 0);
	CHECK(Item->Select() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Tree.GetSelectedNode().Get() == &Child && !Tree.GetConfiguredSelectedNode() && Selections == 1);
	Client.Selection();
	CHECK(Client.Code == S_OK && Client.SelectedNames == std::vector<std::wstring>{ L"child" });
	CHECK(Client.SelectedIds.size() == 1);
	if (Client.SelectedIds.size() != 1)
		throw TScenarioFailure{};
	const auto ChildRuntime = Client.SelectedIds.front();
	CHECK(!Identity.empty() && Identity.front() == UiaAppendRuntimeId && ChildRuntime.size() >= Identity.size() - 1 &&
		std::equal(Identity.begin() + 1, Identity.end(), ChildRuntime.end() - static_cast<std::ptrdiff_t>(Identity.size() - 1)));
	const std::vector<TAccessibleClientExpectedEvent> SelectedOnce{ { UIA_SelectionItem_ElementSelectedEventId, ChildRuntime } };
	const std::vector<TAccessibleClientExpectedEvent> RemovedOnce{ { UIA_SelectionItem_ElementRemovedFromSelectionEventId, ChildRuntime } };
	Client.Wait(
		[&](const auto& Values)
		{
			return AccessibleClientSequenceMatches(Values, UIA_SelectionItem_ElementSelectedEventId, SelectedOnce);
		});
	CHECK(Item->AddToSelection() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Selections == 1);
	ComPtr<IRawElementProviderFragment> LeafProvider;
	CHECK(ParentProvider->Navigate(NavigateDirection_NextSibling, &LeafProvider) == S_OK && LeafProvider);
	ComPtr<IRawElementProviderSimple> LeafRaw;
	CHECK(LeafProvider.As(&LeafRaw) == S_OK);
	auto Other = NativeAccessiblePattern<ISelectionItemProvider>(*LeafRaw.Get(), UIA_SelectionItemPatternId);
	CHECK(Other->AddToSelection() == UIA_E_INVALIDOPERATION && A::PendingCommands(Tree) == 0);
	CHECK(Item->RemoveFromSelection() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(!Tree.GetSelectedNode() && !Tree.GetConfiguredSelectedNode() && Selections == 2);
	Client.Wait(
		[&](const auto& Values)
		{
			return AccessibleClientSequenceMatches(Values, UIA_SelectionItem_ElementRemovedFromSelectionEventId, RemovedOnce);
		});
	CHECK(Invoke->Invoke() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Activations == 1 && Tree.GetActivatedNode().Get() == &Child && !Tree.GetSelectedNode());
	CHECK(Expand->Collapse() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(!Parent.GetExpanded() && !Parent.GetConfiguredExpanded() && Expansions == 2);
	CHECK(Raises("property-raise", ParentPart, UIA_ExpandCollapseExpandCollapseStatePropertyId) == 2 &&
		Raises("structure-raise", ParentPart, StructureChangeType_ChildrenInvalidated) == 2);
	ExpansionDelivered(ExpandCollapseState_Collapsed);
	CHECK(ParentProvider->Navigate(NavigateDirection_FirstChild, &Missing) == S_OK && !Missing);
	UiaRect Bounds{};
	CHECK(ChildProvider->get_BoundingRectangle(&Bounds) == S_OK && Bounds.width == 0 && Bounds.height == 0);
	CHECK(AccessibleItemRuntime(*ChildProvider.Get()) == Identity);
	Tree.MoveNode(Child, {}, Tree.GetRootCount());
	CHECK(AccessibleItemRuntime(*ChildProvider.Get()) == Identity);
	ComPtr<IRawElementProviderFragment> NewParent;
	CHECK(ChildProvider->Navigate(NavigateDirection_Parent, &NewParent) == S_OK && NewParent == Fragment);
	CHECK(Item->Select() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Tree.GetSelectedNode().Get() == &Child);
	Tree.EraseNode(Child);
	BOOL Selected = FALSE;
	CHECK(Item->get_IsSelected(&Selected) == UIA_E_ELEMENTNOTAVAILABLE && !Tree.GetSelectedNode());
	CHECK(Raises("disconnect-end", AccessibleClientPart(ChildRuntime), 0) == 1);
	CHECK(std::none_of(Trace.Entries().begin(), Trace.Entries().end(),
		[](const auto& O)
		{
			return std::string_view(O.Event) == "window-disconnect-begin" || std::string_view(O.Event) == "destroy-notify";
		}));
	{
		TAccessibilityEventClient Fresh(Tree.GetHandle());
		CHECK(Fresh.Code == S_OK && Fresh.RootRuntime == Client.RootRuntime);
		Fresh.Selection();
		CHECK(Fresh.Code == S_OK && Fresh.SelectedIds.empty());
		Fresh.Close();
	}
	CHECK(!Detail::TAccessibilityAccess::Peer(Untouched) && A::DomainCount(Untouched) == 0);
	auto SelectedTwice = SelectedOnce;
	SelectedTwice.push_back(SelectedOnce.front());
	const auto SelectedRaises = Raises("automation-raise", AccessibleClientPart(ChildRuntime), UIA_SelectionItem_ElementSelectedEventId);
	const auto RemovedRaises = Raises("automation-raise", AccessibleClientPart(ChildRuntime), UIA_SelectionItem_ElementRemovedFromSelectionEventId);
	std::printf("ACCESSIBILITY_TREE_MEMBER_EVENTS selected_raises=%lld removed_raises=%lld expected_selected=2 expected_removed=1\n",
		static_cast<long long>(SelectedRaises), static_cast<long long>(RemovedRaises));
	CHECK(SelectedRaises == 2 && RemovedRaises == 1);
	std::vector<TAccessibleClientExpectedEvent> Structure{ { StructureChangeType_ChildrenInvalidated, ParentRuntime },
		{ StructureChangeType_ChildrenInvalidated, ParentRuntime }, { StructureChangeType_ChildrenInvalidated, Client.RootRuntime },
		{ StructureChangeType_ChildrenInvalidated, Client.RootRuntime } };
	std::vector<TAccessiblePartId> StructureParts;
	for (const auto& O : Trace.Entries())
		if (std::string_view(O.Event) == "structure-raised")
		{
			CHECK(O.Code == S_OK && O.Result == StructureChangeType_ChildrenInvalidated);
			StructureParts.push_back(O.Part);
		}
	CHECK(Trace.Matches(StructureParts, std::vector<TAccessiblePartId>{ ParentPart, ParentPart, 0, 0 }, "Tree member structure"));
	Client.Selection();
	CHECK(Client.Code == S_OK && Client.SelectedIds.empty());
	try
	{
		Client.Wait(
			[&](const auto& Values)
			{
				return AccessibleClientSequenceMatches(Values, UIA_SelectionItem_ElementSelectedEventId, SelectedTwice) &&
					AccessibleClientSequenceMatches(Values, UIA_SelectionItem_ElementRemovedFromSelectionEventId, RemovedOnce) &&
					AccessibleClientSequenceMatches(Values, UIA_StructureChangedEventId, Structure);
			});
	}
	catch (...)
	{
		Client.Trace("tree-member-events");
		(void)AccessibleClientSequenceMatches(Client.Events(), UIA_SelectionItem_ElementSelectedEventId, SelectedTwice, true);
		(void)AccessibleClientSequenceMatches(Client.Events(), UIA_SelectionItem_ElementRemovedFromSelectionEventId, RemovedOnce, true);
		throw;
	}
	Tree.AddNode({}, L"after member disposal");
	Structure.push_back({ StructureChangeType_ChildrenInvalidated, Client.RootRuntime });
	Client.Wait(
		[&](const auto& Values)
		{
			return AccessibleClientSequenceMatches(Values, UIA_StructureChangedEventId, Structure);
		});
	Client.Close();
	CHECK(AccessibleClientSequenceMatches(Client.Events(), UIA_SelectionItem_ElementSelectedEventId, SelectedTwice, true) &&
		AccessibleClientSequenceMatches(Client.Events(), UIA_SelectionItem_ElementRemovedFromSelectionEventId, RemovedOnce, true) &&
		AccessibleClientSequenceMatches(Client.Events(), UIA_SelectionItem_ElementAddedToSelectionEventId, {}, true) &&
		AccessibleClientSequenceMatches(Client.Events(), UIA_StructureChangedEventId, Structure, true));
	Tree.RecreateHandle();
	CHECK(Expand->get_ExpandCollapseState(&State) == UIA_E_ELEMENTNOTAVAILABLE);
	CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
	std::puts(
		"ACCESSIBILITY_TREE_MEMBERS lazy=1 optional_single=1 current_not_configured=1 leaf_refused=1 collapsed_identity=1 reparent_identity=1 invoke=1 remove_retired=1 recreate_retired=1 mta_selection=1 live_anchor_after_disposal=1 post_disposal_structure=1");
}

void AccessibilityTreeSelectivePublication()
{
	using Microsoft::WRL::ComPtr;
	using A = Detail::TNativeAccessibilityTestAccess;
	TNativeFixtureLease<TAccessibleTreeTag> F;
	auto& Root = *F.Host();
	auto& Tree = Root.Create<TTreeView>();
	Tree.Parent = &Root;
	Tree.SetGeometry(TChildGeometry{ { 0, 0 }, 240, 120 });
	std::vector<TComponentRef<TTreeNode>> Nodes;
	for (unsigned I = 0; I < 100; ++I)
		Nodes.emplace_back(Tree.AddNode({}, L"held sibling " + std::to_wstring(I)));
	Tree.SetSelectedNode(Nodes[0]);
	RealizeHost(Root, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(Tree);
	ComPtr<IRawElementProviderFragment> Fragment, Current;
	CHECK(Raw.As(&Fragment) == S_OK && Fragment->Navigate(NavigateDirection_FirstChild, &Current) == S_OK && Current);
	std::vector<ComPtr<IRawElementProviderFragment>> Held;
	while (Current)
	{
		Held.push_back(Current);
		ComPtr<IRawElementProviderFragment> Next;
		CHECK(Current->Navigate(NavigateDirection_NextSibling, &Next) == S_OK);
		Current = std::move(Next);
	}
	CHECK(Held.size() == 100);
	TAccessibilityEventClient Client(Tree.GetHandle());
	CHECK(Client.Code == S_OK);
	ComPtr<IRawElementProviderSimple> SecondRaw;
	CHECK(Held[1].As(&SecondRaw) == S_OK);
	auto Second = NativeAccessiblePattern<ISelectionItemProvider>(*SecondRaw.Get(), UIA_SelectionItemPatternId);
	const auto FirstRuntime = AccessibleItemRuntime(*Held[0].Get()), SecondRuntime = AccessibleItemRuntime(*Held[1].Get());
	const auto FirstPart = AccessibleClientPart(std::vector<int>(FirstRuntime.begin(), FirstRuntime.end()));
	const auto SecondPart = AccessibleClientPart(std::vector<int>(SecondRuntime.begin(), SecondRuntime.end()));
	const auto CheckRoute = [&](const char* Route, auto&& Change)
	{
		TAccessiblePublicationTrace Trace(
			Tree.GetHandle(), nullptr,
			+[](const A::TObservation& O) noexcept
			{
				return std::string_view(O.Event) == "comparison-begin" || std::string_view(O.Event) == "provider-created";
			});
		Change();
		unsigned Compared = 0, Created = 0;
		std::vector<TAccessiblePartId> Parts;
		for (const auto& O : Trace.Entries())
		{
			if (std::string_view(O.Event) == "provider-created")
				++Created;
			else
			{
				++Compared;
				Parts.push_back(O.Part);
				CHECK(!O.Part || O.Part == FirstPart || O.Part == SecondPart);
			}
		}
		std::sort(Parts.begin(), Parts.end());
		auto Expected = std::vector<TAccessiblePartId>{ 0, FirstPart, SecondPart };
		std::sort(Expected.begin(), Expected.end());
		std::printf("ACCESSIBILITY_TREE_SELECTIVE route=%s held=%zu comparisons=%u created=%u\n", Route, Held.size(), Compared, Created);
		CHECK(Compared == 3 && Parts == Expected && Created == 0);
		CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
	};
	CheckRoute("public",
		[&]
		{
			Tree.SetSelectedNode(Nodes[1]);
		});
	CheckRoute("native",
		[&]
		{
			const auto Item = NativeSendMessage(Tree.GetHandle(), TVM_GETNEXTITEM, TVGN_ROOT, 0);
			CHECK(NativeSendMessage(Tree.GetHandle(), TVM_SELECTITEM, TVGN_CARET, Item));
		});
	CheckRoute("uia",
		[&]
		{
			CHECK(Second->Select() == S_OK);
			DrainAccessibleSourceCommands();
		});
	CheckRoute("keyboard",
		[&]
		{
			NativeSendMessage(Tree.GetHandle(), WM_KEYDOWN, VK_UP, 0);
		});
	CHECK(Tree.GetSelectedNode().GetIdentity() == Nodes[0].GetIdentity());
	Client.Close();
}
