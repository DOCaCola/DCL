struct TDisabledFocusHook
{
	std::function<void()> Lost;
	unsigned Calls = 0;

	static LRESULT CALLBACK Hook(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& State = *reinterpret_cast<TDisabledFocusHook*>(Data);
		if (Message == WM_ENABLE || Message == WM_SETFOCUS || Message == WM_KILLFOCUS)
			std::printf("DISABLED_FOCUS_NATIVE hwnd=%p message=%u wparam=%llu focus=%p active=%p native_enabled=%d\n", Window, Message,
				static_cast<unsigned long long>(W), GetFocus(), GetActiveWindow(), IsWindowEnabled(Window) != FALSE);
		if (Message == WM_KILLFOCUS)
		{
			++State.Calls;
			auto Call = std::move(State.Lost);
			State.Lost = {};
			if (Call)
				Call();
		}
		if (Message == WM_NCDESTROY)
			RemoveWindowSubclass(Window, Hook, Id);
		return DefSubclassProc(Window, Message, W, L);
	}
};

struct TDisabledFocusObserver
{
	using Access = Detail::TNativeAccessibilityTestAccess;
	inline static TDisabledFocusObserver* Current = nullptr;
	Access::TObserver Previous;
	unsigned FocusCalls = 0;
	std::array<Access::TObservation, 1024> Events{};
	std::size_t Count = 0;
	bool Overflow = false;

	TDisabledFocusObserver()
		: Previous(Access::Observe(Observe))
	{
		Current = this;
	}

	~TDisabledFocusObserver()
	{
		Access::Observe(Previous);
		Current = nullptr;
	}

	static void Observe(const Access::TObservation& O) noexcept
	{
		if (std::string_view(O.Event) == "property-raise" || std::string_view(O.Event) == "automation-raise")
		{
			if (Current->Count < Current->Events.size())
				Current->Events[Current->Count++] = O;
			else
				Current->Overflow = true;
		}
		if (std::string_view(O.Event) == "native-focus-call")
		{
			++Current->FocusCalls;
			std::printf("DISABLED_FOCUS_DCL_CALL hwnd=%p focus=%p active=%p input=%d\n", O.Window, GetFocus(), GetActiveWindow(), O.InputPermitted);
		}
		if (Current->Previous)
			Current->Previous(O);
	}
};

void DisabledFocus(TForm& Root, TButton& OriginalFocus, TButton& OriginalOther)
{
	using Access = Detail::TNativeAccessibilityTestAccess;
	TApplication App(Root.GetContext());
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	const auto InitialFailures = Failures;
	TDisabledFocusObserver Observer;
	const ::DclTests::TDesktopBoundaryState DesktopBefore;
	const auto Active = GetActiveWindow(), Capture = GetCapture();
	CHECK(GetFocus() == OriginalFocus.GetHandle() && Active == Root.GetHandle());
	const auto Count = Root.GetControlCount();
	auto& Panel = Root.Create<TPanel>();
	Panel.SetParent(&Root);
	Panel.SetGeometry(TChildGeometry{ { 10, 60 }, 200, 130 });
	auto& Source = Panel.Create<TButton>();
	Source.SetParent(&Panel);
	auto& Next = Panel.Create<TButton>();
	Next.SetParent(&Panel);
	Source.SetGeometry(TChildGeometry{ { 5, 5 }, 150, 25 });
	Next.SetGeometry(TChildGeometry{ { 5, 40 }, 150, 25 });
	auto& Actions = Panel.Create<TActionList>();
	auto& Action = Actions.Add();
	Root.SetActionList(TComponentRef<TActionList>(Actions));
	Panel.Realize();
	const auto Focus = [&](TWinControl& C)
	{
		Detail::TFormAccess::Focus(C, C.GetHandle());
		CHECK(GetFocus() == C.GetHandle());
	};
	Focus(Source);
	OriginalFocus.SetEnabled(false);
	OriginalOther.SetEnabled(false);
	CHECK(GetNextDlgTabItem(Root.GetHandle(), Source.GetHandle(), FALSE) == Next.GetHandle());
	auto SourceRaw = NativeAccessibleRaw(Source);
	auto NextRaw = NativeAccessibleRaw(Next);
	TDisabledFocusHook Hook;
	TDisabledFocusHook RootHook;
	CHECK(SetWindowSubclass(Source.GetHandle(), TDisabledFocusHook::Hook, 419, reinterpret_cast<DWORD_PTR>(&Hook)));
	CHECK(SetWindowSubclass(Root.GetHandle(), TDisabledFocusHook::Hook, 420, reinterpret_cast<DWORD_PTR>(&RootHook)));
	const auto State = [&](const char* Phase)
	{
		std::printf(
			"DISABLED_FOCUS_STATE phase=%s source=%p root=%p source_enabled=%d source_native=%d root_enabled=%d root_native=%d focus=%p active=%p capture=%p lost=%u focus_calls=%u app_error=%d deferred_error=%d\n",
			Phase, Source.GetHandle(), Root.GetHandle(), Source.GetEnabled(), IsWindowEnabled(Source.GetHandle()) != FALSE, Root.GetEnabled(),
			IsWindowEnabled(Root.GetHandle()) != FALSE, GetFocus(), GetActiveWindow(), GetCapture(), Hook.Calls, Observer.FocusCalls,
			static_cast<bool>(App.GetLastException()), static_cast<bool>(App.GetLastDeferredFailure()));
	};
	const auto ReadDisabled = [&]
	{
		CHECK(!Source.GetEnabled());
		VARIANT Value{};
		CHECK(SourceRaw->GetPropertyValue(UIA_IsEnabledPropertyId, &Value) == S_OK);
		CHECK(Value.vt == VT_BOOL && Value.boolVal == VARIANT_FALSE);
		VariantClear(&Value);
	};
	{
		TAccessiblePublicationTrace Trace(Source.GetHandle());
		const auto Start = Observer.Count;
		Hook.Lost = ReadDisabled;
		Source.SetEnabled(false);
		CHECK(GetFocus() == Next.GetHandle() && Hook.Calls == 1 && !IsWindowEnabled(Source.GetHandle()));
		std::size_t DisabledEvent = Observer.Count, FocusEvent = Observer.Count;
		unsigned DisabledEvents = 0, FocusEvents = 0;
		for (auto I = Start; I < Observer.Count; ++I)
		{
			const auto& Event = Observer.Events[I];
			if (Event.Window == Source.GetHandle() && std::string_view(Event.Event) == "property-raise" && Event.Result == UIA_IsEnabledPropertyId)
			{
				DisabledEvent = I;
				++DisabledEvents;
			}
			if (Event.Window == Next.GetHandle() && std::string_view(Event.Event) == "automation-raise" &&
				Event.Result == UIA_AutomationFocusChangedEventId)
			{
				FocusEvent = I;
				++FocusEvents;
			}
		}
		std::printf(
			"DISABLED_FOCUS_EVENTS disabled=%u focused=%u state_index=%zu focus_index=%zu\n", DisabledEvents, FocusEvents, DisabledEvent, FocusEvent);
		CHECK(DisabledEvents == 1 && FocusEvents == 1 && DisabledEvent < FocusEvent);
		const auto Before = Observer.Count;
		const auto Calls = Observer.FocusCalls;
		Source.SetEnabled(false);
		CHECK(Observer.Count == Before && Observer.FocusCalls == Calls);
		Source.SetEnabled(true);
		CHECK(GetFocus() == Next.GetHandle() && Hook.Calls == 1);
		CHECK(Observer.FocusCalls == Calls);
	}
	Focus(Source);
	Hook.Lost = ReadDisabled;
	auto Prepared = Source.StaticClass().PrepareEdit(Source, std::array{ TPropertyAssignment{ "Enabled", false } });
	Prepared.Apply();
	CHECK(Prepared.WasPublished() && GetFocus() == Next.GetHandle() && !Source.GetEnabled());
	Source.SetEnabled(true);
	Focus(Source);
	Source.SetAction(TComponentRef<TAction>(Action));
	Hook.Lost = ReadDisabled;
	State("action-before");
	Action.SetEnabled(false);
	Actions.Update();
	State("action-disabled");
	CHECK(GetFocus() == Next.GetHandle());
	CHECK(!IsWindowEnabled(Source.GetHandle()));
	Action.SetEnabled(true);
	Actions.Update();
	State("action-enabled");
	Source.SetAction({});
	Focus(Source);
	OriginalFocus.SetEnabled(true);
	Hook.Lost = [&]
	{
		CHECK(!Panel.GetEnabled());
		VARIANT Value{};
		CHECK(SourceRaw->GetPropertyValue(UIA_IsEnabledPropertyId, &Value) == S_OK && Value.vt == VT_BOOL && Value.boolVal == VARIANT_FALSE);
		VariantClear(&Value);
	};
	Panel.SetEnabled(false);
	CHECK(GetFocus() == OriginalFocus.GetHandle());
	Panel.SetEnabled(true);
	Focus(Source);
	OriginalFocus.SetEnabled(false);
	Panel.SetEnabled(false);
	CHECK(GetFocus() == Root.GetHandle());
	Panel.SetEnabled(true);
	CHECK(GetFocus() == Root.GetHandle());
	Focus(Source);
	Hook.Lost = [&]
	{
		ReadDisabled();
		Source.SetEnabled(true);
	};
	Source.SetEnabled(false);
	CHECK(Source.GetEnabled() && IsWindowEnabled(Source.GetHandle()) && GetFocus() == Next.GetHandle());
	Focus(Source);
	Hook.Lost = [&]
	{
		ReadDisabled();
		Source.SetEnabled(true);
	};
	auto Reentrant = Source.StaticClass().PrepareEdit(Source, std::array{ TPropertyAssignment{ "Enabled", false } });
	CHECK(Throws<std::logic_error>(
			  [&]
			  {
				  Reentrant.Apply();
			  }) &&
		Reentrant.WasPublished());
	CHECK(Source.GetEnabled() && IsWindowEnabled(Source.GetHandle()) && GetFocus() == Next.GetHandle());
	Focus(Source);
	const auto RootFocus = GetFocus();
	const auto RootFocusCalls = Observer.FocusCalls;
	State("root-before");
	Root.SetEnabled(false);
	State("root-disabled");
	const auto DisabledFocus = GetFocus();
	CHECK(!DisabledFocus || DisabledFocus == RootFocus);
	CHECK(Observer.FocusCalls == RootFocusCalls);
	CHECK(GetActiveWindow() == Active);
	CHECK(GetCapture() == Capture);
	Root.SetEnabled(true);
	State("root-enabled");
	CHECK(GetFocus() == DisabledFocus);
	CHECK(Observer.FocusCalls == RootFocusCalls);
	CHECK(GetActiveWindow() == Active);
	CHECK(GetCapture() == Capture);
	Focus(Source);
	const auto Lease = Detail::TFormAccess::BeginNativeDialog(Root);
	const auto BlockedFocus = GetFocus();
	Source.SetEnabled(false);
	CHECK(!GetFocus() || GetFocus() == BlockedFocus);
	Source.SetEnabled(true);
	Detail::TFormAccess::EndNativeDialog(Lease);
	Focus(Source);
	const TComponentRef<TButton> WeakSource(Source);
	Hook.Lost = [&]
	{
		ReadDisabled();
		Panel.Erase(Source);
	};
	CHECK(Throws<std::logic_error>(
		[&]
		{
			Source.SetEnabled(false);
		}));
	CHECK(!WeakSource && GetFocus() == Next.GetHandle());
	CHECK(RemoveWindowSubclass(Root.GetHandle(), TDisabledFocusHook::Hook, 420));
	OriginalFocus.SetEnabled(true);
	OriginalOther.SetEnabled(true);
	Focus(OriginalFocus);
	Root.SetActionList({});
	Root.Erase(Panel);
	Access::Drain();
	CHECK(Root.GetControlCount() == Count && !Root.GetActionList() && Access::PendingCommands(Root) == 0);
	CHECK(GetFocus() == OriginalFocus.GetHandle() && GetActiveWindow() == Active && GetCapture() == Capture);
	CHECK(!App.GetLastException() && !App.GetLastDeferredFailure() && !Observer.Overflow);
	if (Failures == InitialFailures)
		std::puts(
			"DISABLED_FOCUS direct=1 prepared=1 action=1 ancestor=1 form_fallback=1 root_native=1 no_restore=1 blocked=1 reentrant_enable=1 reentrant_dispose=1 source_readable=1 exact_events=1 noop_quiet=1 cleanup=1");
}

void DisabledFocusHidden(TForm& Root, TButton& Child)
{
	TDisabledFocusObserver Observer;
	const auto InitialFailures = Failures;
	const ::DclTests::TDesktopBoundaryState DesktopBefore;
	const auto Active = GetActiveWindow(), Capture = GetCapture();
	CHECK(!IsWindowVisible(Root.GetHandle()));
	Child.SetEnabled(false);
	Child.SetEnabled(true);
	Root.SetEnabled(false);
	Root.SetEnabled(true);
	CHECK(Observer.FocusCalls == 0 && GetActiveWindow() == Active && GetCapture() == Capture);
	if (Failures == InitialFailures)
		std::puts("DISABLED_FOCUS_HIDDEN no_focus_call=1 no_activation=1");
}
