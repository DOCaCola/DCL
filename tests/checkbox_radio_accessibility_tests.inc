void CheckBoxRadioAccessibility()
{
	using Microsoft::WRL::ComPtr;
	using A = Detail::TNativeAccessibilityTestAccess;

	struct TCheckAccessibleTag
	{
	};

	TNativeFixtureLease<TCheckAccessibleTag> F;
	auto& Root = *F.Host();
	auto& Check = Root.Create<TCheckBox>();
	Check.Parent = &Root;
	Check.Caption = L"&Check";
	Check.SetAllowGrayed(true);
	auto& Frame = Root.Create<TGroupBox>();
	Frame.Parent = &Root;
	auto& First = Root.Create<TRadioButton>();
	First.Parent = &Frame;
	First.Caption = L"&First";
	auto& Second = Root.Create<TRadioButton>();
	Second.Parent = &Frame;
	Second.Caption = L"&Second";
	auto& Group = Root.Create<TRadioGroup>();
	Group.Parent = &Root;
	Group.SetItems(std::array<std::wstring_view, 2>{ L"&One", L"&Two" });
	unsigned Changes = 0, Clicks = 0, Selections = 0, GroupClicks = 0;
	Check.GetOnChange().BindRuntime(Root,
		[&](TComponent&)
		{
			++Changes;
			CHECK(!A::ComDepth());
		});
	Check.GetOnClick().BindRuntime(Root,
		[&](TComponent&)
		{
			++Clicks;
			CHECK(!A::ComDepth());
		});
	Group.GetOnSelectionChange().BindRuntime(Root,
		[&](TComponent&)
		{
			++Selections;
			CHECK(!A::ComDepth());
		});
	Group.GetOnClick().BindRuntime(Root,
		[&](TComponent&)
		{
			++GroupClicks;
		});
	RealizeHost(Root, TDesktopPolicy::Hidden);
	auto C = NativeAccessibleRaw(Check), P = NativeAccessibleRaw(Frame), R = NativeAccessibleRaw(First), Q = NativeAccessibleRaw(Second),
		 G = NativeAccessibleRaw(Group);
	ToolbarInteger(*C.Get(), UIA_ControlTypePropertyId, UIA_CheckBoxControlTypeId);
	ToolbarText(*C.Get(), UIA_AccessKeyPropertyId, L"Alt+C");
	auto Toggle = NativeAccessiblePattern<IToggleProvider>(*C.Get(), UIA_TogglePatternId);
	ToggleState Value = ToggleState_Off;
	const std::array<PROPERTYID, 1> Properties{ UIA_ToggleToggleStatePropertyId };
	TAccessibilityEventClient CheckClient(Check.GetHandle(), false, nullptr, {}, Properties);
	CHECK(CheckClient.Code == S_OK);
	TToolbarToggleOperands Operands(Check.GetHandle());
	TAccessiblePublicationTrace Trace(Check.GetHandle(), nullptr, TAccessiblePublicationTrace::Automation);
	const auto ObservePhase = [&](const char* Phase)
	{
		const auto Events = CheckClient.Events();
		const auto Matching = std::count_if(Events.begin(), Events.end(),
			[&](const auto& E)
			{
				return E.Id == UIA_ToggleToggleStatePropertyId && E.Runtime == CheckClient.RootRuntime;
			});
		std::printf("CHECKED_TOGGLE_PHASE phase=%s attempts=%zu raised=%zu client=%zu", Phase, Operands.Count, Operands.Raised,
			static_cast<std::size_t>(Matching));
		std::fputc(10, stdout);
	};
	ObservePhase("registered");
	CHECK(Operands.Count == 0 && Operands.Raised == 0);
	CHECK(Toggle->Toggle() == S_OK && Changes == 0 && Clicks == 0 && !Check.GetChecked());
	DrainAccessibleSourceCommands();
	CHECK(Check.GetState() == TCheckBoxState::Grayed && Changes == 1 && Clicks == 1 && Toggle->get_ToggleState(&Value) == S_OK &&
		Value == ToggleState_Indeterminate);
	ObservePhase("grayed");
	CHECK(Operands.Count == 1 && Operands.Raised == 1);
	CHECK(Toggle->Toggle() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Check.GetChecked() && Changes == 2 && Clicks == 2);
	ObservePhase("on");
	CHECK(Operands.Count == 2 && Operands.Raised == 2);
	CHECK(Toggle->Toggle() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(!Check.GetChecked() && Changes == 3 && Clicks == 3);
	ObservePhase("off");
	CHECK(Operands.Count == 3 && Operands.Raised == 3);
	Check.SetAutoCheck(false);
	CHECK(Toggle->Toggle() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(!Check.GetChecked() && Changes == 3 && Clicks == 4);
	ObservePhase("autocheck-false");
	CHECK(Operands.Count == 3 && Operands.Raised == 3);
	Check.SetAutoCheck(true);
	CHECK(Toggle->Toggle() == S_OK);
	Check.SetEnabled(false);
	Check.SetEnabled(true);
	DrainAccessibleSourceCommands();
	CHECK(Changes == 3 && Clicks == 4);
	ObservePhase("canceled");
	CHECK(Operands.Count == 3 && Operands.Raised == 3);
	Check.Enabled = false;
	CHECK(Toggle->Toggle() == UIA_E_ELEMENTNOTENABLED);
	Check.Enabled = true;
	ObservePhase("disabled-admission");
	CHECK(Operands.Count == 3 && Operands.Raised == 3);
	auto Policy = NativeAccessiblePattern<ISelectionProvider>(*P.Get(), UIA_SelectionPatternId);
	BOOL Multiple = TRUE, Required = TRUE;
	CHECK(Policy->get_CanSelectMultiple(&Multiple) == S_OK && !Multiple && Policy->get_IsSelectionRequired(&Required) == S_OK && !Required);
	auto Select = NativeAccessiblePattern<ISelectionItemProvider>(*R.Get(), UIA_SelectionItemPatternId),
		 Other = NativeAccessiblePattern<ISelectionItemProvider>(*Q.Get(), UIA_SelectionItemPatternId);
	CHECK(Select->Select() == S_OK && !First.GetChecked());
	DrainAccessibleSourceCommands();
	CHECK(First.GetChecked() && !Second.GetChecked());
	CHECK(Other->AddToSelection() == UIA_E_INVALIDOPERATION);
	CHECK(Other->Select() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(!First.GetChecked() && Second.GetChecked());
	CHECK(Other->RemoveFromSelection() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(!First.GetChecked() && !Second.GetChecked());
	ComPtr<IRawElementProviderSimple> Container;
	CHECK(Other->get_SelectionContainer(&Container) == S_OK && Container);
	ComPtr<IUnknown> ParentIdentity, ContainerIdentity;
	CHECK(P.As(&ParentIdentity) == S_OK && Container.As(&ContainerIdentity) == S_OK && ParentIdentity.Get() == ContainerIdentity.Get());
	auto& Actions = Root.Create<TActionList>();
	Root.SetActionList(TComponentRef<TActionList>(Actions));
	auto& Bound = Actions.Add();
	Second.SetLocalChecked(true);
	Second.SetAction(TComponentRef<TAction>(Bound));
	CHECK(!First.GetChecked() && !Second.GetChecked() && Second.GetLocalChecked() && !Bound.GetChecked());
	unsigned BoundUpdates = 0, BoundExecutions = 0;
	Bound.GetOnUpdate().BindRuntime(Root,
		[&](TComponent&)
		{
			++BoundUpdates;
		});
	Bound.GetOnExecute().BindRuntime(Root,
		[&](TComponent&)
		{
			++BoundExecutions;
		});
	CHECK(Select->Select() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(
		First.GetChecked() && !Second.GetChecked() && !Second.GetLocalChecked() && !Bound.GetChecked() && BoundUpdates == 0 && BoundExecutions == 0);
	CHECK(NativeSendMessage(First.GetHandle(), BM_GETCHECK, 0, 0) == BST_CHECKED &&
		NativeSendMessage(Second.GetHandle(), BM_GETCHECK, 0, 0) == BST_UNCHECKED);
	CHECK(Select->RemoveFromSelection() == S_OK);
	DrainAccessibleSourceCommands();
	Bound.SetChecked(true);
	CHECK(Select->Select() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(!First.GetChecked() && Second.GetChecked() && Bound.GetChecked());
	Bound.SetChecked(false);
	Second.SetAction({});
	CHECK(!Second.GetChecked());
	auto Item = ToolbarChild(*G.Get(), 0), SecondItem = ToolbarChild(*G.Get(), 1);
	ToolbarInteger(*Item.Get(), UIA_ControlTypePropertyId, UIA_RadioButtonControlTypeId);
	ToolbarText(*Item.Get(), UIA_NamePropertyId, L"One");
	auto ItemSelect = NativeAccessiblePattern<ISelectionItemProvider>(*Item.Get(), UIA_SelectionItemPatternId);
	CHECK(ItemSelect->Select() == S_OK && !Group.GetItemIndex());
	DrainAccessibleSourceCommands();
	CHECK(Group.GetItemIndex() == 0 && Selections == 1);
	CHECK(ItemSelect->Select() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Selections == 1 && GroupClicks == 0);
	CHECK(ItemSelect->AddToSelection() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Selections == 1 && GroupClicks == 0);
	const auto ChildWindow = GetDlgItem(Group.GetHandle(), 1);
	ComPtr<IAccessible> Child;
	CHECK(A::ClientObject(Group, ChildWindow, OBJID_CLIENT, IID_PPV_ARGS(&Child)) == S_OK && Child);
	ComPtr<IRawElementProviderSimple> ChildRaw;
	CHECK(Child.As(&ChildRaw) == S_OK);
	ToolbarText(*ChildRaw.Get(), UIA_FrameworkIdPropertyId, L"DCL");
	ToolbarText(*ChildRaw.Get(), UIA_NamePropertyId, L"One");
	ComPtr<IUnknown> ChildIdentity, ItemIdentity;
	CHECK(ChildRaw.As(&ChildIdentity) == S_OK && Item.As(&ItemIdentity) == S_OK && ChildIdentity.Get() == ItemIdentity.Get());
	CHECK(ItemSelect->RemoveFromSelection() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(!Group.GetItemIndex() && Selections == 2 && GroupClicks == 0);
	CHECK(ItemSelect->Select() == S_OK);
	Group.SetItems(std::array<std::wstring_view, 1>{ L"replacement" });
	DrainAccessibleSourceCommands();
	CHECK(!Group.GetItemIndex() && Selections == 2 && GroupClicks == 0);
	BOOL Selected = FALSE;
	CHECK(ItemSelect->get_IsSelected(&Selected) == UIA_E_ELEMENTNOTAVAILABLE);
	VARIANT OldName{};
	CHECK(ChildRaw->GetPropertyValue(UIA_NamePropertyId, &OldName) == UIA_E_ELEMENTNOTAVAILABLE);
	VariantClear(&OldName);
	const std::array ExpectedTransitions{ std::pair<LONG, LONG>{ ToggleState_Off, ToggleState_Indeterminate },
		std::pair<LONG, LONG>{ ToggleState_Indeterminate, ToggleState_On }, std::pair<LONG, LONG>{ ToggleState_On, ToggleState_Off } };
	CHECK(Operands.Count == ExpectedTransitions.size() && Operands.Raised == ExpectedTransitions.size() &&
		std::equal(ExpectedTransitions.begin(), ExpectedTransitions.end(), Operands.Values.begin()));
	const std::array<double, 3> ExpectedStates{ ToggleState_Indeterminate, ToggleState_On, ToggleState_Off };
	const auto ContainsRaised = [&](const auto& Events)
	{
		std::size_t Next = 0;
		for (const auto& E : Events)
			if (E.Id == UIA_ToggleToggleStatePropertyId && E.Runtime == CheckClient.RootRuntime && Next < ExpectedStates.size() &&
				E.Number == ExpectedStates[Next])
				++Next;
		return Next == ExpectedStates.size();
	};
	ObservePhase("before-wait");
	CheckClient.Wait(ContainsRaised);
	ObservePhase("after-wait");
	const auto Arrivals = CheckClient.Events();
	std::vector<double> States;
	for (const auto& E : Arrivals)
		if (E.Id == UIA_ToggleToggleStatePropertyId && E.Runtime == CheckClient.RootRuntime)
		{
			std::printf("CHECKED_TOGGLE_CLIENT index=%zu value=%.17g type=%u code=%08lx kind=%d arrived=%llu thread=%lu id=%d runtime=",
				States.size(), E.Number, static_cast<unsigned>(E.Type), static_cast<unsigned long>(E.Code), static_cast<int>(E.Kind),
				static_cast<unsigned long long>(E.Arrived), E.CallbackThread, E.Id);
			for (const auto N : E.Runtime)
				std::printf("%d,", N);
			std::fputc(10, stdout);
			CHECK(E.Kind == TAccessibleClientEvent::TKind::Property && E.Code == S_OK && E.Type == VT_I4 && E.Runtime == CheckClient.RootRuntime);
			CHECK(std::find(ExpectedStates.begin(), ExpectedStates.end(), E.Number) != ExpectedStates.end());
			States.push_back(E.Number);
		}
	CHECK(ContainsRaised(Arrivals));
	std::printf("CHECKED_TOGGLE_STREAM client_count=%zu provider_attempts=%zu provider_raised=%zu ordered_subsequence=1 multiplicity_asserted=0",
		States.size(), Operands.Count, Operands.Raised);
	std::fputc(10, stdout);
	const auto ReadBefore = Detail::TCheckTestAccess::Generations(Check);
	const auto RaisesBeforeReads = std::pair{ Operands.Count, Operands.Raised };
	for (unsigned I = 0; I < 8; ++I)
		CHECK(Toggle->get_ToggleState(&Value) == S_OK && Value == ToggleState_Off);
	CHECK(Detail::TCheckTestAccess::Generations(Check) == ReadBefore);
	CHECK((std::pair{ Operands.Count, Operands.Raised } == RaisesBeforeReads) && Operands.Count == 3 && Operands.Raised == 3);
	ObservePhase("after-eight-reads");
	CheckClient.Close();
	CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
}

void CheckBoxRadioAccessibilityDesign()
{
	using Microsoft::WRL::ComPtr;

	struct TCheckDesignAccessibleTag
	{
	};

	TNativeFixtureLease<TCheckDesignAccessibleTag> F;
	auto Root = MakeComponent<TForm>(TConstructionContext(F.Ui(), TConstructionMode::Design()));
	Root->Visible = false;
	auto& Check = Root->Create<TCheckBox>();
	Check.Parent = Root.get();
	Check.SetState(TCheckBoxState::Grayed);
	auto& Radio = Root->Create<TRadioButton>();
	Radio.Parent = Root.get();
	Radio.SetChecked(true);
	auto& Group = Root->Create<TRadioGroup>();
	Group.Parent = Root.get();
	Group.SetItems(std::array<std::wstring_view, 2>{ L"one", L"two" }, 1);
	RealizeHost(*Root, TDesktopPolicy::Hidden);
	auto C = NativeAccessibleRaw(Check), R = NativeAccessibleRaw(Radio), G = NativeAccessibleRaw(Group), Item = ToolbarChild(*G.Get(), 0);
	ComPtr<IUnknown> Pattern;
	CHECK(C->GetPatternProvider(UIA_TogglePatternId, &Pattern) == S_OK && !Pattern);
	CHECK(R->GetPatternProvider(UIA_SelectionItemPatternId, &Pattern) == S_OK && !Pattern);
	CHECK(G->GetPatternProvider(UIA_SelectionPatternId, &Pattern) == S_OK && !Pattern);
	CHECK(Item->GetPatternProvider(UIA_SelectionItemPatternId, &Pattern) == S_OK && !Pattern);
	const auto Child = GetDlgItem(Group.GetHandle(), 1);
	ComPtr<IAccessible> ChildLegacy;
	CHECK(Detail::TNativeAccessibilityTestAccess::ClientObject(Group, Child, OBJID_CLIENT, IID_PPV_ARGS(&ChildLegacy)) == S_OK);
	ComPtr<IRawElementProviderSimple> ChildRaw;
	CHECK(ChildLegacy.As(&ChildRaw) == S_OK);
	ToolbarText(*ChildRaw.Get(), UIA_FrameworkIdPropertyId, L"DCL");
	CHECK(ChildRaw->GetPatternProvider(UIA_SelectionItemPatternId, &Pattern) == S_OK && !Pattern);
	NativeSendMessage(Check.GetHandle(), BM_CLICK, 0, 0);
	NativeSendMessage(Radio.GetHandle(), BM_CLICK, 0, 0);
	NativeSendMessage(Child, BM_CLICK, 0, 0);
	CHECK(Check.GetState() == TCheckBoxState::Grayed && Radio.GetChecked() && Group.GetItemIndex() == 1);
	CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
}

void CheckBoxRadioAccessibilityFailures()
{
	using A = Detail::TNativeAccessibilityTestAccess;
	using Fault = A::TNotificationFault;

	struct TCheckPublicationTag
	{
	};

	TNativeFixtureLease<TCheckPublicationTag> F;
	auto& Root = *F.Host();
	auto& Check = Root.Create<TCheckBox>();
	Check.Parent = &Root;
	RealizeHost(Root, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(Check);
	const std::array<PROPERTYID, 1> Additional{ UIA_ToggleToggleStatePropertyId };
	TAccessibilityEventClient Client(Check.GetHandle(), false, nullptr, {}, Additional);
	CHECK(Client.Code == S_OK);
	TToolbarToggleOperands Operands(Check.GetHandle());
	TAccessiblePublicationTrace Trace(
		Check.GetHandle(), nullptr,
		+[](const A::TObservation& O) noexcept
		{
			return std::string_view(O.Event) == "comparison-failure" || std::string_view(O.Event) == "notification-failure";
		});
	unsigned Reports = 0;
	bool ReadFailure = false, EventFailure = false;
	F.App().GetOnDeferredFailure().BindRuntime(Root,
		[&](std::exception_ptr Error, TDeferredFailureSource Source)
		{
			++Reports;
			CHECK(Source == TDeferredFailureSource::ControlViews);
			try
			{
				std::rethrow_exception(Error);
			}
			catch (const std::bad_alloc&)
			{
				ReadFailure = true;
			}
			catch (const std::system_error&)
			{
				EventFailure = true;
			}
		});
	const auto ObservePhase = [&](const char* Phase)
	{
		std::printf(
			"CHECKED_ACCESSIBLE_FAILURE_PHASE phase=%s reports=%u read_failure=%d event_failure=%d checked=%d handle=%d attempts=%zu raised=%zu",
			Phase, Reports, ReadFailure, EventFailure, Check.GetChecked(), Check.HandleAllocated(), Operands.Count, Operands.Raised);
		std::fputc(10, stdout);
	};
	ObservePhase("initial");
	A::FailNotification(Fault::SnapshotRead);
	Check.SetChecked(true);
	A::FailNotification(Fault::None);
	CHECK(Reports == 1 && ReadFailure && Check.GetChecked() && Operands.Count == 0);
	ObservePhase("retained-comparison-failure");
	Check.SetAccessibleDescription(TExplicitAccessibleText{ L"Recover retained comparison" });
	CHECK((Operands.Count == 1 && Operands.Raised == 1 && Operands.Values[0] == std::pair<LONG, LONG>{ 0, 1 }));
	ObservePhase("recovered-comparison");
	A::FailNotification(Fault::EventRaise);
	Check.SetChecked(false);
	A::FailNotification(Fault::None);
	CHECK(Reports == 2 && EventFailure && !Check.GetChecked() && Operands.Count == 2 && Operands.Raised == 1);
	ObservePhase("adopted-event-failure");
	Check.SetAccessibleDescription(TExplicitAccessibleText{ L"No replay after adoption" });
	Check.SetChecked(false);
	CHECK(Operands.Count == 2 && Operands.Raised == 1);
	ObservePhase("no-replay");
	Check.SetChecked(true);
	CHECK((Operands.Count == 3 && Operands.Raised == 2 && Operands.Values[2] == std::pair<LONG, LONG>{ 0, 1 }));
	ObservePhase("next-change");
	unsigned Retained = 0, Adopted = 0;
	for (const auto& O : Trace.Entries())
	{
		if (std::string_view(O.Event) == "comparison-failure")
		{
			++Retained;
			CHECK(O.BaselineBefore && O.BaselineBefore == O.BaselineAfter);
		}
		if (std::string_view(O.Event) == "notification-failure")
		{
			++Adopted;
			CHECK(O.BaselineBefore && O.BaselineAfter && O.BaselineBefore != O.BaselineAfter);
		}
	}
	CHECK(Retained == 1 && Adopted == 1 && Reports == 2 && Check.HandleAllocated() && !F.App().GetLastException());
	std::printf("CHECKED_ACCESSIBLE_FAILURE_BASELINES retained=%u adopted=%u reports=%u", Retained, Adopted, Reports);
	std::fputc(10, stdout);
	Client.Close();
	F.App().GetOnDeferredFailure().Clear();
}
