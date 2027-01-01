struct TAccessiblePassiveFixtureTag
{
};

struct TAccessibleMnemonicFixtureTag
{
};

class TMnemonicCreationTabStop final : public TCustomControl
{
public:
	explicit TMnemonicCreationTabStop(TConstructionKey Key)
		: TCustomControl(Key)
	{
	}
};

struct TMnemonicKeyEvents
{
	using Access = Detail::TNativeAccessibilityTestAccess;
	inline static TMnemonicKeyEvents* Current = nullptr;
	Access::TObserver Previous = nullptr;
	std::array<std::pair<HWND, unsigned>, 16> Targets{};

	TMnemonicKeyEvents()
	{
		Current = this;
		Previous = Access::Observe(Observe);
	}

	~TMnemonicKeyEvents()
	{
		Access::Observe(Previous);
		Current = nullptr;
	}

	unsigned Count(TWinControl& C) const
	{
		for (const auto& [Window, Count] : Targets)
			if (Window == C.GetHandle())
				return Count;
		return 0;
	}

	static void Observe(const Access::TObservation& O) noexcept
	{
		auto& State = *Current;
		if (std::string_view(O.Event) == "property-raise" && O.Result == UIA_AccessKeyPropertyId && O.Part == 0)
		{
			for (auto& [Window, Count] : State.Targets)
				if (!Window || Window == O.Window)
				{
					Window = O.Window;
					++Count;
					break;
				}
		}
		if (State.Previous)
			State.Previous(O);
	}
};

void AccessibilityMnemonicTargets()
{
	using A = Detail::TAccessibilityAccess;
	using Access = Detail::TNativeAccessibilityTestAccess;
	TNativeFixtureLease<TAccessibleMnemonicFixtureTag> Fixture;
	auto& Root = *Fixture.Host();
	auto& First = Root.Create<TLabel>();
	First.Parent = &Root;
	First.Caption = L"&Name";
	auto& Edit = Root.Create<TTextEdit>();
	Edit.Parent = &Root;
	auto& Second = Root.Create<TLabel>();
	Second.Parent = &Root;
	Second.Caption = L"&List";
	auto& List = Root.Create<TListBox>();
	List.Parent = &Root;
	List.SetItems(std::array<std::wstring_view, 1>{ L"Item" }, 0);
	auto& Third = Root.Create<TLabel>();
	Third.Parent = &Root;
	Third.Caption = L"&Label";
	auto& Button = Root.Create<TButton>();
	Button.Parent = &Root;
	Button.Caption = L"&Push";
	const auto Order = [&](bool Swap)
	{
		Detail::TAccessiblePublicationBatch Batch(Root.GetContext());
		(Swap ? static_cast<TWinControl&>(List) : static_cast<TWinControl&>(Edit)).TabOrder = 1;
		(Swap ? static_cast<TWinControl&>(Edit) : static_cast<TWinControl&>(List)).TabOrder = 3;
		Root.ReorderControls(std::array{ TComponentRef<TControl>(Button), TComponentRef<TControl>(Third),
			TComponentRef<TControl>(Swap ? static_cast<TControl&>(Edit) : static_cast<TControl&>(List)), TComponentRef<TControl>(Second),
			TComponentRef<TControl>(Swap ? static_cast<TControl&>(List) : static_cast<TControl&>(Edit)), TComponentRef<TControl>(First) });
	};
	Order(false);
	RealizeHost(Root, TDesktopPolicy::Hidden);
	CHECK(Detail::TFormMnemonicAccess::Target(First).Get() == &Edit);
	CHECK(Detail::TFormMnemonicAccess::Target(Second).Get() == &List);
	std::array<Microsoft::WRL::ComPtr<IAccessible>, 3> Exposed;
	const std::array<TWinControl*, 3> Targets{ &Edit, &List, &Button };
	for (std::size_t I = 0; I < Targets.size(); ++I)
	{
		const auto Code = Detail::TNativeAccessibilityTestAccess::ClientObject(*Targets[I], IID_PPV_ARGS(&Exposed[I]));
		CHECK(Code == S_OK && Exposed[I]);
		if (Code != S_OK || !Exposed[I])
			throw TScenarioFailure{};
	}
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> EditRaw, ListRaw, ButtonRaw;
	CHECK(Access::Owned(Edit, IID_PPV_ARGS(&EditRaw)) == S_OK);
	CHECK(Access::Owned(List, IID_PPV_ARGS(&ListRaw)) == S_OK);
	CHECK(Access::Owned(Button, IID_PPV_ARGS(&ButtonRaw)) == S_OK);
	if (!EditRaw || !ListRaw || !ButtonRaw)
		throw TScenarioFailure{};
	TMnemonicKeyEvents Events;
	const auto Key = [&](TWinControl& C)
	{
		return A::Create(C)->Read(0).AccessKey;
	};

	struct TKeyState
	{
		std::wstring Key;
		unsigned Events;
		HWND Destination;
		bool NativeVisible, Visible;
	};

	const auto KeyState = [&](TWinControl& Label, TWinControl& Target)
	{
		const auto Destination = Detail::TFormMnemonicAccess::Target(Label);
		return TKeyState{ Key(Target), Events.Count(Target), Destination ? Destination.Get()->GetHandle() : nullptr,
			(GetWindowLongPtrW(Label.GetHandle(), GWL_STYLE) & WS_VISIBLE) != 0, Label.GetVisible() };
	};
	const auto KeyChange = [&](TWinControl& Label, TWinControl& Target, std::wstring_view Expected, const TKeyState& Before)
	{
		const auto After = KeyState(Label, Target);
		if (After.Key != Expected || After.Events != Before.Events + 1)
			std::fprintf(stderr,
				"ACCESSIBILITY_MNEMONIC_KEY_MISMATCH label=%p target=%p expected=%ls before=%ls after=%ls events_before=%u events_after=%u destination_before=%p destination_after=%p native_visible=%d/%d dcl_visible=%d/%d\n",
				Label.GetHandle(), Target.GetHandle(), std::wstring(Expected).c_str(), Before.Key.c_str(), After.Key.c_str(), Before.Events,
				After.Events, Before.Destination, After.Destination, Before.NativeVisible, After.NativeVisible, Before.Visible, After.Visible);
		CHECK(After.Key == Expected && After.Events == Before.Events + 1);
	};
	CHECK(Key(Edit) == L"Alt+N" && Key(List) == L"Alt+L" && Key(Button) == L"Alt+P");
	const auto Items = A::Peer(List)->Children(0);
	CHECK(Items.size() == 1);
	CHECK(A::Peer(List)->Read(Items.front().Part).AccessKey.empty());
	CHECK(A::Create(First)->Read(0).AccessKey == L"Alt+N");
	auto Changes = Access::PropertyChanges(Edit);
	First.Caption = L"&Changed";
	CHECK(Key(Edit) == L"Alt+C" && Access::PropertyChanges(Edit) == Changes + 1);
	const auto EditChanges = Access::PropertyChanges(Edit), ListChanges = Access::PropertyChanges(List);
	Order(true);
	CHECK(Detail::TFormMnemonicAccess::Target(First).Get() == &List);
	CHECK(Key(List) == L"Alt+C" && Key(Edit) == L"Alt+L");
	CHECK(Access::PropertyChanges(Edit) == EditChanges + 1 && Access::PropertyChanges(List) == ListChanges + 1);
	Changes = Access::PropertyChanges(Button);
	Third.Caption = L"&Other";
	CHECK(Key(Button) == L"Alt+P" && Access::PropertyChanges(Button) == Changes);
	CHECK(A::Create(Third)->Read(0).AccessKey == L"Alt+O");
	auto Before = KeyState(Second, Edit);
	Second.Visible = false;
	KeyChange(Second, Edit, L"", Before);
	Before = KeyState(Second, Edit);
	Second.Visible = true;
	KeyChange(Second, Edit, L"Alt+L", Before);
	Before = KeyState(First, List);
	First.Enabled = false;
	KeyChange(First, List, L"", Before);
	Before = KeyState(First, List);
	First.Enabled = true;
	KeyChange(First, List, L"Alt+C", Before);
	Before = KeyState(First, List);
	List.Enabled = false;
	KeyChange(First, List, L"", Before);
	Before = KeyState(First, List);
	List.Enabled = true;
	KeyChange(First, List, L"Alt+C", Before);
	auto ListKeys = Events.Count(List), EditKeys = Events.Count(Edit);
	First.Enabled = true;
	Second.Visible = true;
	List.Enabled = true;
	First.Caption = First.GetCaption();
	Order(true);
	CHECK(Events.Count(List) == ListKeys && Events.Count(Edit) == EditKeys);
	Before = KeyState(Second, Edit);
	Second.ReleaseHandle();
	KeyChange(Second, Edit, L"", Before);
	Before = KeyState(Second, Edit);
	Second.Realize();
	KeyChange(Second, Edit, L"Alt+L", Before);
	EditKeys = Events.Count(Edit);
	Second.RecreateHandle();
	CHECK(Key(Edit) == L"Alt+L" && Events.Count(Edit) == EditKeys);
	auto& Candidate = Root.Create<TMnemonicCreationTabStop>();
	Candidate.Parent = &Root;
	Candidate.Realize();
	Root.ReorderControls(std::array{ TComponentRef<TControl>(Button), TComponentRef<TControl>(Third), TComponentRef<TControl>(Edit),
		TComponentRef<TControl>(Candidate), TComponentRef<TControl>(Second), TComponentRef<TControl>(List), TComponentRef<TControl>(First) });
	CHECK(Detail::TFormMnemonicAccess::Target(Second).Get() == &Edit);
	Candidate.TabOrder = Second.TabOrder + 1;
	Before = KeyState(Second, Edit);
	Candidate.TabStop = true;
	CHECK(Detail::TFormMnemonicAccess::Target(Second).Get() == &Candidate);
	KeyChange(Second, Edit, L"", Before);
	Before = KeyState(Second, Edit);
	Candidate.TabStop = false;
	CHECK(Detail::TFormMnemonicAccess::Target(Second).Get() == &Edit);
	KeyChange(Second, Edit, L"Alt+L", Before);
	Root.Erase(Candidate);
	const auto PropertyRecreation = [&](TWinControl& Target, const auto& Direct, const auto& Prepared)
	{
		Target.Parent = &Root;
		Target.Realize();
		Target.TabOrder = Second.TabOrder + 1;
		Root.ReorderControls(std::array{ TComponentRef<TControl>(Button), TComponentRef<TControl>(Third), TComponentRef<TControl>(Edit),
			TComponentRef<TControl>(Target), TComponentRef<TControl>(Second), TComponentRef<TControl>(List), TComponentRef<TControl>(First) });
		CHECK(Detail::TFormMnemonicAccess::Target(Second).Get() == &Target && Key(Edit).empty());
		const auto PreviousEvents = Events.Count(Edit);
		Direct();
		CHECK(Detail::TFormMnemonicAccess::Target(Second).Get() == &Target && Key(Edit).empty() && Events.Count(Edit) == PreviousEvents);
		Prepared();
		CHECK(Detail::TFormMnemonicAccess::Target(Second).Get() == &Target && Key(Edit).empty() && Events.Count(Edit) == PreviousEvents);
		Root.Erase(Target);
	};
	auto& StyledEdit = Root.Create<TTextEdit>();
	PropertyRecreation(
		StyledEdit,
		[&]
		{
			StyledEdit.SetReadOnly(true);
		},
		[&]
		{
			auto Write = TTextEdit::StaticClass().PrepareEdit(StyledEdit, std::array{ TPropertyAssignment{ "ReadOnly", false } });
			Write.Apply();
		});
	auto& StyledCombo = Root.Create<TComboBox>();
	PropertyRecreation(
		StyledCombo,
		[&]
		{
			StyledCombo.SetStyle(TComboBoxStyle::DropDown);
		},
		[&]
		{
			auto Write = TComboBox::StaticClass().PrepareEdit(StyledCombo, std::array{ TPropertyAssignment{ "Style", std::int64_t{ 0 } } });
			Write.Apply();
		});
	auto& Nested = Root.Create<TPanel>();
	Nested.Parent = &Root;
	Nested.Realize();
	auto BeforeList = KeyState(First, List), BeforeEdit = KeyState(Second, Edit);
	Second.Parent = &Nested;
	KeyChange(First, List, L"Alt+L", BeforeList);
	KeyChange(Second, Edit, L"", BeforeEdit);
	Second.Parent = &Root;
	BeforeList = KeyState(First, List);
	BeforeEdit = KeyState(Second, Edit);
	Second.TabOrder = 2;
	Root.ReorderControls(std::array{ TComponentRef<TControl>(Nested), TComponentRef<TControl>(Button), TComponentRef<TControl>(Third),
		TComponentRef<TControl>(Edit), TComponentRef<TControl>(Second), TComponentRef<TControl>(List), TComponentRef<TControl>(First) });
	KeyChange(First, List, L"Alt+C", BeforeList);
	KeyChange(Second, Edit, L"Alt+L", BeforeEdit);
	First.Parent = &Nested;
	List.Parent = &Nested;
	VARIANT Retired;
	VariantInit(&Retired);
	CHECK(ListRaw->GetPropertyValue(UIA_NamePropertyId, &Retired) == UIA_E_ELEMENTNOTAVAILABLE);
	VariantClear(&Retired);
	Microsoft::WRL::ComPtr<IAccessible> NewList;
	const auto Rediscovered = Detail::TNativeAccessibilityTestAccess::ClientObject(List, IID_PPV_ARGS(&NewList));
	CHECK(Rediscovered == S_OK && NewList);
	if (Rediscovered != S_OK || !NewList)
		throw TScenarioFailure{};
	Nested.ReorderControls(std::array{ TComponentRef<TControl>(List), TComponentRef<TControl>(First) });
	CHECK(Detail::TFormMnemonicAccess::Target(First).Get() == &List && Key(List) == L"Alt+C");
	Before = KeyState(First, List);
	Nested.Visible = false;
	KeyChange(First, List, L"", Before);
	CHECK(!Detail::TFormMnemonicAccess::Target(First) && Key(List).empty());
	Before = KeyState(First, List);
	Nested.Visible = true;
	KeyChange(First, List, L"Alt+C", Before);
	Before = KeyState(First, List);
	Nested.Enabled = false;
	KeyChange(First, List, L"", Before);
	CHECK(!Detail::TFormMnemonicAccess::Target(First) && Key(List).empty());
	Before = KeyState(First, List);
	Nested.Enabled = true;
	KeyChange(First, List, L"Alt+C", Before);
	CHECK(Detail::TFormMnemonicAccess::Target(First).Get() == &List && Key(List) == L"Alt+C");
	ListKeys = Events.Count(List);
	Nested.Enabled = true;
	Nested.Visible = true;
	CHECK(Events.Count(List) == ListKeys);
	// The last label wraps through the root sequence, including nested containers.
	auto& Last = Root.Create<TLabel>();
	Last.Parent = &Root;
	Last.Caption = L"&Wrap";
	Last.Realize();
	Nested.TabOrder = 0;
	Root.ReorderControls(std::array{ TComponentRef<TControl>(Last), TComponentRef<TControl>(Button), TComponentRef<TControl>(Third),
		TComponentRef<TControl>(Edit), TComponentRef<TControl>(Second), TComponentRef<TControl>(Nested) });
	CHECK(Detail::TFormMnemonicAccess::Target(Last).Get() == &List && Key(List) == L"Alt+C");
	First.Enabled = false;
	CHECK(Key(List) == L"Alt+W");
	First.Enabled = true;
	List.Enabled = false;
	Edit.Enabled = false;
	Button.Enabled = false;
	CHECK(!Detail::TFormMnemonicAccess::Target(First));
	List.Enabled = true;
	Edit.Enabled = true;
	Button.Enabled = true;
	auto& Pages = Root.Create<TPageControl>();
	Pages.Parent = &Root;
	Pages.SetGeometry(TChildGeometry{ { 0, 0 }, 300, 200 });
	auto& PageA = Pages.AddPage(L"First");
	auto& PageB = Pages.AddPage(L"Second");
	auto& PageLabelA = Root.Create<TLabel>();
	PageLabelA.Parent = &PageA;
	PageLabelA.Caption = L"&Alpha";
	auto& PageEditA = Root.Create<TTextEdit>();
	PageEditA.Parent = &PageA;
	auto& PageLabelB = Root.Create<TLabel>();
	PageLabelB.Parent = &PageB;
	PageLabelB.Caption = L"&Beta";
	auto& PageEditB = Root.Create<TTextEdit>();
	PageEditB.Parent = &PageB;
	PageA.ReorderControls(std::array{ TComponentRef<TControl>(PageEditA), TComponentRef<TControl>(PageLabelA) });
	PageB.ReorderControls(std::array{ TComponentRef<TControl>(PageEditB), TComponentRef<TControl>(PageLabelB) });
	Pages.Realize();
	Pages.SetActivePage(TComponentRef<TTabSheet>(PageA));
	CHECK(Detail::TFormMnemonicAccess::Target(PageLabelA).Get() == &PageEditA && !Detail::TFormMnemonicAccess::Target(PageLabelB));
	CHECK(Key(PageEditA) == L"Alt+A" && Key(PageEditB).empty());
	Pages.SetActivePage(TComponentRef<TTabSheet>(PageB));
	CHECK(Detail::TFormMnemonicAccess::Target(PageLabelB).Get() == &PageEditB && !Detail::TFormMnemonicAccess::Target(PageLabelA));
	CHECK(Key(PageEditB) == L"Alt+B" && Key(PageEditA).empty());
	CHECK(!Fixture.App().GetLastException());
	std::puts("ACCESSIBILITY_MNEMONIC_LIFECYCLE visibility=1 enabled=1 caption=1 reorder=1 reparent=1 noop_quiet=1 nested_wrap=1 inactive_pages=1");
	std::puts("ACCESSIBILITY_MNEMONIC_RECREATION release=1 realize=1 unchanged_quiet=1 creation_tabstop=1 surviving_target_once=1");
	std::puts("ACCESSIBILITY_MNEMONIC_PROPERTY_RECREATION text_direct=1 combo_direct=1 prepared=1 intermediate_events=0");
	std::puts("ACCESSIBILITY_LABEL_KEYS edit=1 list=1 dcl_tab_order=1 caption_event=1 order_events=1 own_key_wins=1 label_keeps_key=1");
}

void AccessibilityPassivePeers()
{
	using A = Detail::TAccessibilityAccess;
	TNativeFixtureLease<TAccessiblePassiveFixtureTag> Fixture;
	auto& Root = *Fixture.Host();
	auto& Panel = Root.Create<TPanel>();
	Panel.SetParent(&Root);
	auto& Label = Root.Create<TLabel>();
	Label.SetParent(&Panel);
	Panel.SetGeometry(TChildGeometry{ { -5, 5 }, 100, 80 });
	Label.SetGeometry(TChildGeometry{ { 7, 9 }, 60, 20 });
	Root.SetCaption(L"&Form && caption&");
	Panel.SetCaption(L"Panel &name");
	Label.SetCaption(L"A&&B &C");
	CHECK(!A::Peer(Root) && !A::Peer(Panel) && !A::Peer(Label));
	auto RootPeer = A::Create(Root);
	auto PanelPeer = A::Create(Panel);
	auto LabelPeer = A::Create(Label);
	CHECK(!Root.HandleAllocated() && !Panel.HandleAllocated() && !Label.HandleAllocated());
	CHECK(RootPeer->Read(0).Role == TAccessibleRole::Window && RootPeer->Read(0).Name == L"Form & caption");
	CHECK(PanelPeer->Read(0).Role == TAccessibleRole::Pane && PanelPeer->Read(0).Name == L"Panel name");
	CHECK(LabelPeer->Read(0).Role == TAccessibleRole::Text && LabelPeer->Read(0).Name == L"A&B C");
	CHECK(RootPeer->Read(0).AccessKey.empty() && PanelPeer->Read(0).AccessKey.empty());
	CHECK(LabelPeer->Read(0).AccessKey == L"Alt+C");
	CHECK(!RootPeer->Read(0).Visible && RootPeer->Read(0).Offscreen && RootPeer->Children(0).empty());
	CHECK(Detail::AccessibleCaption(L"&One && two&") == L"One & two");
	CHECK(Detail::AccessibleCaption(L"&Open\tCtrl+O", true) == L"Open");
	CHECK(Detail::AccessibleCaption(L"Text\tvalue") == L"Text\tvalue");
	CHECK(Detail::AccessibleCaption(L"&&&First &Second") == L"&First Second");
	Label.SetAccessibleName(TExplicitAccessibleText{ L"&explicit" });
	Label.SetAccessibleDescription(TExplicitAccessibleText{ L"description" });
	Label.SetAccessibleRole(TAccessibleRole::Table);
	const auto Resolved = A::Resolve(Label, 0, LabelPeer->Read(0));
	CHECK(Resolved.Name == L"&explicit" && Resolved.Description == L"description" && Resolved.Role == TAccessibleRole::Table);
	CHECK(Resolved.Patterns.Contains(TAccessiblePattern::Legacy) && !Resolved.Patterns.Contains(TAccessiblePattern::Grid));
	CHECK(LabelPeer->Read(0).Role == TAccessibleRole::Text && LabelPeer->Read(0).Name == L"A&B C");
	RealizeHost(Root, TDesktopPolicy::Hidden);
	const auto* PublishedRoot = A::Peer(Root);
	const auto* PublishedPanel = A::Peer(Panel);
	const auto* PublishedLabel = A::Peer(Label);

	const auto Focus = GetFocus(), Active = GetActiveWindow(), Capture = GetCapture();
	const auto R = RootPeer->Read(0), P = PanelPeer->Read(0), L = LabelPeer->Read(0);
	CHECK(!R.Visible && !P.Visible && !L.Visible && R.Offscreen && P.Offscreen && L.Offscreen);
	RECT RootBounds{}, PanelBounds{}, LabelBounds{};
	CHECK(GetWindowRect(Root.GetHandle(), &RootBounds) && GetWindowRect(Panel.GetHandle(), &PanelBounds) &&
		GetWindowRect(Label.GetHandle(), &LabelBounds));
	CHECK(R.Bounds.X == RootBounds.left && R.Bounds.Y == RootBounds.top && R.Bounds.Width == RootBounds.right - RootBounds.left &&
		R.Bounds.Height == RootBounds.bottom - RootBounds.top);
	POINT Client{};
	CHECK(ClientToScreen(Root.GetHandle(), &Client));
	CHECK(P.Bounds.X == Client.x && P.Bounds.Width == PanelBounds.right - Client.x && P.Bounds.Y == PanelBounds.top);
	CHECK(L.Bounds.X == LabelBounds.left && L.Bounds.Y == LabelBounds.top && L.Bounds.Width == LabelBounds.right - LabelBounds.left);
	const auto RootChildren = RootPeer->Children(0), PanelChildren = PanelPeer->Children(0);
	CHECK(RootChildren.size() == 1 && RootChildren[0].Owner.Get() == &Panel);
	CHECK(PanelChildren.size() == 1 && PanelChildren[0].Owner.Get() == &Label);
	CHECK(LabelPeer->Parent(0)->Owner.Get() == &Panel && Label.GetOwner() == &Root);
	CHECK(!RootPeer->Parent(0) && LabelPeer->Children(0).empty() && LabelPeer->Selection(0).empty());
	Panel.SetEnabled(false);
	CHECK(!Label.GetEnabled() && Label.GetLocalEnabled() && !LabelPeer->Read(0).Enabled);
	Panel.SetEnabled(true);
	CHECK(Label.GetEnabled() && LabelPeer->Read(0).Enabled);
	CHECK(Throws<std::out_of_range>(
		[&]
		{
			LabelPeer->Read(1);
		}));
	CHECK(Throws<std::logic_error>(
		[&]
		{
			LabelPeer->Execute({ 0, TAccessibleOperation::Invoke, {} });
		}));
	CHECK(GetFocus() == Focus && GetActiveWindow() == Active && GetCapture() == Capture);
	CHECK(
		A::Peer(Root) == PublishedRoot && A::Peer(Panel) == PublishedPanel && A::Peer(Label) == PublishedLabel && !Fixture.App().GetLastException());
	std::puts(
		"ACCESSIBILITY_PASSIVE_CPP_PEERS roles=3 mnemonic_names=1 explicit_verbatim=1 patterns_unchanged=1 physical_clipping=1 visual_parent=1 ancestor_disabled=1 hidden=1 queries_quiet=1 peer_membership_unchanged=1");
}
