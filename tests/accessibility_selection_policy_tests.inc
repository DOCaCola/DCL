struct TAccessibleSelectionPolicyTag
{
};

void AccessibilitySelectionResultPolicy()
{
	using Microsoft::WRL::ComPtr;
	using A = Detail::TNativeAccessibilityTestAccess;
	constexpr auto Selected = UIA_SelectionItem_ElementSelectedEventId;
	constexpr auto Added = UIA_SelectionItem_ElementAddedToSelectionEventId;
	constexpr auto Removed = UIA_SelectionItem_ElementRemovedFromSelectionEventId;
	TNativeFixtureLease<TAccessibleSelectionPolicyTag> Fixture;
	auto& Root = *Fixture.Host();
	auto& C = Root.Create<TMultipleSelectionFixture>();
	C.Parent = &Root;
	C.Mask = 0;
	RealizeHost(Root, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(C);
	const ::DclTests::TDesktopBoundaryState DesktopBefore;
	const auto Focus = GetFocus();
	ComPtr<IRawElementProviderFragment> Host;
	CHECK(Raw.As(&Host) == S_OK);
	std::array<ComPtr<IRawElementProviderFragment>, 3> Items;
	CHECK(Host->Navigate(NavigateDirection_FirstChild, &Items[0]) == S_OK && Items[0]);
	for (std::size_t I = 1; I < Items.size(); ++I)
		CHECK(Items[I - 1]->Navigate(NavigateDirection_NextSibling, &Items[I]) == S_OK && Items[I]);
	std::array<ComPtr<ISelectionItemProvider>, 3> Patterns;
	for (std::size_t I = 0; I < Items.size(); ++I)
	{
		ComPtr<IRawElementProviderSimple> Item;
		CHECK(Items[I].As(&Item) == S_OK);
		Patterns[I] = NativeAccessiblePattern<ISelectionItemProvider>(*Item.Get(), UIA_SelectionItemPatternId);
	}
	ComPtr<IAccessible> Legacy;
	CHECK(Raw.As(&Legacy) == S_OK);
	TAccessiblePublicationTrace Trace(C.GetHandle(), nullptr, TAccessiblePublicationTrace::Automation);
	TAccessibilityEventClient Client(C.GetHandle());
	CHECK(Client.Code == S_OK);
	Client.Selection();
	CHECK(Client.Code == S_OK && Client.SelectedIds.empty());
	unsigned Steps = 0;
	const auto Step = [&](unsigned Mask, std::initializer_list<std::pair<int, TAccessiblePartId>> Expected, auto Invoke)
	{
		const auto Before = Trace.Entries().size();
		Invoke();
		DrainAccessibleSourceCommands();
		CHECK(C.Mask == Mask);
		std::vector<std::pair<int, TAccessiblePartId>> Actual;
		for (const auto& O : Trace.Entries().subspan(Before))
			if (std::string_view(O.Event) == "automation-raised")
			{
				CHECK(O.Code == S_OK && O.OwnerIdentity == C.GetIdentity() && O.SelectionEpoch != 0);
				Actual.emplace_back(static_cast<int>(O.Result), O.Part);
			}
		const bool Matches = Actual == std::vector<std::pair<int, TAccessiblePartId>>(Expected);
		if (Trace.Overflow || !Matches)
		{
			Trace.PrintState();
			std::printf("ACCESSIBILITY_SELECTION_POLICY_FAILURE step=%u mask=%u before=%zu expected=", Steps + 1, Mask, Before);
			for (const auto& [Event, Part] : Expected)
				std::printf("(%d,%llu)", Event, static_cast<unsigned long long>(Part));
			std::printf(" actual=");
			for (const auto& [Event, Part] : Actual)
				std::printf("(%d,%llu)", Event, static_cast<unsigned long long>(Part));
			std::puts("");
		}
		if (Trace.Overflow)
			throw std::runtime_error("Selection policy publication trace overflow.");
		CHECK(Matches);
		std::printf("ACCESSIBILITY_SELECTION_POLICY_STEP step=%u mask=%u events=%zu\n", ++Steps, Mask, Actual.size());
	};
	Step(1, { { Selected, C.Parts[0] } },
		[&]
		{
			C.SetMask(1);
		});
	Client.Selection();
	CHECK(Client.Code == S_OK && Client.SelectedIds.size() == 1);
	if (Client.SelectedIds.size() != 1)
		throw std::runtime_error("Policy A identity missing.");
	const auto RuntimeA = Client.SelectedIds[0];
	Step(3, { { Added, C.Parts[1] } },
		[&]
		{
			CHECK(Patterns[1]->AddToSelection() == S_OK);
		});
	Client.Selection();
	CHECK(Client.Code == S_OK && Client.SelectedIds.size() == 2 && Client.SelectedIds[0] == RuntimeA);
	if (Client.SelectedIds.size() != 2)
		throw std::runtime_error("Policy B identity missing.");
	const auto RuntimeB = Client.SelectedIds[1];
	Step(7, { { Added, C.Parts[2] } },
		[&]
		{
			CHECK(Patterns[2]->AddToSelection() == S_OK);
		});
	Client.Selection();
	CHECK(Client.Code == S_OK && Client.SelectedIds.size() == 3);
	if (Client.SelectedIds.size() != 3)
		throw std::runtime_error("Policy C identity missing.");
	const std::array<std::vector<int>, 3> Runtimes{ RuntimeA, RuntimeB, Client.SelectedIds[2] };
	for (std::size_t I = 0; I < Items.size(); ++I)
	{
		const auto Runtime = AccessibleItemRuntime(*Items[I].Get());
		CHECK(!Runtime.empty() && Runtime.front() == UiaAppendRuntimeId && Runtimes[I].size() >= Runtime.size() - 1 &&
			std::equal(Runtime.begin() + 1, Runtime.end(), Runtimes[I].end() - static_cast<std::ptrdiff_t>(Runtime.size() - 1)));
	}
	Step(3, { { Removed, C.Parts[2] } },
		[&]
		{
			CHECK(Patterns[2]->RemoveFromSelection() == S_OK);
		});
	Step(1, { { Selected, C.Parts[0] } },
		[&]
		{
			CHECK(Patterns[1]->RemoveFromSelection() == S_OK);
		});
	Step(1, {},
		[&]
		{
			CHECK(Patterns[0]->Select() == S_OK && Patterns[0]->AddToSelection() == S_OK);
		});
	Step(0, { { Removed, C.Parts[0] } },
		[&]
		{
			CHECK(Patterns[0]->RemoveFromSelection() == S_OK);
		});
	Step(2, { { Selected, C.Parts[1] } },
		[&]
		{
			CHECK(Patterns[1]->Select() == S_OK);
		});
	Step(3, { { Added, C.Parts[0] } },
		[&]
		{
			C.SetMask(3);
		});
	Step(4, { { Selected, C.Parts[2] } },
		[&]
		{
			C.SetMask(4);
		});
	Step(7, { { Added, C.Parts[0] }, { Added, C.Parts[1] } },
		[&]
		{
			C.SetMask(7);
		});
	Step(6, { { Removed, C.Parts[0] } },
		[&]
		{
			C.SetMask(6);
		});
	const auto LegacySelect = [&](long Flags, long Child)
	{
		VARIANT Id{};
		Id.vt = VT_I4;
		Id.lVal = Child;
		CHECK(Legacy->accSelect(Flags, Id) == S_OK);
	};
	Step(2, { { Selected, C.Parts[1] } },
		[&]
		{
			LegacySelect(SELFLAG_REMOVESELECTION, 3);
		});
	Step(1, { { Selected, C.Parts[0] } },
		[&]
		{
			LegacySelect(SELFLAG_TAKESELECTION, 1);
		});
	Step(0, { { Removed, C.Parts[0] } },
		[&]
		{
			C.SetMask(0);
		});
	Step(1, { { Selected, C.Parts[0] } },
		[&]
		{
			LegacySelect(SELFLAG_ADDSELECTION, 1);
		});
	Step(1, {},
		[&]
		{
			LegacySelect(SELFLAG_TAKESELECTION, 1);
		});
	Step(3, { { Added, C.Parts[1] } },
		[&]
		{
			LegacySelect(SELFLAG_ADDSELECTION, 2);
		});
	Step(2, { { Selected, C.Parts[1] } },
		[&]
		{
			C.SetMask(2);
		});
	Step(0, { { Removed, C.Parts[1] } },
		[&]
		{
			C.SetMask(0);
		});
	std::array<std::vector<TAccessibleClientExpectedEvent>, 3> Server;
	const std::array<int, 3> EventIds{ Selected, Added, Removed };
	std::vector<std::array<std::uint64_t, 4>> Claims;
	for (const auto& O : Trace.Entries())
		if (std::string_view(O.Event) == "automation-raised")
		{
			const auto Part = std::ranges::find(C.Parts, O.Part);
			const auto Event = std::ranges::find(EventIds, static_cast<int>(O.Result));
			CHECK(Part != C.Parts.end() && Event != EventIds.end());
			if (Part == C.Parts.end() || Event == EventIds.end())
				throw std::runtime_error("Unexpected selection policy raise.");
			const std::array Claim{ O.OwnerIdentity, O.SelectionEpoch, static_cast<std::uint64_t>(O.Result), O.Part };
			CHECK(std::ranges::find(Claims, Claim) == Claims.end());
			Claims.push_back(Claim);
			Server[static_cast<std::size_t>(Event - EventIds.begin())].push_back(
				{ static_cast<int>(O.Result), Runtimes[static_cast<std::size_t>(Part - C.Parts.begin())] });
		}
	try
	{
		for (std::size_t I = 0; I < EventIds.size(); ++I)
			Client.Wait(
				[&](const auto& Events)
				{
					return AccessibleClientSequenceMatches(Events, EventIds[I], Server[I]);
				});
	}
	catch (...)
	{
		for (std::size_t I = 0; I < EventIds.size(); ++I)
			(void)AccessibleClientSequenceMatches(Client.Events(), EventIds[I], Server[I], true);
		throw;
	}
	Client.Selection();
	CHECK(Client.Code == S_OK && Client.SelectedIds.empty());
	Client.Close();
	CHECK(Client.Code == S_OK);
	const auto Events = Client.Events();
	for (std::size_t I = 0; I < EventIds.size(); ++I)
		CHECK(AccessibleClientSequenceMatches(Events, EventIds[I], Server[I], true));
	CHECK(std::ranges::all_of(Events,
		[](const auto& E)
		{
			return E.Kind == TAccessibleClientEvent::TKind::Automation && E.Code == S_OK;
		}));
	CHECK(Steps == 20 && !Trace.Overflow && GetFocus() == Focus && !Fixture.App().GetLastException());
	std::puts(
		"ACCESSIBILITY_SELECTION_RESULT_POLICY steps=20 zero_to_three=1 select_add_remove=1 model_bulk=1 legacy=1 singleton_only=1 noop_quiet=1 exact_server=1 client_sequences=1");
}

struct TAccessibleSelectionNativePolicyTag
{
};

void AccessibilitySelectionNativeResultPolicy()
{
	TNativeFixtureLease<TAccessibleSelectionNativePolicyTag> Fixture;
	auto& Root = *Fixture.Host();
	auto& List = Root.Create<TListBox>();
	List.Parent = &Root;
	List.SetItems(std::array<std::wstring_view, 3>{ L"native A", L"native B", L"native C" }, 0);
	RealizeHost(Root, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(List);
	CHECK(Raw);
	const ::DclTests::TDesktopBoundaryState DesktopBefore;
	const auto Focus = GetFocus();
	unsigned Changes = 0;
	List.GetOnSelectionChange().BindRuntime(Root,
		[&](TComponent&)
		{
			++Changes;
		});
	TAccessiblePublicationTrace Trace(List.GetHandle(), nullptr, TAccessiblePublicationTrace::Automation);
	const auto Parts = Detail::TListBoxAccessibilityAccess::Parts(List);
	const auto NativeSelect = [&](int Index)
	{
		NativeSendMessage(List.GetHandle(), LB_SETCURSEL, static_cast<WPARAM>(Index), 0);
		NativeSendMessage(Root.GetHandle(), WM_COMMAND, MAKEWPARAM(List.GetControlId(), LBN_SELCHANGE), reinterpret_cast<LPARAM>(List.GetHandle()));
	};
	NativeSelect(1);
	CHECK(List.GetCurrentIndex() == 1 && List.GetSelectedIndex() == 0 && Changes == 1);
	NativeSelect(1);
	CHECK(List.GetCurrentIndex() == 1 && Changes == 1);
	NativeSelect(2);
	CHECK(List.GetCurrentIndex() == 2 && List.GetSelectedIndex() == 0 && Changes == 2);
	std::vector<TAccessiblePartId> Raised;
	for (const auto& O : Trace.Entries())
		if (std::string_view(O.Event) == "automation-raised")
		{
			CHECK(O.Result == UIA_SelectionItem_ElementSelectedEventId && O.Code == S_OK && O.OwnerIdentity == List.GetIdentity());
			Raised.push_back(O.Part);
		}
	CHECK(Trace.Matches(Raised, std::vector<TAccessiblePartId>({ Parts[1], Parts[2] }), "Native selection policy"));
	CHECK(GetFocus() == Focus && !Fixture.App().GetLastException());
	std::puts("ACCESSIBILITY_SELECTION_NATIVE_POLICY current_only=1 configured_unchanged=1 selected_once=1 noop_quiet=1 native_callback=1");
}
