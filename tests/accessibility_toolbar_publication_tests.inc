struct TToolbarToggleOperands
{
	using A = Detail::TNativeAccessibilityTestAccess;
	inline static A::TObserver Previous = nullptr;
	inline static HWND Window = nullptr;
	inline static std::array<std::pair<LONG, LONG>, 32> Values{};
	inline static std::size_t Count = 0, Raised = 0;

	explicit TToolbarToggleOperands(HWND W)
	{
		Window = W;
		Count = Raised = 0;
		Previous = A::Observe(Observe);
	}

	~TToolbarToggleOperands()
	{
		A::Observe(Previous);
		Window = nullptr;
	}

	static void Observe(const A::TObservation& O) noexcept
	{
		if (O.Window == Window && O.Result == UIA_ToggleToggleStatePropertyId)
		{
			if (std::string_view(O.Event) == "property-raise")
			{
				CHECK(O.PreviousValue && O.NextValue && O.PreviousValue->vt == VT_I4 && O.NextValue->vt == VT_I4 && Count < Values.size());
				if (O.PreviousValue && O.NextValue && Count < Values.size())
				{
					Values[Count++] = { O.PreviousValue->lVal, O.NextValue->lVal };
					std::printf("ACCESSIBILITY_TOOLBAR_TOGGLE_ATTEMPT index=%zu old=%ld next=%ld presentation=%llu part=%llu\n", Count - 1,
						O.PreviousValue->lVal, O.NextValue->lVal, static_cast<unsigned long long>(O.Presentation),
						static_cast<unsigned long long>(O.Part));
				}
			}
			if (std::string_view(O.Event) == "property-raised")
			{
				CHECK(O.Code == S_OK);
				++Raised;
			}
		}
		if (Previous)
			Previous(O);
	}
};

void AccessibilityToolbarPublication()
{
	using A = Detail::TNativeAccessibilityTestAccess;
	using Fault = A::TNotificationFault;

	struct TToolbarPublicationTag
	{
	};

	TNativeFixtureLease<TToolbarPublicationTag> F;
	auto& Form = *F.Host();
	auto& Bar = Form.Create<TToolBar>();
	Bar.Parent = &Form;
	auto& Check = Bar.AddItem(TToolBarButtonStyle::Check);
	Check.SetLocalCaption(L"Check");
	unsigned Calls = 0;
	bool Change = false;
	Check.GetOnClick().BindRuntime(Form,
		[&](TComponent&)
		{
			++Calls;
			if (Change)
				Check.SetLocalChecked(!Check.GetChecked());
		});
	RealizeHost(Form, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(Bar);
	auto C = ToolbarChild(*Raw.Get(), 0);
	auto Toggle = NativeAccessiblePattern<IToggleProvider>(*C.Get(), UIA_TogglePatternId);
	const std::array<PROPERTYID, 2> Additional{ UIA_ToggleToggleStatePropertyId, UIA_LegacyIAccessibleStatePropertyId };
	TAccessibilityEventClient Client(Bar.GetHandle(), false, nullptr, {}, Additional);
	CHECK(Client.Code == S_OK);
	const auto Runtime = Client.FirstChildRuntime();
	CHECK(Client.Code == S_OK && !Runtime.empty());
	Microsoft::WRL::ComPtr<IRawElementProviderFragment> CheckFragment;
	CHECK(C.As(&CheckFragment) == S_OK);
	const auto CheckRuntime = AccessibleItemRuntime(*CheckFragment.Get());
	CHECK(CheckRuntime.size() == 5 && CheckRuntime.front() == UiaAppendRuntimeId);
	if (CheckRuntime.size() != 5)
		throw TScenarioFailure{};
	const auto CheckPresentation =
		std::uint64_t{ std::bit_cast<std::uint32_t>(CheckRuntime[1]) } | (std::uint64_t{ std::bit_cast<std::uint32_t>(CheckRuntime[2]) } << 32);
	CHECK(CheckPresentation);
	TToolbarToggleOperands Operands(Bar.GetHandle());
	TAccessiblePublicationTrace Trace(
		Bar.GetHandle(), nullptr,
		+[](const A::TObservation& O) noexcept
		{
			const std::string_view E = O.Event;
			return E == "property-raised" || E == "automation-raised" || E == "comparison-failure" || E == "notification-failure" ||
				E == "snapshot-complete";
		});
	CHECK(Toggle->Toggle() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(Calls == 1 && !Check.GetChecked() && !Operands.Count);
	Change = true;
	CHECK(Toggle->Toggle() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK((Calls == 2 && Check.GetChecked() && Operands.Count == 1 && Operands.Raised == 1 && Operands.Values[0] == std::pair<LONG, LONG>{ 0, 1 }));
	std::vector<TAccessibleClientExpectedEvent> Expected{ { UIA_ToggleToggleStatePropertyId, Runtime } };
	const auto Await = [&]
	{
		Client.Wait(
			[&](const auto& E)
			{
				return AccessibleClientSequenceMatches(
					E, UIA_AutomationPropertyChangedEventId, Expected, false, TAccessibleClientEvent::TKind::Property);
			});
	};
	Await();
	unsigned Reports = 0;
	bool ReadFailure = false, EventFailure = false;
	F.App().GetOnDeferredFailure().BindRuntime(Form,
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
	A::FailNotification(Fault::SnapshotRead, 1);
	Check.SetLocalChecked(false);
	A::FailNotification(Fault::None);
	CHECK(Reports == 1 && ReadFailure && Operands.Count == 1 && !Check.GetChecked());
	Check.SetLocalHint(L"Recovered snapshot");
	CHECK((Operands.Count == 2 && Operands.Raised == 2 && Operands.Values[1] == std::pair<LONG, LONG>{ 1, 0 }));
	Expected.push_back({ UIA_ToggleToggleStatePropertyId, Runtime });
	Await();
	A::FailNotification(Fault::EventRaise);
	Check.SetLocalChecked(true);
	A::FailNotification(Fault::None);
	CHECK(Reports == 2 && EventFailure && Operands.Count == 3 && Operands.Raised == 2 && Check.GetChecked());
	Check.SetLocalHint(L"After adopted event failure");
	Check.SetLocalChecked(true);
	CHECK((Operands.Count == 3 && Operands.Raised == 2 && Operands.Values[2] == std::pair<LONG, LONG>{ 0, 1 }));
	Check.SetLocalChecked(false);
	CHECK((Operands.Count == 4 && Operands.Raised == 3 && Operands.Values[3] == std::pair<LONG, LONG>{ 1, 0 }));
	Expected.push_back({ UIA_ToggleToggleStatePropertyId, Runtime });
	Await();
	CHECK(Calls == 2);
	unsigned Retained = 0, Adopted = 0;
	for (const auto& O : Trace.Entries())
	{
		const std::string_view E = O.Event;
		if (E == "comparison-failure" || E == "notification-failure")
			std::printf("ACCESSIBILITY_TOOLBAR_BASELINE event=%s expected_presentation=%llu actual_presentation=%llu before=%p after=%p\n", O.Event,
				static_cast<unsigned long long>(CheckPresentation), static_cast<unsigned long long>(O.Presentation), O.BaselineBefore,
				O.BaselineAfter);
		if (O.Presentation != CheckPresentation)
			continue;
		if (E == "comparison-failure")
		{
			++Retained;
			CHECK(O.BaselineBefore && O.BaselineBefore == O.BaselineAfter);
		}
		if (E == "notification-failure")
		{
			++Adopted;
			CHECK(O.BaselineBefore && O.BaselineAfter && O.BaselineBefore != O.BaselineAfter);
		}
	}
	CHECK(Retained == 1 && Adopted == 1);
	Client.Close();
	CHECK(AccessibleClientSequenceMatches(
		Client.Events(), UIA_AutomationPropertyChangedEventId, Expected, true, TAccessibleClientEvent::TKind::Property));
	CHECK(Reports == 2 && Calls == 2 && Bar.HandleAllocated() && !F.App().GetLastException());
	F.App().GetOnDeferredFailure().Clear();
	std::puts(
		"ACCESSIBILITY_TOOLBAR_PUBLICATION toggle_noop=0 typed_old_new=1 actual_state_only=1 snapshot_failure=1 event_failure=1 snapshot_retains=1 raise_adopts_no_replay=1 single_check_fault_target=1 real_mta=1");
}

void AccessibilityToolbarGroupPublication()
{
	using A = Detail::TNativeAccessibilityTestAccess;

	struct TToolbarGroupPublicationTag
	{
	};

	TNativeFixtureLease<TToolbarGroupPublicationTag> F;
	auto& Form = *F.Host();
	auto& Bar = Form.Create<TToolBar>();
	Bar.Parent = &Form;
	auto& RA = Bar.AddItem(TToolBarButtonStyle::CheckGroup);
	RA.SetLocalCaption(L"A");
	Bar.AddItem(TToolBarButtonStyle::CheckGroup).SetLocalCaption(L"B");
	auto& Drop = Bar.AddItem(TToolBarButtonStyle::DropDown);
	Drop.SetLocalCaption(L"Drop");
	auto& Popup = Form.Create<TContextMenu>();
	Popup.AddItem(TMenuItemKind::Command).Caption = L"Popup";
	RealizeHost(Form, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(Bar);
	auto G = ToolbarChild(*Raw.Get(), 0), D = ToolbarChild(*Raw.Get(), 1), R = ToolbarChild(*G.Get(), 0);
	const std::array<PROPERTYID, 2> Additional{ UIA_ToggleToggleStatePropertyId, UIA_LegacyIAccessibleStatePropertyId };
	TAccessibilityEventClient Client(Bar.GetHandle(), false, nullptr, {}, Additional);
	CHECK(Client.Code == S_OK);
	const auto ClientRuntime = Client.FirstChildRuntime(2);
	CHECK(Client.Code == S_OK && !ClientRuntime.empty());
	Microsoft::WRL::ComPtr<IRawElementProviderFragment> HeldRadio;
	CHECK(R.As(&HeldRadio) == S_OK);
	const auto RawRuntime = AccessibleItemRuntime(*HeldRadio.Get());
	CHECK(RawRuntime.size() == 5 && RawRuntime.front() == UiaAppendRuntimeId);
	CHECK(RawRuntime.size() > 1 && ClientRuntime.size() >= RawRuntime.size() - 1 &&
		std::equal(RawRuntime.begin() + 1, RawRuntime.end(), ClientRuntime.end() - static_cast<std::ptrdiff_t>(RawRuntime.size() - 1)));
	std::printf("ACCESSIBILITY_TOOLBAR_GROUP_RUNTIME raw=");
	for (const auto I : RawRuntime)
		std::printf("%ld,", I);
	std::printf(" client=");
	for (const auto I : ClientRuntime)
		std::printf("%d,", I);
	std::puts("");
	const std::vector<TAccessibleClientExpectedEvent> Expected;
	TToolbarToggleOperands Operands(Bar.GetHandle());
	TAccessiblePublicationTrace Trace(
		Bar.GetHandle(), nullptr,
		+[](const A::TObservation& O) noexcept
		{
			const std::string_view E = O.Event;
			return E == "property-raised" || E == "automation-raised";
		});
	const auto BeforeGroup = Operands.Count;
	RA.SetLocalChecked(true);
	CHECK(Operands.Count == BeforeGroup);
	const auto Selected = Detail::TAccessibilityAccess::Peer(Bar)->Selection(Detail::TAccessibilityAccess::Peer(Bar)->Children(0)[0].Part);
	CHECK(Selected.size() == 1 && Selected.front().Owner.Get() == &RA);
	std::vector<TAccessibleClientExpectedEvent> Selection;
	for (const auto& O : Trace.Entries())
		if (std::string_view(O.Event) == "automation-raised" && O.Result == UIA_SelectionItem_ElementSelectedEventId)
		{
			CHECK(O.Code == S_OK);
			Selection.push_back({ UIA_SelectionItem_ElementSelectedEventId, ClientRuntime });
		}
	CHECK(Selection.size() == 1);
	Client.Wait(
		[&](const auto& E)
		{
			return AccessibleClientSequenceMatches(E, UIA_SelectionItem_ElementSelectedEventId, Selection);
		});
	Drop.SetDropDownMenu(TComponentRef<TContextMenu>(Popup));
	Microsoft::WRL::ComPtr<IAccessible> Legacy;
	CHECK(D.As(&Legacy) == S_OK);
	VARIANT Self{}, State{};
	Self.vt = VT_I4;
	Self.lVal = CHILDID_SELF;
	CHECK(Legacy->get_accState(Self, &State) == S_OK && State.vt == VT_I4 && (State.lVal & STATE_SYSTEM_HASPOPUP));
	VariantClear(&State);
	Form.Erase(Popup);
	CHECK(Legacy->get_accState(Self, &State) == S_OK && State.vt == VT_I4 && !(State.lVal & STATE_SYSTEM_HASPOPUP));
	VariantClear(&State);
	for (const auto& O : Trace.Entries())
		CHECK(O.Result != UIA_LegacyIAccessibleStatePropertyId);
	Client.Close();
	CHECK(AccessibleClientSequenceMatches(
		Client.Events(), UIA_AutomationPropertyChangedEventId, Expected, true, TAccessibleClientEvent::TKind::Property));
	CHECK(AccessibleClientSequenceMatches(Client.Events(), UIA_SelectionItem_ElementSelectedEventId, Selection, true));
	CHECK(!Operands.Count && !Operands.Raised && !F.App().GetLastException() && !F.App().GetLastDeferredFailure());
	std::puts("ACCESSIBILITY_TOOLBAR_GROUP_PUBLICATION selection=1 no_toggle_event=1 haspopup_fresh_read=1 no_legacy_event=1 real_mta=1");
}
