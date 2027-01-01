struct TAccessibleWinEvents
{
	struct TEntry
	{
		DWORD Event = 0;
		HWND Window = nullptr;
		LONG Object = 0, Child = 0;
		DWORD SourceThread = 0, EventTick = 0;
		std::uint64_t Arrived = 0;
	};

	inline static TAccessibleWinEvents* Active = nullptr;
	std::array<TEntry, 1024> Entries{};
	std::size_t Count = 0;
	bool Overflow = false;
	HWINEVENTHOOK Hook = nullptr;

	explicit TAccessibleWinEvents()
	{
		if (Active)
			throw std::logic_error("The selection WinEvent observer is already active.");
		Active = this;
		Hook = SetWinEventHook(EVENT_OBJECT_FOCUS, EVENT_OBJECT_STATECHANGE, nullptr, Observe, GetCurrentProcessId(), 0, WINEVENT_OUTOFCONTEXT);
		if (!Hook)
		{
			Active = nullptr;
			throw std::runtime_error("The process selection WinEvent observer failed.");
		}
		std::printf("SHARED_WINEVENT_OBSERVER pid=%lu thread=0 flags=%lu range=%lu..%lu\n", GetCurrentProcessId(),
			static_cast<unsigned long>(WINEVENT_OUTOFCONTEXT), static_cast<unsigned long>(EVENT_OBJECT_FOCUS),
			static_cast<unsigned long>(EVENT_OBJECT_STATECHANGE));
	}

	~TAccessibleWinEvents()
	{
		CHECK(UnhookWinEvent(Hook));
		Active = nullptr;
		std::printf("SHARED_WINEVENT_TOTAL count=%zu overflow=%d\n", Count, Overflow);
		for (std::size_t I = 0; I < Count; ++I)
		{
			const auto& E = Entries[I];
			std::printf("SHARED_WINEVENT order=%zu event=%lu hwnd=%p object=%ld child=%ld source_thread=%lu generated=%lu arrived=%llu\n", I,
				static_cast<unsigned long>(E.Event), E.Window, E.Object, E.Child, static_cast<unsigned long>(E.SourceThread),
				static_cast<unsigned long>(E.EventTick), static_cast<unsigned long long>(E.Arrived));
		}
		CHECK(!Overflow);
	}

	static void CALLBACK Observe(HWINEVENTHOOK Observer, DWORD Event, HWND Window, LONG Object, LONG Child, DWORD Thread, DWORD Tick) noexcept
	{
		auto* State = Active;
		if (!State || State->Hook != Observer)
			return;
		if (State->Count < State->Entries.size())
			State->Entries[State->Count++] = { Event, Window, Object, Child, Thread, Tick, GetTickCount64() };
		else
			State->Overflow = true;
	}
};

struct TAccessibleInputEvents
{
	using Access = Detail::TNativeAccessibilityTestAccess;
	inline static TAccessibleInputEvents* Current = nullptr;
	Access::TObserver Previous;
	HWND Window;
	unsigned Focus = 0, Selection = 0;
	TAccessiblePartId FocusPart = 0;

	explicit TAccessibleInputEvents(HWND Value)
		: Previous(Access::Observe(Observe))
		, Window(Value)
	{
		Current = this;
	}

	~TAccessibleInputEvents()
	{
		Access::Observe(Previous);
		Current = nullptr;
	}

	static void Observe(const Access::TObservation& O) noexcept
	{
		auto& S = *Current;
		if (O.Window == S.Window && std::string_view(O.Event) == "automation-raise")
		{
			if (O.Result == UIA_AutomationFocusChangedEventId)
			{
				++S.Focus;
				S.FocusPart = O.Part;
				std::printf("ACCESSIBILITY_INPUT_FOCUS_OBSERVATION count=%u window=%p part=%llu presentation=%llu\n", S.Focus, O.Window,
					static_cast<unsigned long long>(O.Part), static_cast<unsigned long long>(O.Presentation));
			}
			if (O.Result == UIA_SelectionItem_ElementSelectedEventId)
				++S.Selection;
		}
		if (S.Previous)
			S.Previous(O);
	}
};

std::size_t AccessibleFocusBoundary(TAccessibilityEventClient& Client, std::size_t Begin, const std::vector<int>& Runtime, const char* Phase)
{
	const auto Values = Client.Events();
	std::size_t Count = 0;
	bool Matching = true;
	for (std::size_t I = Begin; I < Values.size(); ++I)
	{
		const auto& E = Values[I];
		if (E.Kind != TAccessibleClientEvent::TKind::Automation || E.Id != UIA_AutomationFocusChangedEventId)
			continue;
		++Count;
		Matching = Matching && E.Code == S_OK && E.Runtime == Runtime;
	}
	std::printf(
		"ACCESSIBILITY_FOCUS_BOUNDARY phase=%s client_count=%zu matching=%d begin=%zu end=%zu\n", Phase, Count, Matching, Begin, Values.size());
	Client.FocusState(Runtime);
	std::printf("ACCESSIBILITY_FOCUS_CURRENT phase=%s hr=%08lx current=%d previous_read=%d previous=%d\n", Phase,
		static_cast<unsigned long>(Client.Code), Client.CurrentFocus, Client.PreviousFocusRead, Client.PreviousFocus);
	const bool Current = Client.Code == S_OK && Client.CurrentFocus && (!Client.PreviousFocusRead || !Client.PreviousFocus);
	CHECK(Current);
	if (!Current)
		throw TScenarioFailure{};
	return Count;
}

#include "accessibility_pages_input_tests.inc"
#include "accessibility_list_view_input_tests.inc"
#include "accessibility_property_grid_input_tests.inc"

void AccessibilityChildWindowScope(TPanel& Panel, TButton& Other)
{
	using Microsoft::WRL::ComPtr;
	auto State = std::make_shared<TAccessibleViewsState>();
	auto& Semantic = Panel.Create<TAccessibleViewsControl>(State);
	Semantic.Parent = &Panel;
	Semantic.SetGeometry(TChildGeometry{ { 5, 5 }, 175, 110 });
	auto& Host = Panel.Create<TAccessibleAuxiliaryHost>(Semantic, State, true);
	Host.Parent = &Panel;
	Host.SetGeometry(TChildGeometry{ { 5, 5 }, 175, 110 });
	auto& Editor = Host.Create<TTextEdit>();
	Editor.Parent = &Host;
	Editor.SetGeometry(TChildGeometry{ { 20, 20 }, 110, 20 });
	auto& Peerless = Host.Create<TAccessiblePeerlessControl>();
	Peerless.Parent = &Host;
	Peerless.SetGeometry(TChildGeometry{ { 140, 80 }, 25, 20 });
	Semantic.Realize();
	Host.Realize();
	auto Raw = NativeAccessibleRaw(Host);
	ComPtr<IAccessible> EditorPublic;
	const auto EditorCode = Detail::TNativeAccessibilityTestAccess::ClientObject(Editor, IID_PPV_ARGS(&EditorPublic));
	CHECK(EditorCode == S_OK && EditorPublic);
	if (EditorCode != S_OK || !EditorPublic)
		throw TScenarioFailure{};
	ComPtr<IUnknown> EditorIdentity;
	CHECK(EditorPublic.As(&EditorIdentity) == S_OK);
	ComPtr<IRawElementProviderFragment> Fragment, Member;
	ComPtr<IAccessible> RootLegacy, MemberLegacy;
	CHECK(Raw.As(&Fragment) == S_OK && Raw.As(&RootLegacy) == S_OK);
	CHECK(Fragment->Navigate(NavigateDirection_FirstChild, &Member) == S_OK && Member);
	CHECK(Member.As(&MemberLegacy) == S_OK);
	{
		TAccessibilityDiagnosticClient Client(Host.GetHandle());
		Client.Phase(1);
		CHECK(Client.Code == S_OK);
		Client.Phase(24);
		const auto PhysicalCount = std::count(Client.ChildWindows.begin(), Client.ChildWindows.end(), HandleToLong(Peerless.GetHandle()));
		std::size_t Members = 0;
		for (std::size_t I = 0; I < Client.ChildNames.size(); ++I)
		{
			std::printf("ACCESSIBILITY_VISIBLE_HWND_CHILD index=%zu name=[%ls] framework=[%ls] hwnd=%ld\n", I, Client.ChildNames[I].c_str(),
				Client.ChildFrameworks[I].c_str(), Client.ChildWindows[I]);
			if (Client.ChildNames[I] == L"View transport" && Client.ChildFrameworks[I] == L"DCL" && !Client.ChildWindows[I])
				++Members;
		}
		std::printf("ACCESSIBILITY_VISIBLE_HWND_ENUM hr=%08lx expected=%p physical_count=%lld members=%zu sibling_order=%d\n",
			static_cast<unsigned long>(Client.Code), Peerless.GetHandle(), static_cast<long long>(PhysicalCount), Members,
			Client.ChildSiblingRoundTrip);
		const bool Present = Client.Code == S_OK && PhysicalCount == 1 && Members == 1 && Client.ChildSiblingRoundTrip;
		CHECK(Present);
		if (!Present)
			throw TScenarioFailure{};
		Client.DiscoverParents(Peerless.GetHandle());
		CHECK(Client.Code == S_OK && !Client.ParentWindows.empty() && Client.ParentWindows.front() == Host.GetHandle());
	}
	Detail::TFormAccess::Focus(Editor, Editor.GetHandle());
	CHECK(GetFocus() == Editor.GetHandle());
	const auto CheckEditor = [&](VARIANT& Value, const char* Phase)
	{
		ComPtr<IUnknown> Child;
		ComPtr<IAccessible> Accessible;
		HWND Window = nullptr;
		HRESULT IdentityCode = E_UNEXPECTED, AccessibleCode = E_UNEXPECTED, WindowCode = E_UNEXPECTED;
		if (Value.vt == VT_DISPATCH)
		{
			IdentityCode = Value.pdispVal->QueryInterface(IID_PPV_ARGS(&Child));
			AccessibleCode = Value.pdispVal->QueryInterface(IID_PPV_ARGS(&Accessible));
			if (SUCCEEDED(AccessibleCode))
				WindowCode = WindowFromAccessibleObject(Accessible.Get(), &Window);
		}
		VARIANT Self{}, Role{};
		Self.vt = VT_I4;
		Self.lVal = CHILDID_SELF;
		const auto RoleCode = Accessible ? Accessible->get_accRole(Self, &Role) : E_NOINTERFACE;
		const bool WindowRole = RoleCode == S_OK && Role.vt == VT_I4 && Role.lVal == ROLE_SYSTEM_WINDOW;
		VariantClear(&Role);
		std::printf(
			"ACCESSIBILITY_CHILD_WINDOW_TARGET phase=%s type=%u identity_hr=%08lx accessible_hr=%08lx window_hr=%08lx expected_hwnd=%p actual_hwnd=%p public_expected=%p actual_identity=%p same_public_identity=%d\n",
			Phase, static_cast<unsigned>(Value.vt), static_cast<unsigned long>(IdentityCode), static_cast<unsigned long>(AccessibleCode),
			static_cast<unsigned long>(WindowCode), Editor.GetHandle(), Window, EditorIdentity.Get(), Child.Get(), Child == EditorIdentity);
		const bool Matches = Value.vt == VT_DISPATCH && IdentityCode == S_OK && AccessibleCode == S_OK && WindowCode == S_OK &&
			Window == Editor.GetHandle() && WindowRole;
		CHECK(Matches);
		return Matches;
	};
	VARIANT RootFocus{}, MemberFocus{}, RootHit{}, MemberHit{};
	CHECK(RootLegacy->get_accFocus(&RootFocus) == S_OK);
	const auto FocusMatches = CheckEditor(RootFocus, "focus");
	CHECK(MemberLegacy->get_accFocus(&MemberFocus) == S_OK && MemberFocus.vt == VT_EMPTY);
	POINT Point = NativePoint(Host, { 22, 22 });
	std::printf("ACCESSIBILITY_CHILD_WINDOW_HIT_POINT dpi=%u logical=22,22 native=%ld,%ld\n", Host.GetWindowDpi()->Value, Point.x, Point.y);
	CHECK(ClientToScreen(Host.GetHandle(), &Point));
	CHECK(RootLegacy->accHitTest(Point.x, Point.y, &RootHit) == S_OK);
	const auto HitMatches = CheckEditor(RootHit, "hit");
	CHECK(MemberLegacy->accHitTest(Point.x, Point.y, &MemberHit) == S_OK && MemberHit.vt == VT_I4 && MemberHit.lVal == CHILDID_SELF);
	VariantClear(&RootFocus);
	VariantClear(&MemberFocus);
	VariantClear(&RootHit);
	VariantClear(&MemberHit);
	if (!FocusMatches || !HitMatches)
		throw TScenarioFailure{};
	Detail::TFormAccess::Focus(Other, Other.GetHandle());
	Panel.Erase(Host);
	Panel.Erase(Semantic);
	std::puts("ACCESSIBILITY_CHILD_WINDOW_SCOPE native_dcl_child=1 root_focus_routes=1 member_focus_empty=1 root_hit_routes=1 member_hit_self=1");
}

void AccessibilityTreeFocus(TPanel& Panel, TButton& Other)
{
	using Microsoft::WRL::ComPtr;
	using A = Detail::TNativeAccessibilityTestAccess;
	Detail::TFormAccess::Focus(Other, Other.GetHandle());
	auto& Tree = Panel.Create<TTreeView>();
	Tree.Parent = &Panel;
	Tree.SetGeometry(TChildGeometry{ { 5, 5 }, 175, 110 });
	auto& First = Tree.AddNode({}, L"first focus");
	auto& Second = Tree.AddNode({}, L"second focus");
	auto& Untouched = Tree.AddNode({}, L"untouched focus");
	Tree.SetSelectedNode(TComponentRef<TTreeNode>(First));
	Tree.Realize();
	auto Raw = NativeAccessibleRaw(Tree);
	ComPtr<IRawElementProviderFragmentRoot> FragmentRoot;
	ComPtr<IAccessible> Legacy;
	CHECK(Raw.As(&FragmentRoot) == S_OK && Raw.As(&Legacy) == S_OK);
	ComPtr<IRawElementProviderFragment> Focused;
	const auto SelectedPeer = Detail::TAccessibilityAccess::Peer(First);
	CHECK(FragmentRoot->GetFocus(&Focused) == S_OK && !Focused);
	CHECK(Detail::TAccessibilityAccess::Peer(First) == SelectedPeer && !Detail::TAccessibilityAccess::Peer(Second));
	const auto MoveOut = [&](TAccessibilityEventClient& Events, const std::vector<int>& Runtime, const char* Phase)
	{
		const auto Count = [&](const auto& Values)
		{
			return std::count_if(Values.begin(), Values.end(),
				[&](const auto& E)
				{
					return E.Kind == TAccessibleClientEvent::TKind::Automation && E.Id == UIA_AutomationFocusChangedEventId && E.Code == S_OK &&
						E.Runtime == Runtime;
				});
		};
		const auto Before = Count(Events.Events());
		Detail::TFormAccess::Focus(Other, Other.GetHandle());
		CHECK(GetFocus() == Other.GetHandle());
		Events.Wait(
			[&](const auto& Values)
			{
				return Count(Values) > Before;
			});
		Events.Trace(Phase);
		std::printf("ACCESSIBILITY_TREE_FOCUS_BARRIER phase=%s previous=%lld observed=%lld\n", Phase, static_cast<long long>(Before),
			static_cast<long long>(Count(Events.Events())));
	};
	{
		TAccessibleInputEvents Emitted(Tree.GetHandle());
		TAccessibilityEventClient Events(Tree.GetHandle(), true);
		CHECK(Events.Code == S_OK);
		const auto OtherRuntime = Events.WindowRuntime(Other.GetHandle());
		CHECK(Events.Code == S_OK && !OtherRuntime.empty());
		const auto CheckFocus = [&](TTreeNode& Expected, unsigned Count, std::size_t Begin, bool Gain)
		{
			CHECK(FragmentRoot->GetFocus(&Focused) == S_OK && Focused);
			std::printf("ACCESSIBILITY_TREE_FOCUS_EXPECT expected_count=%u actual_count=%u part=%llu node=%llu\n", Count, Emitted.Focus,
				static_cast<unsigned long long>(Emitted.FocusPart), static_cast<unsigned long long>(Expected.GetIdentity()));
			CHECK(Emitted.Focus == Count);
			Events.Selection();
			CHECK(Events.Code == S_OK && Events.SelectedIds.size() == 1);
			if (Events.SelectedIds.size() != 1)
				throw TScenarioFailure{};
			const auto Runtime = Events.SelectedIds.front();
			CHECK(Emitted.FocusPart == AccessibleClientPart(Runtime));
			const auto BeforeEvents = Events.Events();
			const auto IsNamed = [&](const auto& E)
			{
				return E.Kind == TAccessibleClientEvent::TKind::Automation && E.Id == UIA_AutomationFocusChangedEventId && E.Code == S_OK &&
					E.Runtime == Runtime;
			};
			const auto NamedBefore = std::count_if(BeforeEvents.begin(), BeforeEvents.begin() + Begin, IsNamed);
			Events.Wait(
				[&](const auto& Values)
				{
					return std::count_if(Values.begin(), Values.end(), IsNamed) > NamedBefore;
				});
			Events.Trace("tree-focus-boundary");
			const auto Values = Events.Events();
			const auto ActualNamedCount = std::count_if(Values.begin(), Values.end(), IsNamed);
			const auto BoundaryCount = AccessibleFocusBoundary(Events, Begin, Runtime, Gain ? "tree-window-gain" : "tree-member-move");
			std::printf("ACCESSIBILITY_TREE_CLIENT_FOCUS window_gain=%d boundary=%zu cumulative=%lld node=%llu\n", Gain, BoundaryCount,
				static_cast<long long>(ActualNamedCount), static_cast<unsigned long long>(Expected.GetIdentity()));
			VARIANT Focus{};
			CHECK(Legacy->get_accFocus(&Focus) == S_OK && Focus.vt == VT_DISPATCH);
			ComPtr<IRawElementProviderFragment> Member;
			if (Focus.vt == VT_DISPATCH)
				CHECK(Focus.pdispVal->QueryInterface(IID_PPV_ARGS(&Member)) == S_OK);
			CHECK(Member == Focused);
			VariantClear(&Focus);
			CHECK(!Detail::TAccessibilityAccess::Peer(Untouched) && A::DomainCount(Untouched) == 0);
			CHECK(Emitted.Focus == Count);
		};
		auto Begin = Events.Events().size();
		Detail::TFormAccess::Focus(Tree, Tree.GetHandle());
		CheckFocus(First, 1, Begin, true);
		auto Held = Focused;
		const auto Id = AccessibleItemRuntime(*Held.Get());
		MoveOut(Events, OtherRuntime, "before-held-tree-gain");
		CHECK(Emitted.Focus == 1);
		Begin = Events.Events().size();
		Detail::TFormAccess::Focus(Tree, Tree.GetHandle());
		CheckFocus(First, 2, Begin, true);
		const auto Item = NativeSendMessage(Tree.GetHandle(), TVM_GETNEXTITEM, TVGN_ROOT, 0);
		const auto Next = NativeSendMessage(Tree.GetHandle(), TVM_GETNEXTITEM, TVGN_NEXT, Item);
		Begin = Events.Events().size();
		CHECK(NativeSendMessage(Tree.GetHandle(), TVM_SELECTITEM, TVGN_CARET, Next));
		CheckFocus(Second, 3, Begin, false);
		Begin = Events.Events().size();
		CHECK(NativeSendMessage(Tree.GetHandle(), TVM_SELECTITEM, TVGN_CARET, Item));
		CheckFocus(First, 4, Begin, false);
		CHECK(Focused == Held && AccessibleItemRuntime(*Held.Get()) == Id);
		MoveOut(Events, OtherRuntime, "before-empty-tree-gain");
		CHECK(Emitted.Focus == 4);
		CHECK(FragmentRoot->GetFocus(&Focused) == S_OK && !Focused);
		VARIANT NoFocus{};
		CHECK(Legacy->get_accFocus(&NoFocus) == S_OK && NoFocus.vt == VT_EMPTY);

		Events.Close();
	}
	Tree.EraseNode(First);
	Tree.EraseNode(Second);
	Tree.EraseNode(Untouched);
	CHECK(Tree.GetRootCount() == 0 && !Tree.GetSelectedNode());
	{
		TAccessibleInputEvents Emitted(Tree.GetHandle());
		TAccessibilityEventClient Events(Tree.GetHandle(), true);
		CHECK(Events.Code == S_OK);
		const auto OtherRuntime = Events.WindowRuntime(Other.GetHandle());
		CHECK(Events.Code == S_OK && !OtherRuntime.empty());
		const auto FocusCount = [&](const auto& Values, const auto& Runtime)
		{
			return std::count_if(Values.begin(), Values.end(),
				[&](const auto& E)
				{
					return E.Kind == TAccessibleClientEvent::TKind::Automation && E.Id == UIA_AutomationFocusChangedEventId && E.Code == S_OK &&
						E.Runtime == Runtime;
				});
		};
		const auto Begin = Events.Events().size();
		Detail::TFormAccess::Focus(Tree, Tree.GetHandle());
		Events.Wait(
			[&](const auto& Values)
			{
				return FocusCount(Values, Events.RootRuntime) >= 1;
			});
		Events.Trace("empty-tree-window-gain");
		CHECK(Emitted.Focus == 1 && Emitted.FocusPart == 0);
		AccessibleFocusBoundary(Events, Begin, Events.RootRuntime, "empty-tree-window-gain");
		const auto MemberBegin = Events.Events().size();
		auto& New = Tree.AddNode({}, L"first from empty");
		const auto Item = NativeSendMessage(Tree.GetHandle(), TVM_GETNEXTITEM, TVGN_ROOT, 0);
		CHECK(Item && NativeSendMessage(Tree.GetHandle(), TVM_SELECTITEM, TVGN_CARET, Item));
		CHECK(Tree.GetSelectedNode().Get() == &New && !Tree.GetConfiguredSelectedNode());
		Events.Selection();
		CHECK(Events.Code == S_OK && Events.SelectedIds.size() == 1);
		if (Events.SelectedIds.size() != 1)
			throw TScenarioFailure{};
		const auto Runtime = Events.SelectedIds.front();
		Events.Wait(
			[&](const auto& Values)
			{
				return FocusCount(Values, Runtime) >= 1;
			});
		Events.Trace("empty-tree-self-to-member");
		const auto Count = FocusCount(Events.Events(), Runtime);
		AccessibleFocusBoundary(Events, MemberBegin, Runtime, "empty-tree-self-to-member");
		std::printf("ACCESSIBILITY_TREE_SELF_TO_MEMBER minimum_client=1 actual_client=%lld expected_dcl=2 actual_dcl=%u\n",
			static_cast<long long>(Count), Emitted.Focus);
		CHECK(Emitted.Focus == 2 && Emitted.FocusPart == AccessibleClientPart(Runtime));
		MoveOut(Events, OtherRuntime, "before-child-scope-gain");
		CHECK(Emitted.Focus == 2);
		Events.Close();
	}
	Panel.Erase(Tree);
	A::Drain();
	std::puts(
		"ACCESSIBILITY_TREE_FOCUS gain_dcl_owned=1 first_caret=1 held_caret=1 exact_internal_events=2 leave_quiet=1 deepest_agreement=1 untouched_lazy=1");
}

void AccessibilityComboFocus(TPanel& Panel, TButton& Other)
{
	using Microsoft::WRL::ComPtr;
	const auto Check = [&](TComboBox& Control, const char* Family)
	{
		Control.Realize();
		auto Raw = NativeAccessibleRaw(Control);
		ComPtr<IRawElementProviderFragmentRoot> Root;
		ComPtr<IRawElementProviderFragment> Self, Focused;
		CHECK(Raw.As(&Root) == S_OK && Raw.As(&Self) == S_OK);
		TAccessibleInputEvents Emitted(Control.GetHandle());
		TAccessibilityEventClient Events(Control.GetHandle(), true);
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
		for (unsigned Gain = 1; Gain <= 2; ++Gain)
		{
			const auto Before = Events.Events();
			const auto Previous = Count(Before, Events.RootRuntime);
			Detail::TFormAccess::Focus(Control, Control.GetHandle());
			CHECK(GetFocus() == Control.GetHandle());
			Events.Wait(
				[&](const auto& Values)
				{
					return Count(Values, Events.RootRuntime) > Previous;
				});
			Events.Trace(Family);
			AccessibleFocusBoundary(Events, Before.size(), Events.RootRuntime, Family);
			CHECK(Emitted.Focus == Gain && Emitted.FocusPart == 0);
			CHECK(Root->GetFocus(&Focused) == S_OK && Focused == Self);
			std::printf("ACCESSIBILITY_FAMILY_FOCUS family=%s gain=%u expected_dcl=%u actual_dcl=%u part=%llu\n", Family, Gain, Gain, Emitted.Focus,
				static_cast<unsigned long long>(Emitted.FocusPart));
			const auto ButtonBefore = Count(Events.Events(), OtherRuntime);
			Detail::TFormAccess::Focus(Other, Other.GetHandle());
			CHECK(GetFocus() == Other.GetHandle());
			Events.Wait(
				[&](const auto& Values)
				{
					return Count(Values, OtherRuntime) > ButtonBefore;
				});
			CHECK(Emitted.Focus == Gain && Root->GetFocus(&Focused) == S_OK && !Focused);
			Events.FocusState(Events.RootRuntime);
			CHECK(Events.Code == S_OK && !Events.CurrentFocus);
		}
		Control.SetStyle(TComboBoxStyle::DropDown);
		auto Current = NativeAccessibleRaw(Control);
		ComPtr<IRawElementProviderFragment> CurrentRoot, Editor;
		ComPtr<IAccessible> Legacy;
		CHECK(Current.As(&CurrentRoot) == S_OK && Current.As(&Legacy) == S_OK);
		CHECK(CurrentRoot->Navigate(NavigateDirection_FirstChild, &Editor) == S_OK && Editor);
		COMBOBOXINFO Info{ sizeof(Info) };
		CHECK(GetComboBoxInfo(Control.GetHandle(), &Info));
		RECT Bounds{};
		CHECK(GetWindowRect(Info.hwndItem, &Bounds));
		VARIANT Hit{}, Focus{};
		CHECK(Legacy->accHitTest((Bounds.left + Bounds.right) / 2, (Bounds.top + Bounds.bottom) / 2, &Hit) == S_OK &&
			AccessibilityMsaaMemberMatches(Hit, *Editor.Get(), "combo-editor-hit"));
		VariantClear(&Hit);
		Detail::TFormAccess::Focus(Control, Control.GetHandle());
		CHECK(GetFocus() == Info.hwndItem);
		CHECK(Legacy->get_accFocus(&Focus) == S_OK && AccessibilityMsaaMemberMatches(Focus, *Editor.Get(), "combo-editor-focus"));
		VariantClear(&Focus);
		const auto ButtonBefore = Count(Events.Events(), OtherRuntime);
		Detail::TFormAccess::Focus(Other, Other.GetHandle());
		CHECK(GetFocus() == Other.GetHandle());
		Events.Wait(
			[&](const auto& Values)
			{
				return Count(Values, OtherRuntime) > ButtonBefore;
			});
		Events.Close();
	};
	{
		auto& Combo = Panel.Create<TComboBox>();
		Combo.Parent = &Panel;
		Combo.SetGeometry(TChildGeometry{ { 5, 5 }, 175, std::nullopt });
		Combo.SetStyle(TComboBoxStyle::DropDownList);
		const std::array<std::wstring_view, 2> Items{ L"First", L"Second" };
		Combo.SetItems(Items, 0);
		Check(Combo, "combo");
		Panel.Erase(Combo);
	}
	std::puts("ACCESSIBILITY_FAMILY_FOCUS_COMPLETE family=combo gains=2 delivery=1 current=1 loss_quiet=1");
}

void AccessibilityTreeCollapsedScroll(TPanel& Panel, TButton& Other)
{
	using Microsoft::WRL::ComPtr;
	using A = Detail::TNativeAccessibilityTestAccess;
	Detail::TFormAccess::Focus(Other, Other.GetHandle());
	const auto Focus = GetFocus();
	auto& Tree = Panel.Create<TTreeView>();
	Tree.Parent = &Panel;
	Tree.SetGeometry(TChildGeometry{ { 5, 5 }, 175, 110 });
	auto& Parent = Tree.AddNode({}, L"parent");
	auto& Branch = Tree.AddNode(TComponentRef<TTreeNode>(Parent), L"branch");
	Tree.AddNode(TComponentRef<TTreeNode>(Branch), L"leaf");
	Tree.AddNode({}, L"following");
	Tree.Realize();
	auto Raw = NativeAccessibleRaw(Tree);
	ComPtr<IRawElementProviderFragment> Fragment;
	CHECK(Raw.As(&Fragment) == S_OK);
	const auto Navigate = [](IRawElementProviderFragment& From, NavigateDirection Direction)
	{
		ComPtr<IRawElementProviderFragment> Result;
		const auto Code = From.Navigate(Direction, &Result);
		CHECK(Code == S_OK && Result);
		if (Code != S_OK || !Result)
			throw TScenarioFailure{};
		return Result;
	};
	auto ParentFragment = Navigate(*Fragment.Get(), NavigateDirection_FirstChild);
	auto FollowingFragment = Navigate(*ParentFragment.Get(), NavigateDirection_NextSibling);
	ComPtr<IRawElementProviderSimple> ParentRaw, BranchRaw, LeafRaw;
	CHECK(ParentFragment.As(&ParentRaw) == S_OK);
	auto ParentExpand = NativeAccessiblePattern<IExpandCollapseProvider>(*ParentRaw.Get(), UIA_ExpandCollapsePatternId);
	CHECK(ParentExpand->Expand() == S_OK);
	DrainAccessibleSourceCommands();
	auto BranchFragment = Navigate(*ParentFragment.Get(), NavigateDirection_FirstChild);
	CHECK(BranchFragment.As(&BranchRaw) == S_OK);
	auto BranchExpand = NativeAccessiblePattern<IExpandCollapseProvider>(*BranchRaw.Get(), UIA_ExpandCollapsePatternId);
	CHECK(BranchExpand->Expand() == S_OK);
	DrainAccessibleSourceCommands();
	auto LeafFragment = Navigate(*BranchFragment.Get(), NavigateDirection_FirstChild);
	CHECK(LeafFragment.As(&LeafRaw) == S_OK);
	CHECK(BranchExpand->Collapse() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(ParentExpand->Collapse() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(!Parent.GetExpanded() && !Branch.GetExpanded());
	UiaRect Before{}, FollowingBefore{}, After{}, FollowingAfter{};
	CHECK(LeafFragment->get_BoundingRectangle(&Before) == S_OK && Before.width == 0 && Before.height == 0);
	CHECK(FollowingFragment->get_BoundingRectangle(&FollowingBefore) == S_OK && FollowingBefore.height > 0);
	VARIANT Offscreen{};
	CHECK(LeafRaw->GetPropertyValue(UIA_IsOffscreenPropertyId, &Offscreen) == S_OK && Offscreen.vt == VT_BOOL && Offscreen.boolVal == VARIANT_TRUE);
	VariantClear(&Offscreen);
	const std::array<PROPERTYID, 1> Properties{ UIA_ExpandCollapseExpandCollapseStatePropertyId };
	TAccessibilityEventClient Client(Tree.GetHandle(), false, nullptr, {}, Properties);
	CHECK(Client.Code == S_OK);
	const auto ParentRuntime = Client.FirstChildRuntime();
	CHECK(Client.Code == S_OK && !ParentRuntime.empty());
	unsigned ParentEvents = 0, BranchEvents = 0;
	Parent.GetOnExpandedChange().BindRuntime(Panel,
		[&](TComponent&)
		{
			++ParentEvents;
		});
	Branch.GetOnExpandedChange().BindRuntime(Panel,
		[&](TComponent&)
		{
			++BranchEvents;
		});
	TAccessiblePublicationTrace Trace(
		Tree.GetHandle(), nullptr,
		+[](const A::TObservation& O) noexcept
		{
			return std::string_view(O.Event) == "property-raised" && O.Result == UIA_ExpandCollapseExpandCollapseStatePropertyId;
		});
	auto Scroll = NativeAccessiblePattern<IScrollItemProvider>(*LeafRaw.Get(), UIA_ScrollItemPatternId);
	CHECK(Scroll->ScrollIntoView() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Parent.GetExpanded() && Branch.GetExpanded() && !Parent.GetConfiguredExpanded() && !Branch.GetConfiguredExpanded());
	CHECK(ParentEvents == 1 && BranchEvents == 1 && GetFocus() == Focus && !Tree.GetSelectedNode());
	CHECK(LeafFragment->get_BoundingRectangle(&After) == S_OK && After.width > 0 && After.height > 0);
	CHECK(FollowingFragment->get_BoundingRectangle(&FollowingAfter) == S_OK && FollowingAfter.top > FollowingBefore.top);
	CHECK(LeafRaw->GetPropertyValue(UIA_IsOffscreenPropertyId, &Offscreen) == S_OK && Offscreen.vt == VT_BOOL && Offscreen.boolVal == VARIANT_FALSE);
	VariantClear(&Offscreen);
	const auto BranchRuntime = Client.FirstChildRuntime(2);
	CHECK(Client.Code == S_OK && !BranchRuntime.empty());
	const auto ParentPart = AccessibleClientPart(ParentRuntime), BranchPart = AccessibleClientPart(BranchRuntime);
	std::vector<TAccessibleClientExpectedEvent> Expected;
	unsigned ParentRaises = 0, BranchRaises = 0;
	for (const auto& O : Trace.Entries())
	{
		CHECK(O.Code == S_OK && (O.Part == ParentPart || O.Part == BranchPart));
		if (O.Part == ParentPart)
			++ParentRaises;
		else
			++BranchRaises;
		Expected.push_back({ UIA_ExpandCollapseExpandCollapseStatePropertyId, O.Part == ParentPart ? ParentRuntime : BranchRuntime });
	}
	CHECK(ParentRaises == 1 && BranchRaises == 1);
	const auto Matches = [&](const auto& Values)
	{
		return AccessibleClientSequenceMatches(
			Values, UIA_AutomationPropertyChangedEventId, Expected, false, TAccessibleClientEvent::TKind::Property);
	};
	Client.Wait(Matches);
	Client.Close();
	CHECK(Matches(Client.Events()));
	for (const auto& E : Client.Events())
		if (E.Kind == TAccessibleClientEvent::TKind::Property && E.Id == UIA_ExpandCollapseExpandCollapseStatePropertyId)
			CHECK(E.Type == VT_I4 && E.Number == static_cast<double>(ExpandCollapseState_Expanded));
	Panel.Erase(Tree);
	std::puts(
		"ACCESSIBILITY_TREE_COLLAPSED_SCROLL normal_mode=1 ancestors=2 expansion_events=2 held_bounds=1 offscreen=1 configured_unchanged=1 focus_unchanged=1");
}

void AccessibilityInput(TForm& Root, TButton& OriginalFocus)
{
	using Microsoft::WRL::ComPtr;
	using Access = Detail::TNativeAccessibilityTestAccess;
	TApplication App(Root.GetContext());
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	const auto Active = GetActiveWindow(), Capture = GetCapture();
	CHECK(GetFocus() == OriginalFocus.GetHandle() && Active == Root.GetHandle());
	CHECK(Access::PendingCommands(Root) == 0 && !Root.GetActionList());
	std::vector<TComponentRef<TControl>> OriginalOrder;
	for (std::size_t I = 0; I < Root.GetControlCount(); ++I)
		OriginalOrder.emplace_back(Root.GetControl(I));
	CHECK(OriginalOrder.size() == 4);
	auto& Panel = Root.Create<TPanel>();
	Panel.SetParent(&Root);
	Panel.SetGeometry(TChildGeometry{ { 10, 60 }, 200, 130 });
	auto& Button = Panel.Create<TButton>();
	Button.SetParent(&Panel);
	Button.SetCaption(L"Accessible invoke");
	Button.SetGeometry(TChildGeometry{ { 5, 5 }, 160, 25 });
	auto& List = Panel.Create<TListBox>();
	List.SetParent(&Panel);
	List.SetGeometry(TChildGeometry{ { 5, 35 }, 160, 70 });
	const std::array<std::wstring_view, 2> Items{ L"First focus item", L"Second focus item" };
	List.SetItems(Items, 0);
	auto& Actions = Panel.Create<TActionList>();
	auto& Action = Actions.Add();
	Action.Caption = L"Accessible action";
	Root.SetActionList(TComponentRef<TActionList>(Actions));
	Button.SetAction(TComponentRef<TAction>(Action));
	unsigned Calls = 0, Clicks = 0, Changes = 0;
	Action.GetOnExecute().BindRuntime(Root,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &Action && Access::ComDepth() == 0);
			++Calls;
		});
	List.GetOnSelectionChange().BindRuntime(Root,
		[&](TComponent&)
		{
			CHECK(Access::ComDepth() == 0);
			++Changes;
		});
	Panel.Realize();
	const TComponentRef<TPanel> WeakPanel(Panel);
	const TComponentRef<TButton> WeakButton(Button);
	const TComponentRef<TListBox> WeakList(List);
	const TComponentRef<TActionList> WeakActions(Actions);
	auto ButtonRaw = NativeAccessibleRaw(Button), ListRaw = NativeAccessibleRaw(List);
	const auto Pump = []
	{
		MSG M{};
		while (PeekMessageW(&M, nullptr, Detail::AccessibilityCommandMessage, Detail::AccessibilityCommandMessage, PM_REMOVE))
			DispatchMessageW(&M);
		TNativeCallbackScope::Check("accessible input command drain");
	};
	TAccessibleClientShutdown ButtonShutdown, ListShutdown, EventsShutdown;
	{
		Detail::TFormAccess::Focus(Button, Button.GetHandle());
		CHECK(GetFocus() == Button.GetHandle());
		const auto Input = Access::InputGeneration(Button);
		const auto Native = Detail::TFormTestAccess::NativeWindowGeneration(Button);
		const auto Id = GetDlgCtrlID(Button.GetHandle());
		TAccessibleButtonMessages::TState Messages{ &Clicks, [&]
			{
				CHECK(Access::InputGeneration(Button) == Input && GetDlgCtrlID(Button.GetHandle()) == Id);
				CHECK(Detail::TFormTestAccess::NativeWindowGeneration(Button) == Native);
				CHECK(GetFocus() == Button.GetHandle() && GetActiveWindow() == Active);
			} };
		CHECK(SetWindowSubclass(Button.GetHandle(), TAccessibleButtonMessages::Hook, 418, reinterpret_cast<DWORD_PTR>(&Messages)));
		{
			TAccessibilityDiagnosticClient Client(Button.GetHandle(), &ButtonShutdown);
			Client.Phase(1);
			CHECK(Client.Code == S_OK);
			Client.Phase(4);
			CHECK(Client.Code == S_OK);
			Pump();
			CHECK(Calls == 1 && Clicks == 1 && Access::PendingCommands(Root) == 0);
			Pump();
			CHECK(Calls == 1 && Clicks == 1);
		}
		CHECK(RemoveWindowSubclass(Button.GetHandle(), TAccessibleButtonMessages::Hook, 418));
		CHECK(ButtonShutdown.Joined && ButtonShutdown.ComUninitialized);
		CHECK(GetCapture() == Capture && GetActiveWindow() == Active);
		std::printf("ACCESSIBILITY_VISIBLE_INVOKE native=%llu input=%llu source_id=%d after_com=1 bm_click_once=1 action_once=1 client_joined=1\n",
			static_cast<unsigned long long>(Native), static_cast<unsigned long long>(Input), Id);

		ComPtr<IRawElementProviderFragment> Host, First, Second;
		CHECK(ListRaw.As(&Host) == S_OK && Host->Navigate(NavigateDirection_FirstChild, &First) == S_OK && First);
		CHECK(First->Navigate(NavigateDirection_NextSibling, &Second) == S_OK && Second);
		const auto FirstRawId = AccessibleItemRuntime(*First.Get()), SecondRawId = AccessibleItemRuntime(*Second.Get());
		const auto Parts = Detail::TListBoxAccessibilityAccess::Parts(List);
		const auto SecondPart = Parts[1];
		for (auto* Provider : std::array<IRawElementProviderSimple*, 2>{ ButtonRaw.Get(), ListRaw.Get() })
		{
			VARIANT Focusable{};
			CHECK(Provider->GetPropertyValue(UIA_IsKeyboardFocusablePropertyId, &Focusable) == S_OK && Focusable.vt == VT_BOOL &&
				Focusable.boolVal == VARIANT_TRUE);
			VariantClear(&Focusable);
		}
		CHECK(Host->SetFocus() == S_OK && GetFocus() == Button.GetHandle());
		std::puts("ACCESSIBILITY_CAN_FOCUS_VISIBLE eligible=2 native_owner_noop=1");
		CHECK(First->SetFocus() == S_OK);
		Pump();
		CHECK(GetFocus() == List.GetHandle() && List.GetCurrentIndex() == 0 && Changes == 0);
		Detail::TFormAccess::Focus(Button, Button.GetHandle());
		{
			TAccessibilityDiagnosticClient Client(List.GetHandle(), &ListShutdown);
			Client.Phase(1);
			Client.Input = Items[1];
			Client.Phase(14);
			CHECK(Client.Code == S_OK);
			TAccessibleInputEvents Emitted(List.GetHandle());
			TAccessibilityEventClient Events(List.GetHandle(), true, &EventsShutdown);
			CHECK(Events.Code == S_OK);
			const auto CheckRuntime = [](const auto& Raw, const auto& ClientRuntime, const char* Phase)
			{
				CHECK(!Raw.empty() && Raw.front() == UiaAppendRuntimeId && ClientRuntime.size() >= Raw.size() - 1 &&
					std::equal(Raw.begin() + 1, Raw.end(), ClientRuntime.end() - static_cast<std::ptrdiff_t>(Raw.size() - 1)));
				std::printf("ACCESSIBILITY_INPUT_EXPECTED_RUNTIME phase=%s raw=", Phase);
				for (const auto N : Raw)
					std::printf("%ld,", N);
				std::printf(" client=");
				for (const auto N : ClientRuntime)
					std::printf("%d,", N);
				std::puts("");
			};
			Events.Selection();
			CHECK(Events.Code == S_OK && Events.SelectedIds.size() == 1);
			if (Events.SelectedIds.size() != 1)
				throw TScenarioFailure{};
			const auto FirstId = Events.SelectedIds.front();
			CheckRuntime(FirstRawId, FirstId, "host-focus");
			const auto Has = [](const auto& Values, EVENTID Id, const auto& Runtime)
			{
				return std::any_of(Values.begin(), Values.end(),
					[&](const auto& E)
					{
						return E.Kind == TAccessibleClientEvent::TKind::Automation && E.Id == Id && E.Code == S_OK &&
							std::ranges::equal(E.Runtime, Runtime);
					});
			};
			const auto GainBegin = Events.Events().size();
			Detail::TFormAccess::Focus(List, List.GetHandle());
			Events.Wait(
				[&](const auto& E)
				{
					return Has(E, UIA_AutomationFocusChangedEventId, FirstId);
				});
			Events.Trace("list-window-gain");
			const auto GainEvents = Events.Events();
			const auto GainCount = std::count_if(GainEvents.begin(), GainEvents.end(),
				[&](const auto& E)
				{
					return E.Kind == TAccessibleClientEvent::TKind::Automation && E.Id == UIA_AutomationFocusChangedEventId && E.Code == S_OK &&
						E.Runtime == FirstId;
				});
			std::printf(
				"ACCESSIBILITY_LIST_WINDOW_GAIN actual_client=%lld expected_dcl=1 actual_dcl=%u\n", static_cast<long long>(GainCount), Emitted.Focus);
			AccessibleFocusBoundary(Events, GainBegin, FirstId, "list-window-gain");
			CHECK(Emitted.Focus == 1 && Emitted.FocusPart == Parts[0] && Emitted.Selection == 0);
			const auto Focus = GetFocus();
			{
				const auto SecondId = Client.ItemRuntime;
				CheckRuntime(SecondRawId, SecondId, "item-focus");
				const auto MoveBegin = Events.Events().size();
				Client.FocusProvider(*Second.Get());
				CHECK(Client.Code == S_OK);
				if (Client.Code != S_OK)
					throw TScenarioFailure{};
				Pump();
				Events.Wait(
					[&](const auto& E)
					{
						return Has(E, UIA_AutomationFocusChangedEventId, SecondId) && Has(E, UIA_SelectionItem_ElementSelectedEventId, SecondId);
					});
				Events.Trace("list-member-move");
				AccessibleFocusBoundary(Events, MoveBegin, SecondId, "list-member-move");
				CHECK(List.GetCurrentIndex() == 1 && SendMessageW(List.GetHandle(), LB_GETCARETINDEX, 0, 0) == 1);
				CHECK(Changes == 1 && Emitted.Focus == 2 && Emitted.FocusPart == SecondPart && Emitted.Selection == 1);
				CHECK(GetFocus() == Focus && GetActiveWindow() == Active && GetCapture() == Capture);
				{
					ComPtr<IRawElementProviderFragmentRoot> FocusRoot;
					ComPtr<IRawElementProviderFragment> UiaFocus;
					ComPtr<IAccessible> LegacyRoot;
					CHECK(ListRaw.As(&FocusRoot) == S_OK && ListRaw.As(&LegacyRoot) == S_OK);
					VARIANT RootFocused{}, ItemFocused{}, LegacyFocus{};
					ComPtr<IRawElementProviderSimple> SecondRaw;
					CHECK(Second.As(&SecondRaw) == S_OK);
					CHECK(ListRaw->GetPropertyValue(UIA_HasKeyboardFocusPropertyId, &RootFocused) == S_OK && RootFocused.vt == VT_BOOL &&
						RootFocused.boolVal == VARIANT_TRUE);
					CHECK(SecondRaw->GetPropertyValue(UIA_HasKeyboardFocusPropertyId, &ItemFocused) == S_OK && ItemFocused.vt == VT_BOOL &&
						ItemFocused.boolVal == VARIANT_TRUE);
					CHECK(FocusRoot->GetFocus(&UiaFocus) == S_OK && UiaFocus == Second);
					CHECK(LegacyRoot->get_accFocus(&LegacyFocus) == S_OK && LegacyFocus.vt == VT_DISPATCH);
					ComPtr<IRawElementProviderFragment> LegacyMember;
					if (LegacyFocus.vt == VT_DISPATCH)
						CHECK(LegacyFocus.pdispVal->QueryInterface(IID_PPV_ARGS(&LegacyMember)) == S_OK);
					CHECK(LegacyMember == Second);
					VariantClear(&RootFocused);
					VariantClear(&ItemFocused);
					VariantClear(&LegacyFocus);
					CHECK(Emitted.Focus == 2 && Emitted.Selection == 1);
					std::puts("ACCESSIBILITY_DEEPEST_FOCUS both_focused=1 uia_msaa_agree=1 queries_quiet=1");
				}
				Client.FocusProvider(*Second.Get());
				CHECK(Client.Code == S_OK);
				Pump();
				CHECK(Changes == 1 && Emitted.Focus == 2 && Emitted.Selection == 1);
			}
			Events.Trace("host-first-focus");

			CHECK(First->SetFocus() == S_OK && Access::PendingCommands(Root) == 1);
			Detail::TFormAccess::Focus(Button, Button.GetHandle());
			Pump();
			CHECK(List.GetCurrentIndex() == 1 && Changes == 1 && Access::PendingCommands(Root) == 0);
			Detail::TFormAccess::Focus(List, List.GetHandle());
			CHECK(First->SetFocus() == S_OK);
			Detail::TFormAccess::Focus(Button, Button.GetHandle());
			Detail::TFormAccess::Focus(List, List.GetHandle());
			Pump();
			CHECK(List.GetCurrentIndex() == 1 && Changes == 1);

			CHECK(First->SetFocus() == S_OK);
			const auto Modal = Detail::TFormAccess::BeginNativeDialog(Root);
			CHECK(First->SetFocus() == UIA_E_INVALIDOPERATION);
			Detail::TFormAccess::EndNativeDialog(Modal);
			Pump();
			CHECK(List.GetCurrentIndex() == 1 && Changes == 1);
			Root.SetEnabled(false);
			CHECK(First->SetFocus() == UIA_E_INVALIDOPERATION && Access::PendingCommands(Root) == 0);
			Root.SetEnabled(true);
			SetActiveWindow(Root.GetHandle());
			Detail::TFormAccess::Focus(List, List.GetHandle());
			List.SetEnabled(false);
			CHECK(First->SetFocus() == UIA_E_ELEMENTNOTENABLED);
			List.SetEnabled(true);
			Detail::TFormAccess::Focus(List, List.GetHandle());
			CHECK(First->SetFocus() == S_OK);
			List.SetSelectedIndex(0);
			List.SetSelectedIndex(1);
			Pump();
			CHECK(List.GetCurrentIndex() == 1 && Changes == 1);
			CHECK(First->SetFocus() == S_OK);
			List.SetItems({});
			Pump();
			CHECK(!List.GetCurrentIndex() && Changes == 1 && First->SetFocus() == UIA_E_ELEMENTNOTAVAILABLE);
			CHECK(Access::PendingCommands(Root) == 0);
			std::puts(
				"ACCESSIBILITY_HOST_FIRST_FOCUS real_client=1 host_event_first=1 internal_current=1 selection_coupled=1 exact_events=1 noop_quiet=1 native_focus_unchanged=1 focus_loss_drop=1 focus_aba_drop=1 modal_aba_drop=1 meaning_aba_drop=1 removed_part_drop=1");
		}
		CHECK(ListShutdown.Joined && ListShutdown.ComUninitialized);
		CHECK(EventsShutdown.Joined && EventsShutdown.ComUninitialized);
		AccessibilityListFocusBoundary(Panel, Button);
		AccessibilityTreeFocus(Panel, Button);
		AccessibilityChildWindowScope(Panel, Button);
		AccessibilityListViewInput(Panel, Button);
		AccessibilityPropertyGridInput(Panel, Button);
		AccessibilityComboFocus(Panel, Button);
		AccessibilityPagesFocus(Panel, Button);
		AccessibilityTreeCollapsedScroll(Panel, Button);
		ComPtr<IAccessible> Legacy;
		CHECK(ButtonRaw.As(&Legacy) == S_OK);
		VARIANT Self{};
		Self.vt = VT_I4;
		Self.lVal = CHILDID_SELF;
		Detail::TFormAccess::Focus(List, List.GetHandle());
		CHECK(Legacy->accSelect(SELFLAG_TAKEFOCUS, Self) == S_OK && GetFocus() == List.GetHandle());
		Pump();
		CHECK(GetFocus() == Button.GetHandle() && Access::PendingCommands(Root) == 0);
		CHECK(GetFocus() == Button.GetHandle() && GetActiveWindow() == Active && GetCapture() == Capture);
		Detail::TFormAccess::Focus(OriginalFocus, OriginalFocus.GetHandle());
	}
	Button.SetAction({});
	Root.SetActionList({});
	Root.Erase(Panel);
	Pump();
	Access::Drain();
	VARIANT Value{};
	CHECK(ButtonRaw->GetPropertyValue(UIA_NamePropertyId, &Value) == UIA_E_ELEMENTNOTAVAILABLE && Value.vt == VT_EMPTY);
	CHECK(ListRaw->GetPropertyValue(UIA_NamePropertyId, &Value) == UIA_E_ELEMENTNOTAVAILABLE && Value.vt == VT_EMPTY);
	CHECK(!WeakPanel && !WeakButton && !WeakList && !WeakActions && Access::PendingCommands(Root) == 0);
	CHECK(Root.GetControlCount() == OriginalOrder.size());
	for (std::size_t I = 0; I < OriginalOrder.size(); ++I)
		CHECK(&Root.GetControl(I) == OriginalOrder[I].Get());
	CHECK(GetFocus() == OriginalFocus.GetHandle() && GetActiveWindow() == Active && GetCapture() == Capture);
	CHECK(!Root.GetActionList() && !App.GetLastException() && !App.GetLastDeferredFailure());
	std::puts(
		"ACCESSIBILITY_INPUT_CLEANUP original_order=4 focus_active_exact=1 retired_semantics=1 pending_commands=0 clients_joined=3 com_uninitialized=3");
}
