struct TAccessibleToolbarTrackChecks
{
	using A = Detail::TNativeAccessibilityTestAccess;
	inline static TAccessibleToolbarTrackChecks* Current = nullptr;
	A::TObserver Previous;
	TComponentRef<TToolBar> Bar;
	HWND Window;
	MSG CollapseMessage{};
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> Raw, Child;
	Microsoft::WRL::ComPtr<IExpandCollapseProvider> Pattern;
	std::unique_ptr<TAccessibilityEventClient> Client;
	std::vector<int> Runtime;
	std::array<std::pair<LONG, LONG>, 4> Values{};
	unsigned Raises = 0, Delivered = 0;

	explicit TAccessibleToolbarTrackChecks(TToolBar& Value)
		: Bar(Value)
		, Window(Value.GetHandle())
		, Raw(NativeAccessibleRaw(Value))
		, Child(ToolbarChild(*Raw.Get(), 0))
		, Pattern(NativeAccessiblePattern<IExpandCollapseProvider>(*Child.Get(), UIA_ExpandCollapsePatternId))
	{
		const std::array<PROPERTYID, 1> Props{ UIA_ExpandCollapseExpandCollapseStatePropertyId };
		Client = std::make_unique<TAccessibilityEventClient>(Window, false, nullptr, std::span<const EVENTID>{}, Props);
		CHECK(Client->Code == S_OK);
		Runtime = Client->FirstChildRuntime();
		CHECK(Client->Code == S_OK && !Runtime.empty());
		CHECK(!Current);
		Current = this;
		Previous = A::Observe(Observe);
		Client->FirstChildExpansion();
		CHECK(Client->Code == S_OK && Client->Expansion == ExpandCollapseState_Collapsed);
	}

	~TAccessibleToolbarTrackChecks()
	{
		Client->Close();
		A::Observe(Previous);
		Current = nullptr;
	}

	static void Observe(const A::TObservation& O) noexcept
	{
		auto& S = *Current;
		if (O.Window == S.Window && O.Result == UIA_ExpandCollapseExpandCollapseStatePropertyId)
		{
			if (std::string_view(O.Event) == "property-raise")
			{
				CHECK(S.Raises < S.Values.size() && O.PreviousValue && O.NextValue && O.PreviousValue->vt == VT_I4 && O.NextValue->vt == VT_I4);
				if (S.Raises < S.Values.size() && O.PreviousValue && O.NextValue)
					S.Values[S.Raises++] = { O.PreviousValue->lVal, O.NextValue->lVal };
			}
			if (std::string_view(O.Event) == "property-raised")
			{
				CHECK(O.Code == S_OK);
				++S.Delivered;
			}
		}
		if (S.Previous)
			S.Previous(O);
	}

	void Read(ExpandCollapseState Expected, unsigned Request = 0)
	{
		Client->FirstChildExpansion(Request);
		CHECK(Client->Code == S_OK && Client->Expansion == Expected);
	}

	void Await(unsigned Count)
	{
		std::vector<TAccessibleClientExpectedEvent> Expected(Count, { UIA_ExpandCollapseExpandCollapseStatePropertyId, Runtime });
		Client->Wait(
			[&](const auto& E)
			{
				return AccessibleClientSequenceMatches(
					E, UIA_AutomationPropertyChangedEventId, Expected, false, TAccessibleClientEvent::TKind::Property);
			});
		CHECK(Raises == Count && Delivered == Count);
		for (unsigned I = 0; I < Count; ++I)
			CHECK((Values[I] == std::pair<LONG, LONG>{ I % 2 ? 1 : 0, I % 2 ? 0 : 1 }));
	}

	void Phase(unsigned Phase)
	{
		std::printf("ACCESSIBILITY_TOOLBAR_TRACK_PHASE phase=%u raises=%u delivered=%u pending=%zu\n", Phase, Raises, Delivered,
			Bar ? A::PendingCommands(*Bar.Get()) : 0);
		if (Phase == 1 || Phase == 3)
		{
			GUITHREADINFO Gui{ sizeof(Gui) };
			CHECK(GetGUIThreadInfo(GetCurrentThreadId(), &Gui) && (Gui.flags & GUI_INMENUMODE));
			ExpandCollapseState State = ExpandCollapseState_LeafNode;
			CHECK(Pattern->get_ExpandCollapseState(&State) == S_OK && State == ExpandCollapseState_Expanded);
			if (Phase == 3)
			{
				// A late wakeup from the previous popup cannot close the new one.
				CHECK(!A::PendingCommands(*Bar.Get()));
				DispatchMessageW(&CollapseMessage);
				CHECK(A::PendingCommands(*Bar.Get()) == 0);
				CHECK(Pattern->get_ExpandCollapseState(&State) == S_OK && State == ExpandCollapseState_Expanded);
			}
			Read(ExpandCollapseState_Expanded);
			Await(Phase == 1 ? 1 : 3);
			Read(ExpandCollapseState_Expanded, 1);
			DrainAccessibleSourceCommands();
			Read(ExpandCollapseState_Expanded);
			CHECK(Raises == (Phase == 1 ? 1u : 3u));
			if (Phase == 1)
			{
				CHECK(Pattern->Collapse() == S_OK && A::PendingCommands(*Bar.Get()) == 1);
				CHECK(PeekMessageW(&CollapseMessage, Window, Detail::AccessibilityCommandMessage, Detail::AccessibilityCommandMessage, PM_REMOVE));
				DispatchMessageW(&CollapseMessage);
			}
		}
		else if (Phase == 2 || Phase == 4)
		{
			Read(ExpandCollapseState_Collapsed);
			Await(Phase == 2 ? 2 : 4);
			Read(ExpandCollapseState_Collapsed, 2);
			DrainAccessibleSourceCommands();
			CHECK(Raises == (Phase == 2 ? 2u : 4u));
			// Collapsing an already collapsed item is a synchronous no-op.
			CHECK(Pattern->Collapse() == S_OK && !A::PendingCommands(*Bar.Get()));
		}
		else
		{
			CHECK(Phase == 5 && !Bar && !IsWindow(Window));
			ExpandCollapseState State{};
			CHECK(Pattern->get_ExpandCollapseState(&State) == UIA_E_ELEMENTNOTAVAILABLE && Pattern->Collapse() == UIA_E_ELEMENTNOTAVAILABLE);
			Client->Close();
			const std::vector<TAccessibleClientExpectedEvent> Expected(4, { UIA_ExpandCollapseExpandCollapseStatePropertyId, Runtime });
			CHECK(AccessibleClientSequenceMatches(
				Client->Events(), UIA_AutomationPropertyChangedEventId, Expected, true, TAccessibleClientEvent::TKind::Property));
			CHECK(Raises == 4 && Delivered == 4);
			std::puts(
				"ACCESSIBILITY_TOOLBAR_TRACK native_intervals=2 mta_current=1 expanded_collapsed_pairs=2 typed_old_new=1 queued_collapse=1 repeated_quiet=1 stale_wakeup_quiet=1 opening_disposal_not_expanded=1");
		}
	}
};
