struct TScopedDisconnectionFixtureTag
{
};

unsigned ScopedEventCount(const TAccessiblePublicationTrace& Trace, std::string_view Name, TAccessiblePartId Part = 0)
{
	return static_cast<unsigned>(std::count_if(Trace.Entries().begin(), Trace.Entries().end(),
		[&](const auto& O)
		{
			return std::string_view(O.Event) == Name && O.Part == Part;
		}));
}

void AccessibilityScopedIsolation(bool OtherContext)
{
	using A = Detail::TNativeAccessibilityTestAccess;
	TNativeFixtureLease<TScopedDisconnectionFixtureTag> F;
	auto& Root = *F.Host();
	TUiContext Other;
	TApplication OtherApp(Other);
	auto Unrelated = MakeComponent<TForm>(TConstructionContext(OtherContext ? Other : F.Ui()));
	auto& List = Root.Create<TListBox>();
	List.Parent = &Root;
	List.SetItems(std::array<std::wstring_view, 2>{ L"old one", L"old two" }, 0);
	RealizeHost(Root, TDesktopPolicy::Hidden);
	RealizeHost(*Unrelated, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(List), OtherRaw = NativeAccessibleRaw(*Unrelated);
	const auto Obtained = ObtainListFragments(Raw);
	const auto Span = Detail::TListBoxAccessibilityAccess::Parts(List);
	const std::vector<TAccessiblePartId> Parts(Span.begin(), Span.end());
	TAccessiblePublicationTrace Trace(List.GetHandle());
	{
		Detail::TAccessiblePublicationBatch Batch(F.Ui());
		List.SetItems({});
		for (auto P : Parts)
			CHECK(ScopedEventCount(Trace, "disconnect", P) == 0);
		Unrelated->ReleaseHandle();
		A::Drain();
		for (auto P : Parts)
			CHECK(ScopedEventCount(Trace, "disconnect", P) == 0);
	}
	for (auto P : Parts)
		CHECK(ScopedEventCount(Trace, "disconnect", P) == 1);
	CHECK(!F.App().GetLastException() && !OtherApp.GetLastException());
	std::printf("ACCESSIBILITY_SCOPED_ISOLATION other_context=%d unchanged_until_root=1\n", OtherContext);
}

void AccessibilityScopedRetired(bool DeleteComponent)
{
	using A = Detail::TNativeAccessibilityTestAccess;
	TNativeFixtureLease<TScopedDisconnectionFixtureTag> F;
	auto& Root = *F.Host();
	auto& List = Root.Create<TListBox>();
	List.Parent = &Root;
	List.SetItems(std::array<std::wstring_view, 2>{ L"one", L"two" }, 0);
	RealizeHost(Root, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(List);
	const auto Obtained = ObtainListFragments(Raw);
	const auto Span = Detail::TListBoxAccessibilityAccess::Parts(List);
	const std::vector<TAccessiblePartId> Parts(Span.begin(), Span.end());
	TAccessiblePublicationTrace Trace(List.GetHandle());
	{
		Detail::TAccessiblePublicationBatch Batch(F.Ui());
		List.SetItems({});
		if (DeleteComponent)
		{
			Detail::TAccessibilityAccess::Retire(List);
			CHECK(!Detail::TAccessibilityAccess::Binding(List));
			Root.Erase(List);
		}
		else
			List.ReleaseHandle();
		for (auto P : Parts)
			CHECK(ScopedEventCount(Trace, "disconnect", P) == 1);
		CHECK(ScopedEventCount(Trace, "destroy-notify") == 1);
	}
	A::Drain();
	for (auto P : Parts)
		CHECK(ScopedEventCount(Trace, "disconnect", P) == 1);
	CHECK(!F.App().GetLastException());
	std::printf("ACCESSIBILITY_SCOPED_RETIRED component=%d detached_parts=1 notify_once=1\n", DeleteComponent);
}

struct TScopedReleaseProbe
{
	using A = Detail::TNativeAccessibilityTestAccess;
	inline static TScopedReleaseProbe* Current = nullptr;
	TWinControl& Target;
	const void* Provider;
	A::TObserver Previous;
	bool Fired = false;
	unsigned Actual = 0, Notifications = 0;
	std::exception_ptr Error;

	TScopedReleaseProbe(TWinControl& C, const void* P)
		: Target(C)
		, Provider(P)
		, Previous(A::Observe(Observe))
	{
		Current = this;
	}

	~TScopedReleaseProbe()
	{
		A::Observe(Previous);
		Current = nullptr;
	}

	static void Observe(const A::TObservation& O) noexcept
	{
		auto& S = *Current;
		if (S.Previous)
			S.Previous(O);
		const std::string_view Event = O.Event;
		if (Event == "disconnect" && O.Canonical == S.Provider)
			++S.Actual;
		if (Event == "destroy-notify")
			++S.Notifications;
		if (Event == "disconnect-reserved" && O.Canonical == S.Provider && !S.Fired)
		{
			S.Fired = true;
			try
			{
				S.Target.ReleaseHandle();
			}
			catch (...)
			{
				S.Error = std::current_exception();
			}
		}
	}
};

void AccessibilityScopedPreCallRelease()
{
	TNativeFixtureLease<TScopedDisconnectionFixtureTag> F;
	auto& Root = *F.Host();
	auto& Target = Root.Create<TPanel>();
	Target.Parent = &Root;
	RealizeHost(Root, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(Target);
	{
		TScopedReleaseProbe Probe(Target, Raw.Get());
		Target.ReleaseHandle();
		if (Probe.Error)
			std::rethrow_exception(Probe.Error);
		CHECK(Probe.Fired && Probe.Actual == 1 && Probe.Notifications == 1 && !Target.HandleAllocated());
	}
	Target.Realize();
	auto Replacement = NativeAccessibleRaw(Target);
	CHECK(Replacement.Get() != Raw.Get());
	VARIANT V{};
	CHECK(Raw->GetPropertyValue(UIA_NamePropertyId, &V) == UIA_E_ELEMENTNOTAVAILABLE);
	VariantClear(&V);
	std::puts("ACCESSIBILITY_SCOPED_PRECALL takeover=1 actual_disconnect=1 notification=1 replacement_distinct=1");
}

void AccessibilityScopedSimulatedInFlight()
{
	TNativeFixtureLease<TScopedDisconnectionFixtureTag> F;
	auto& Root = *F.Host();
	auto& Target = Root.Create<TPanel>();
	Target.Parent = &Root;
	RealizeHost(Root, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(Target);
	TAccessiblePublicationTrace Trace(Target.GetHandle());
	Detail::TNativeAccessibilityTestAccess::SimulateDisconnectionInFlight(
		*Raw.Get(),
		+[](void* Data)
		{
			static_cast<TPanel*>(Data)->ReleaseHandle();
		},
		&Target);
	CHECK(!Target.HandleAllocated());
	CHECK(ScopedEventCount(Trace, "disconnect") == 0 && ScopedEventCount(Trace, "destroy-notify") == 1);
	CHECK(ScopedEventCount(Trace, "disconnect-simulation-inflight") == 1 && ScopedEventCount(Trace, "disconnect-simulation-return") == 1);
	Detail::TNativeAccessibilityTestAccess::Drain();
	CHECK(ScopedEventCount(Trace, "disconnect") == 0 && !F.App().GetLastException());
	std::puts("ACCESSIBILITY_SCOPED_INFLIGHT simulated=1 actual_target_calls=0 notification=1 held_until_return=1");
}

struct TScopedLifecycleTrace
{
	using A = Detail::TNativeAccessibilityTestAccess;

	struct TEntry
	{
		const char* Event;
		HWND Window;
		const void* Provider;
		TAccessiblePartId Part;
		HRESULT Code;
		LRESULT Result;
	};

	inline static TScopedLifecycleTrace* Current = nullptr;
	A::TObserver Previous;
	std::array<TEntry, 256> Entries{};
	unsigned Size = 0;
	bool Overflow = false, Fired = false;
	const char* Trigger = nullptr;
	HWND TriggerWindow = nullptr;
	const void* TriggerProvider = nullptr;
	std::function<void()> Action;
	std::exception_ptr Error;

	TScopedLifecycleTrace()
		: Previous(A::Observe(Write))
	{
		Current = this;
	}

	~TScopedLifecycleTrace()
	{
		A::Observe(Previous);
		Current = nullptr;
	}

	static void Write(const A::TObservation& O) noexcept
	{
		auto& S = *Current;
		const std::string_view Event = O.Event;
		if (Event.starts_with("disconnect") || Event.starts_with("destroy") || Event.starts_with("window-disconnect"))
		{
			if (S.Size < S.Entries.size())
				S.Entries[S.Size++] = { O.Event, O.Window, O.Canonical, O.Part, O.Code, O.Result };
			else
				S.Overflow = true;
		}
		if (S.Previous)
			S.Previous(O);
		if (!S.Fired && S.Trigger && Event == S.Trigger && (!S.TriggerWindow || O.Window == S.TriggerWindow) &&
			(!S.TriggerProvider || O.Canonical == S.TriggerProvider))
		{
			S.Fired = true;
			try
			{
				S.Action();
			}
			catch (...)
			{
				S.Error = std::current_exception();
			}
		}
	}

	unsigned Count(std::string_view Event, const void* Provider = nullptr, HWND Window = nullptr) const
	{
		unsigned N = 0;
		for (unsigned I = 0; I < Size; ++I)
			if (Entries[I].Event == Event && (!Provider || Entries[I].Provider == Provider) && (!Window || Entries[I].Window == Window))
				++N;
		return N;
	}

	void Verify(const char* Case) const
	{
		CHECK(!Overflow && Fired && !Error);
		for (unsigned I = 0; I < Size; ++I)
		{
			const auto& E = Entries[I];
			const std::string_view Event = E.Event;
			std::printf("SCOPED_LIFECYCLE case=%s index=%u event=%s hwnd=%p provider=%p part=%llu hr=%08lx result=%lld\n", Case, I, E.Event, E.Window,
				E.Provider, static_cast<unsigned long long>(E.Part), static_cast<unsigned long>(E.Code), static_cast<long long>(E.Result));
			if (Event == "disconnect")
				CHECK(E.Code == S_OK && Count("disconnect", E.Provider) == 1);
			if (Event == "disconnect-refused" || Event == "disconnect-failure")
				CHECK(false);
			if (Event == "destroy-notify")
				CHECK(E.Result == 0);
		}
		if (Error)
			std::rethrow_exception(Error);
	}
};

void ScopedUnavailable(IRawElementProviderSimple& Raw)
{
	VARIANT Value{};
	const auto Code = Raw.GetPropertyValue(UIA_NamePropertyId, &Value);
	CHECK(Code == UIA_E_ELEMENTNOTAVAILABLE && Value.vt == VT_EMPTY);
	VariantClear(&Value);
}

void AccessibilityScopedComponentInvalidation(bool Ancestor)
{
	using A = Detail::TNativeAccessibilityTestAccess;
	TNativeFixtureLease<TScopedDisconnectionFixtureTag> F;
	auto& Root = *F.Host();
	auto& Parent = Root.Create<TPanel>();
	Parent.Parent = &Root;
	auto State = std::make_shared<TAccessibleViewsState>();
	auto& Child = Parent.Create<TAccessibleViewsControl>(State);
	Child.Parent = &Parent;
	RealizeHost(Root, TDesktopPolicy::Hidden);
	auto ParentRaw = NativeAccessibleRaw(Parent), Raw = NativeAccessibleRaw(Child);
	const TComponentRef<TPanel> ParentWeak(Parent);
	const TComponentRef<TAccessibleViewsControl> ChildWeak(Child);
	const auto Window = Child.GetHandle(), ParentWindow = Parent.GetHandle();
	bool Read = false;
	HRESULT ReadCode = E_PENDING;
	State->OnRead = [&]
	{
		Read = true;
		CHECK(ParentWeak && ChildWeak);
		if (Ancestor)
			Root.Erase(Parent);
		else
			Parent.Erase(Child);
		CHECK(!ChildWeak && static_cast<bool>(ParentWeak) == !Ancestor);
	};
	{
		TScopedLifecycleTrace Trace;
		Trace.Trigger = "disconnect-begin";
		Trace.TriggerProvider = Raw.Get();
		Trace.Action = [&]
		{
			VARIANT Value{};
			ReadCode = Raw->GetPropertyValue(UIA_NamePropertyId, &Value);
			VariantClear(&Value);
		};
		{
			TDispatchScope Dispatch(F.Ui());
			Child.ReleaseHandle();
		}
		A::Drain();
		Trace.Verify(Ancestor ? "ancestor-query-invalidation" : "self-query-invalidation");
		CHECK(Read && !ChildWeak && static_cast<bool>(ParentWeak) == !Ancestor);
		CHECK(Trace.Count("disconnect", Raw.Get()) == 1 && Trace.Count("destroy-notify", nullptr, Window) == 1);
		if (Ancestor)
			CHECK(Trace.Count("disconnect", ParentRaw.Get()) == 1 && Trace.Count("destroy-notify", nullptr, ParentWindow) == 1);
		else
			CHECK(Trace.Count("disconnect", ParentRaw.Get()) == 0 && Trace.Count("destroy-notify", nullptr, ParentWindow) == 0);
		std::printf(
			"ACCESSIBILITY_SCOPED_COMPONENT_INVALIDATION ancestor=%d pre_call_query=1 prohibited_query_mutation_robustness=1 read_hr=%08lx actual_inflight_certified=0\n",
			Ancestor, static_cast<unsigned long>(ReadCode));
	}
	ScopedUnavailable(*Raw.Get());
	if (Ancestor)
		ScopedUnavailable(*ParentRaw.Get());
	CHECK(!F.App().GetLastException());
}

void AccessibilityScopedOwnedReentry()
{
	using A = Detail::TNativeAccessibilityTestAccess;
	TNativeFixtureLease<TScopedDisconnectionFixtureTag> F;
	auto& Root = *F.Host();
	auto& Combo = Root.Create<TComboBox>();
	Combo.Parent = &Root;
	Combo.SetStyle(TComboBoxStyle::DropDown);
	Combo.SetItems(std::array<std::wstring_view, 2>{ L"A", L"B" }, 0);
	Combo.SetAccessibleName(TExplicitAccessibleText{ L"owned lifetime" });
	RealizeHost(Root, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(Combo);
	const auto Old = Detail::TComboAccessibilityAccess::State(Combo).Editor;
	CHECK(Old && !Old->Lifetime->DestroyNotificationCompleted.load());
	if (!Old)
		throw std::runtime_error("Captured Combo editor missing.");
	Microsoft::WRL::ComPtr<IRawElementProviderFragment> Fragment, First;
	CHECK(Raw.As(&Fragment) == S_OK && Fragment->Navigate(NavigateDirection_FirstChild, &First) == S_OK && First);
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> Editor;
	CHECK(First.As(&Editor) == S_OK && Editor);
	if (!Editor)
		throw std::runtime_error("Captured Combo editor provider missing.");
	VARIANT Handle{};
	CHECK(Editor->GetPropertyValue(UIA_NativeWindowHandlePropertyId, &Handle) == S_OK && Handle.vt == VT_I4 &&
		Handle.lVal == HandleToLong(Old->Window));
	VariantClear(&Handle);
	std::shared_ptr<Detail::TNativeAccessibleOwnedWindow> Replacement;
	{
		TScopedLifecycleTrace Trace;
		Trace.Trigger = "destroy-notify";
		Trace.TriggerWindow = Old->Window;
		Trace.Action = [&]
		{
			Combo.ReleaseHandle();
			CHECK(Old->Lifetime->DestroyNotificationCompleted.load());
			Combo.Realize();
			Replacement = Detail::TComboAccessibilityAccess::State(Combo).Editor;
			CHECK(Replacement && Replacement != Old && Replacement->Lifetime != Old->Lifetime &&
				!Replacement->Lifetime->DestroyNotificationCompleted.load());
		};
		Combo.ReleaseHandle();
		A::Drain();
		Trace.Verify("captured-owned-reentry");
		CHECK(Old->Lifetime->DestroyNotificationCompleted.load() && Replacement && Replacement != Old &&
			!Replacement->Lifetime->DestroyNotificationCompleted.load());
		CHECK(Trace.Count("destroy-notify", nullptr, Old->Window) == 1 && Trace.Count("disconnect", Editor.Get()) == 1);
		CHECK(Detail::TComboAccessibilityAccess::State(Combo).Editor == Replacement);
	}
	ScopedUnavailable(*Raw.Get());
	ScopedUnavailable(*Editor.Get());
	auto Fresh = NativeAccessibleRaw(Combo);
	CHECK(Fresh != Raw);
	VARIANT Name{};
	CHECK(Fresh->GetPropertyValue(UIA_NamePropertyId, &Name) == S_OK && Name.vt == VT_BSTR &&
		std::wstring_view(Name.bstrVal, SysStringLen(Name.bstrVal)) == L"owned lifetime");
	VariantClear(&Name);
	CHECK(!F.App().GetLastException());
	std::puts(
		"ACCESSIBILITY_SCOPED_OWNED_REENTRY null_return_reentry=1 captured_old_completed=1 replacement_distinct=1 replacement_uncompleted=1 actual_inflight_certified=0");
}

void AccessibilityScopedExternalDestruction()
{
	using A = Detail::TNativeAccessibilityTestAccess;
	TNativeFixtureLease<TScopedDisconnectionFixtureTag> F;
	auto& Root = *F.Host();
	auto& Target = Root.Create<TPanel>();
	Target.Parent = &Root;
	Target.SetAccessibleName(TExplicitAccessibleText{ L"external lifetime" });
	RealizeHost(Root, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(Target);
	const auto Capture = [&]
	{
		const auto Observed = A::PrepareObservedReference(
			Target, { TComponentRef<TComponent>(Target), 0 }, true, Detail::TNativeAccessiblePreparationPhase::AfterChange);
		const auto Source = Observed.Reference.Source.lock();
		CHECK(Source && Source->WindowLifetime);
		if (!Source || !Source->WindowLifetime)
			throw std::runtime_error("Established external window lifetime missing.");
		return Source->WindowLifetime;
	};
	const auto Window = Target.GetHandle();
	const auto Old = Capture();
	HRESULT ReadCode = E_PENDING;
	{
		TScopedLifecycleTrace Trace;
		Trace.Trigger = "disconnect-begin";
		Trace.TriggerProvider = Raw.Get();
		Trace.Action = [&]
		{
			VARIANT Value{};
			ReadCode = Raw->GetPropertyValue(UIA_NamePropertyId, &Value);
			VariantClear(&Value);
		};
		const auto Destroyed = ::DestroyWindow(Window);
		A::Drain();
		Trace.Verify("external-destroy-window");
		CHECK(Destroyed && !Target.HandleAllocated() && Old->DestroyNotificationCompleted.load());
		CHECK(Trace.Count("disconnect", Raw.Get()) == 1 && Trace.Count("destroy-notify", nullptr, Window) == 1);
		Target.Realize();
		auto Fresh = NativeAccessibleRaw(Target);
		const auto Replacement = Capture();
		CHECK(Replacement && Replacement != Old && !Replacement->DestroyNotificationCompleted.load() && Old->DestroyNotificationCompleted.load() &&
			Fresh != Raw);
		VARIANT Name{};
		CHECK(Fresh->GetPropertyValue(UIA_NamePropertyId, &Name) == S_OK && Name.vt == VT_BSTR &&
			std::wstring_view(Name.bstrVal, SysStringLen(Name.bstrVal)) == L"external lifetime");
		VariantClear(&Name);
		ScopedUnavailable(*Raw.Get());
		CHECK(Trace.Count("disconnect", Fresh.Get()) == 0);
		std::printf(
			"ACCESSIBILITY_SCOPED_EXTERNAL_DESTROY native_result=%d pre_call_read_hr=%08lx old_completed=1 replacement_distinct=1 replacement_uncompleted=1 numeric_hwnd_reuse_required=0\n",
			Destroyed, static_cast<unsigned long>(ReadCode));
	}
	CHECK(!F.App().GetLastException());
}

void AccessibilityScopedDisconnection()
{
	const auto Case = [](const char* Name, auto F)
	{
		Run(Name, F);
		if (Failures)
			throw TScenarioFailure{};
	};
	Case("scoped unrelated same context",
		[]
		{
			AccessibilityScopedIsolation(false);
		});
	Case("scoped unrelated other context",
		[]
		{
			AccessibilityScopedIsolation(true);
		});
	Case("scoped retired parts physical destruction",
		[]
		{
			AccessibilityScopedRetired(false);
		});
	Case("scoped detached component presentations",
		[]
		{
			AccessibilityScopedRetired(true);
		});
	Case("scoped pre-call synchronous release", AccessibilityScopedPreCallRelease);
	Case("scoped simulated in-flight release", AccessibilityScopedSimulatedInFlight);
	Case("scoped self invalidation query robustness",
		[]
		{
			AccessibilityScopedComponentInvalidation(false);
		});
	Case("scoped ancestor invalidation query robustness",
		[]
		{
			AccessibilityScopedComponentInvalidation(true);
		});
	Case("scoped captured owned teardown reentry", AccessibilityScopedOwnedReentry);
	Case("scoped external native destruction", AccessibilityScopedExternalDestruction);
}
