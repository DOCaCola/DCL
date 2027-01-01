void AccessibilityPagesFocus(TPanel& Panel, TButton& Other)
{
	using Microsoft::WRL::ComPtr;
	using A = Detail::TNativeAccessibilityTestAccess;
	const auto InitialFailures = Failures;
	Detail::TFormAccess::Focus(Other, Other.GetHandle());
	auto& Pages = Panel.Create<TPageControl>();
	Pages.SetParent(&Panel);
	Pages.SetGeometry(TChildGeometry{ { 5, 5 }, 175, 110 });
	auto& First = Pages.AddPage(L"first tab");
	auto& Second = Pages.AddPage(L"second tab");
	auto& Content = First.Create<TButton>();
	Content.SetParent(&First);
	Content.SetCaption(L"page focus content");
	auto& Peerless = First.Create<TAccessiblePeerlessControl>();
	Peerless.SetParent(&First);
	Peerless.SetGeometry(TChildGeometry{ { 115, 25 }, 25, 25 });
	Content.SetGeometry(TChildGeometry{ { 0, 0 }, 110, 24 });
	Pages.Realize();
	unsigned Changes = 0;
	Pages.GetOnPageChange().BindRuntime(Panel,
		[&](TComponent&)
		{
			CHECK(A::ComDepth() == 0);
			++Changes;
		});
	auto Raw = NativeAccessibleRaw(Pages);
	ComPtr<IRawElementProviderFragmentRoot> Root;
	ComPtr<IAccessible> Legacy;
	CHECK(Raw.As(&Root) == S_OK && Raw.As(&Legacy) == S_OK);
	ComPtr<IRawElementProviderFragment> Focused;
	CHECK(Root->GetFocus(&Focused) == S_OK && !Focused);
	const auto Count = [](const auto& Values, const auto& Runtime)
	{
		return std::count_if(Values.begin(), Values.end(),
			[&](const auto& E)
			{
				return E.Kind == TAccessibleClientEvent::TKind::Automation && E.Id == UIA_AutomationFocusChangedEventId && E.Code == S_OK &&
					E.Runtime == Runtime;
			});
	};
	TAccessibilityEventClient Events(Pages.GetHandle(), true);
	CHECK(Events.Code == S_OK);
	TAccessibilityDiagnosticClient Commands(Pages.GetHandle());
	const auto OtherRuntime = Events.WindowRuntime(Other.GetHandle());
	CHECK(Events.Code == S_OK && !OtherRuntime.empty());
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
		Events.FocusState(OtherRuntime);
		CHECK(Events.Code == S_OK && Events.CurrentFocus);
	};
	{
		ComPtr<IRawElementProviderFragment> Strip, Pane;
		CHECK(Raw.As(&Strip) == S_OK && Strip->Navigate(NavigateDirection_FirstChild, &Pane) == S_OK && Pane);
		RECT Client{};
		CHECK(GetClientRect(First.GetHandle(), &Client));
		POINT Blank{ 10, Client.bottom - 4 };
		CHECK(ClientToScreen(First.GetHandle(), &Blank));
		VARIANT Hit{}, Focus{};
		CHECK(Legacy->accHitTest(Blank.x, Blank.y, &Hit) == S_OK && AccessibilityMsaaMemberMatches(Hit, *Pane.Get(), "page-blank-hit"));
		VariantClear(&Hit);
		Detail::TFormAccess::Focus(First, First.GetHandle());
		CHECK(GetFocus() == First.GetHandle());
		CHECK(Legacy->get_accFocus(&Focus) == S_OK && AccessibilityMsaaMemberMatches(Focus, *Pane.Get(), "page-blank-focus"));
		VariantClear(&Focus);
		MoveOut();
		RECT Bounds{};
		CHECK(GetWindowRect(Peerless.GetHandle(), &Bounds));
		const auto Code = Legacy->accHitTest((Bounds.left + Bounds.right) / 2, (Bounds.top + Bounds.bottom) / 2, &Hit);
		ComPtr<IAccessible> Window;
		VARIANT Self{}, Role{};
		Self.vt = VT_I4;
		Self.lVal = CHILDID_SELF;
		const auto ObjectCode = Hit.vt == VT_DISPATCH ? Hit.pdispVal->QueryInterface(IID_PPV_ARGS(&Window)) : E_UNEXPECTED;
		const auto RoleCode = Window ? Window->get_accRole(Self, &Role) : E_UNEXPECTED;
		HWND Actual = nullptr;
		const auto WindowCode = Window ? WindowFromAccessibleObject(Window.Get(), &Actual) : E_UNEXPECTED;
		std::printf(
			"ACCESSIBILITY_PAGE_INDEPENDENT_HWND hit_hr=%08lx object_hr=%08lx role_hr=%08lx role_type=%u role=%ld window_hr=%08lx actual=%p expected=%p\n",
			static_cast<unsigned long>(Code), static_cast<unsigned long>(ObjectCode), static_cast<unsigned long>(RoleCode),
			static_cast<unsigned>(Role.vt), Role.lVal, static_cast<unsigned long>(WindowCode), Actual, Peerless.GetHandle());
		CHECK(Code == S_OK && ObjectCode == S_OK && RoleCode == S_OK && Role.vt == VT_I4 && Role.lVal == ROLE_SYSTEM_WINDOW && WindowCode == S_OK &&
			Actual == Peerless.GetHandle());
		VariantClear(&Hit);
		VariantClear(&Role);
	}
	{
		TAccessibleInputEvents Emitted(Pages.GetHandle());
		const auto Check = [&](TTabSheet& Sheet, unsigned Expected, std::size_t Begin, const char* Phase)
		{
			CHECK(GetFocus() == Pages.GetHandle() && Root->GetFocus(&Focused) == S_OK && Focused);
			Events.Selection();
			CHECK(Events.Code == S_OK && Events.SelectedIds.size() == 1);
			if (Events.SelectedIds.size() != 1)
				throw TScenarioFailure{};
			const auto Runtime = Events.SelectedIds.front();
			const auto Before = Events.Events();
			const auto Prior = Count(std::vector<TAccessibleClientEvent>(Before.begin(), Before.begin() + Begin), Runtime);
			Events.Wait(
				[&](const auto& Values)
				{
					return Count(Values, Runtime) > Prior;
				});
			const auto Delivered = AccessibleFocusBoundary(Events, Begin, Runtime, Phase);
			std::printf("ACCESSIBILITY_PAGES_FOCUS phase=%s expected_dcl=%u actual_dcl=%u expected_part=%llu actual_part=%llu client_count=%zu\n",
				Phase, Expected, Emitted.Focus, static_cast<unsigned long long>(Detail::TPageAccessibilityAccess::Header(Sheet)),
				static_cast<unsigned long long>(Emitted.FocusPart), Delivered);
			CHECK(Delivered >= 1 && Emitted.Focus == Expected && Emitted.FocusPart == Detail::TPageAccessibilityAccess::Header(Sheet));
			VARIANT Value{};
			CHECK(Legacy->get_accFocus(&Value) == S_OK && Value.vt == VT_DISPATCH);
			ComPtr<IRawElementProviderFragment> Member;
			if (Value.vt == VT_DISPATCH)
				CHECK(Value.pdispVal->QueryInterface(IID_PPV_ARGS(&Member)) == S_OK && Member == Focused);
			VariantClear(&Value);
			if (Failures != InitialFailures)
				throw TScenarioFailure{};
		};
		auto Begin = Events.Events().size();
		Detail::TFormAccess::Focus(Pages, Pages.GetHandle());
		Check(First, 1, Begin, "pages-first-gain");
		const auto Held = Focused;
		const auto Identity = AccessibleItemRuntime(*Held.Get());
		MoveOut();
		CHECK(Emitted.Focus == 1);
		Begin = Events.Events().size();
		Detail::TFormAccess::Focus(Pages, Pages.GetHandle());
		Check(First, 2, Begin, "pages-held-gain");
		CHECK(Focused == Held && AccessibleItemRuntime(*Focused.Get()) == Identity);
		auto Headers = AccessiblePageHeaders(*Raw.Get());
		CHECK(Headers.size() == 2);
		if (Headers.size() != 2)
			throw TScenarioFailure{};
		Begin = Events.Events().size();
		Commands.FocusProvider(*Headers[1].Get());
		CHECK(Commands.Code == S_OK);
		PumpAccessiblePageCommands();
		Check(Second, 3, Begin, "pages-header-to-header");
		CHECK(Pages.GetActivePage().Get() == &Second && !Pages.GetConfiguredActivePage() && Changes == 1);
		CHECK(Headers[0]->SetFocus() == S_OK && A::PendingCommands(Pages) == 1);
		MoveOut();
		CHECK(Emitted.Focus == 3);
		Begin = Events.Events().size();
		Detail::TFormAccess::Focus(Pages, Pages.GetHandle());
		PumpAccessiblePageCommands();
		Check(Second, 4, Begin, "pages-focus-aba");
		CHECK(Pages.GetActivePage().Get() == &Second && Changes == 1 && A::PendingCommands(Pages) == 0);
	}
	const auto ContentRuntime = Events.WindowRuntime(Content.GetHandle());
	CHECK(Events.Code == S_OK && !ContentRuntime.empty());
	{
		TAccessibleInputEvents Emitted(Content.GetHandle());
		TAccessiblePublicationTrace RootTrace(
			Pages.GetHandle(), nullptr,
			+[](const A::TObservation& O) noexcept
			{
				return std::string_view(O.Event) == "automation-raise" && O.Result == UIA_AutomationFocusChangedEventId;
			});
		auto Headers = AccessiblePageHeaders(*Raw.Get());
		CHECK(Headers.size() == 2);
		if (Headers.size() != 2)
			throw TScenarioFailure{};
		ComPtr<IRawElementProviderSimple> FirstRaw;
		CHECK(Headers[0].As(&FirstRaw) == S_OK);
		auto Select = NativeAccessiblePattern<ISelectionItemProvider>(*FirstRaw.Get(), UIA_SelectionItemPatternId);
		const auto Begin = Events.Events().size(), Previous = static_cast<std::size_t>(Count(Events.Events(), ContentRuntime));
		CHECK(Select->Select() == S_OK);
		PumpAccessiblePageCommands();
		Events.Wait(
			[&](const auto& Values)
			{
				return Count(Values, ContentRuntime) > static_cast<std::ptrdiff_t>(Previous);
			});
		const auto Delivered = AccessibleFocusBoundary(Events, Begin, ContentRuntime, "pages-header-to-content");
		std::printf("ACCESSIBILITY_PAGES_CONTENT_FOCUS expected_dcl=1 actual_dcl=%u part=%llu root_focus_raises=%zu client_count=%zu\n",
			Emitted.Focus, static_cast<unsigned long long>(Emitted.FocusPart), RootTrace.Entries().size(), Delivered);
		CHECK(GetFocus() == Content.GetHandle() && Emitted.Focus == 1 && Emitted.FocusPart == 0 && RootTrace.Entries().empty() && Changes == 2 &&
			Pages.GetActivePage().Get() == &First);
		CHECK(Root->GetFocus(&Focused) == S_OK && !Focused);
		if (Failures != InitialFailures)
			throw TScenarioFailure{};
		MoveOut();
		CHECK(Emitted.Focus == 1);
	}
	Detail::TFormAccess::Focus(Content, Content.GetHandle());
	CHECK(GetFocus() == Content.GetHandle());
	Pages.RecreateHandle();
	CHECK(Pages.HandleAllocated() && Content.HandleAllocated());
	Events.Close();
	Raw.Reset();
	Root.Reset();
	Focused.Reset();
	Legacy.Reset();
	{
		auto CurrentRaw = NativeAccessibleRaw(Pages);
		TAccessibilityEventClient Current(Pages.GetHandle(), true);
		CHECK(Current.Code == S_OK);
		const auto OtherId = Current.WindowRuntime(Other.GetHandle());
		CHECK(Current.Code == S_OK && !OtherId.empty());
		if (GetFocus() != Other.GetHandle())
		{
			const auto Before = Count(Current.Events(), OtherId);
			Detail::TFormAccess::Focus(Other, Other.GetHandle());
			Current.Wait(
				[&](const auto& Values)
				{
					return Count(Values, OtherId) > Before;
				});
		}
		Current.FocusState(OtherId);
		CHECK(Current.Code == S_OK && Current.CurrentFocus);
		TAccessibleInputEvents Emitted(Pages.GetHandle());
		auto Begin = Current.Events().size();
		Detail::TFormAccess::Focus(Pages, Pages.GetHandle());
		Current.Selection();
		CHECK(Current.Code == S_OK && Current.SelectedIds.size() == 1);
		if (Current.SelectedIds.size() != 1)
			throw TScenarioFailure{};
		const auto FirstId = Current.SelectedIds.front();
		Current.Wait(
			[&](const auto& Values)
			{
				return Count(Values, FirstId) >= 1;
			});
		AccessibleFocusBoundary(Current, Begin, FirstId, "pages-after-focused-recreation");
		CHECK(Emitted.Focus == 1 && Emitted.FocusPart == Detail::TPageAccessibilityAccess::Header(First));
		const auto ContentId = Current.WindowRuntime(Content.GetHandle());
		CHECK(Current.Code == S_OK && !ContentId.empty());
		Detail::TFormAccess::Focus(Content, Content.GetHandle());
		Current.Wait(
			[&](const auto& Values)
			{
				return Count(Values, ContentId) >= 1;
			});
		Current.FocusState(ContentId);
		CHECK(Current.Code == S_OK && Current.CurrentFocus);
		CHECK(GetFocus() == Content.GetHandle() && Emitted.Focus == 1);
		Begin = Current.Events().size();
		Pages.ErasePage(First);
		Current.Selection();
		CHECK(Current.Code == S_OK && Current.SelectedIds.size() == 1);
		if (Current.SelectedIds.size() != 1)
			throw TScenarioFailure{};
		const auto SecondId = Current.SelectedIds.front();
		Current.Wait(
			[&](const auto& Values)
			{
				return Count(Values, SecondId) >= 1;
			});
		AccessibleFocusBoundary(Current, Begin, SecondId, "pages-focused-content-deletion");
		std::printf("ACCESSIBILITY_PAGES_DELETE_FOCUS focus=%p expected=%p dcl=%u expected_dcl=2 part=%llu expected_part=%llu\n", GetFocus(),
			Pages.GetHandle(), Emitted.Focus, static_cast<unsigned long long>(Emitted.FocusPart),
			static_cast<unsigned long long>(Detail::TPageAccessibilityAccess::Header(Second)));
		CHECK(GetFocus() == Pages.GetHandle() && Pages.GetActivePage().Get() == &Second && Emitted.Focus == 2 &&
			Emitted.FocusPart == Detail::TPageAccessibilityAccess::Header(Second));
		Current.Close();
		std::puts("ACCESSIBILITY_PAGES_FOCUS_RETIREMENT recreate_quiet=1 focused_page_delete=1 eligible_gain_once=1");
	}
	Panel.Erase(Pages);
	auto& Empty = Panel.Create<TPageControl>();
	Empty.SetParent(&Panel);
	Empty.SetGeometry(TChildGeometry{ { 5, 5 }, 175, 110 });
	Empty.Realize();
	{
		auto EmptyRaw = NativeAccessibleRaw(Empty);
		TAccessibleInputEvents Emitted(Empty.GetHandle());
		TAccessibilityEventClient EmptyEvents(Empty.GetHandle(), true);
		CHECK(EmptyEvents.Code == S_OK);
		const auto OtherId = EmptyEvents.WindowRuntime(Other.GetHandle());
		const auto Begin = EmptyEvents.Events().size();
		Detail::TFormAccess::Focus(Empty, Empty.GetHandle());
		EmptyEvents.Wait(
			[&](const auto& Values)
			{
				return Count(Values, EmptyEvents.RootRuntime) >= 1;
			});
		AccessibleFocusBoundary(EmptyEvents, Begin, EmptyEvents.RootRuntime, "pages-empty-gain");
		CHECK(Emitted.Focus == 1 && Emitted.FocusPart == 0);
		const auto AddedBegin = EmptyEvents.Events().size();
		auto& Added = Empty.AddPage(L"first focused tab");
		EmptyEvents.Selection();
		CHECK(EmptyEvents.Code == S_OK && EmptyEvents.SelectedIds.size() == 1);
		if (EmptyEvents.SelectedIds.size() != 1)
			throw TScenarioFailure{};
		const auto AddedId = EmptyEvents.SelectedIds.front();
		EmptyEvents.Wait(
			[&](const auto& Values)
			{
				return Count(Values, AddedId) >= 1;
			});
		AccessibleFocusBoundary(EmptyEvents, AddedBegin, AddedId, "pages-empty-to-first-header");
		CHECK(GetFocus() == Empty.GetHandle() && Emitted.Focus == 2 && Emitted.FocusPart == Detail::TPageAccessibilityAccess::Header(Added));
		const auto Before = Count(EmptyEvents.Events(), OtherId);
		Detail::TFormAccess::Focus(Other, Other.GetHandle());
		EmptyEvents.Wait(
			[&](const auto& Values)
			{
				return Count(Values, OtherId) > Before;
			});
		CHECK(Emitted.Focus == 2);
		EmptyEvents.Close();
	}
	Panel.Erase(Empty);
	if (Failures != InitialFailures)
		throw TScenarioFailure{};
	std::puts(
		"ACCESSIBILITY_PAGES_FOCUS_COMPLETE first_held_gain=1 header_to_header=1 header_to_content=1 empty_self=1 exact_dcl_owner=1 loss_quiet=1 delivery_current_previous=1");
}
