struct TAccessibleDisconnectCounts
{
	using A = Detail::TNativeAccessibilityTestAccess;
	inline static TAccessibleDisconnectCounts* Current = nullptr;

	struct TEntry
	{
		const void* Provider = nullptr;
		unsigned Count = 0, Ends = 0;
	};

	std::array<TEntry, 16> Entries{};
	bool Overflow = false;
	IRawElementProviderSimple& ReadProvider;
	bool ReadRequested = false;
	HRESULT ReadCode = E_PENDING;
	A::TObserver Previous = nullptr;

	explicit TAccessibleDisconnectCounts(IRawElementProviderSimple& Read)
		: ReadProvider(Read)
	{
		Current = this;
		Previous = A::Observe(Write);
	}

	~TAccessibleDisconnectCounts()
	{
		A::Observe(Previous);
		Current = nullptr;
	}

	static void Write(const A::TObservation& O) noexcept
	{
		auto& Self = *Current;
		const std::string_view Event = O.Event;
		if (Event == "disconnect-begin" || Event == "disconnect-end")
		{
			const auto Entry = std::find_if(Self.Entries.begin(), Self.Entries.end(),
				[&](const auto& E)
				{
					return !E.Provider || E.Provider == O.Canonical;
				});
			if (Entry == Self.Entries.end())
				Self.Overflow = true;
			else
			{
				Entry->Provider = O.Canonical;
				if (Event == "disconnect-begin")
					++Entry->Count;
				else
					++Entry->Ends;
			}
		}
		if (Self.Previous)
			Self.Previous(O);
		if (Event == "disconnect-begin" && O.Canonical == &Self.ReadProvider && !Self.ReadRequested)
		{
			Self.ReadRequested = true;
			VARIANT Name{};
			Self.ReadCode = Self.ReadProvider.GetPropertyValue(UIA_NamePropertyId, &Name);
			VariantClear(&Name);
		}
	}

	unsigned Count(const void* Provider) const
	{
		const auto Entry = std::find_if(Entries.begin(), Entries.end(),
			[&](const auto& E)
			{
				return E.Provider == Provider;
			});
		return Entry == Entries.end() ? 0 : Entry->Count;
	}

	unsigned EndCount(const void* Provider) const
	{
		const auto Entry = std::find_if(Entries.begin(), Entries.end(),
			[&](const auto& E)
			{
				return E.Provider == Provider;
			});
		return Entry == Entries.end() ? 0 : Entry->Ends;
	}
};

void AccessibilityDisposalPeerRead(bool RemoveSibling)
{
	using A = Detail::TNativeAccessibilityTestAccess;
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	Root->SetAccessibleName(TExplicitAccessibleText{ L"live ancestor" });
	auto State = std::make_shared<TAccessibleViewsState>();
	auto& Child = Root->Create<TAccessibleViewsControl>(State);
	Child.Parent = Root.get();
	Child.SetGeometry(TChildGeometry{ { 0, 0 }, 150, 60 });
	TButton* Victim = nullptr;
	if (RemoveSibling)
	{
		Victim = &Root->Create<TButton>();
		Victim->Parent = Root.get();
		Victim->Caption = L"victim";
	}
	RealizeHost(*Root, TDesktopPolicy::Hidden);
	auto Ancestor = NativeAccessibleRaw(*Root), ChildProvider = NativeAccessibleRaw(Child);
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> VictimProvider;
	TComponentRef<TComponent> VictimWeak;
	if (Victim)
	{
		VictimProvider = NativeAccessibleRaw(*Victim);
		VictimWeak = TComponentRef<TComponent>(*Victim);
	}
	TAccessibilityEventClient Listener(Child.GetHandle());
	CHECK(Listener.Code == S_OK);
	Child.SetAccessibleName(TExplicitAccessibleText{ L"read before disposal" });
	Listener.Wait(
		[](const auto& Events)
		{
			return std::any_of(Events.begin(), Events.end(),
				[](const auto& E)
				{
					return E.Kind == TAccessibleClientEvent::TKind::Property && E.Id == UIA_NamePropertyId;
				});
		});
	const TComponentRef<TForm> RootWeak(*Root);
	const TComponentRef<TAccessibleViewsControl> ChildWeak(Child);
	bool Read = false;
	State->OnRead = [&]
	{
		Read = true;
		CHECK(RootWeak && ChildWeak && RootWeak.Get()->IsApplicationReady());
		VARIANT Value{};
		const auto Code = Ancestor->GetPropertyValue(UIA_NamePropertyId, &Value);
		CHECK(Code == S_OK && Value.vt == VT_BSTR && Value.bstrVal &&
			std::wstring_view(Value.bstrVal, SysStringLen(Value.bstrVal)) == L"live ancestor");
		VariantClear(&Value);
		if (RemoveSibling)
		{
			RootWeak.Get()->Erase(*VictimWeak.Get());
			CHECK(!VictimWeak);
		}
	};
	{
		TAccessibleDisconnectCounts Counts(*ChildProvider.Get());
		TAccessibleDisconnectionGuard Guard;
		Root.reset();
		A::Drain();
		CHECK(Counts.ReadRequested);
		std::printf("ACCESSIBILITY_DISPOSAL_QUERY requested=%d hr=%08lx\n", Counts.ReadRequested, static_cast<unsigned long>(Counts.ReadCode));
		std::printf(
			"ACCESSIBILITY_DISPOSAL_OPERANDS sibling_removal=%d read=%d root_live=%d child_live=%d victim_live=%d root_begin=%u root_end=%u child_begin=%u child_end=%u victim_begin=%u victim_end=%u\n",
			RemoveSibling, Read, static_cast<bool>(RootWeak), static_cast<bool>(ChildWeak), static_cast<bool>(VictimWeak),
			Counts.Count(Ancestor.Get()), Counts.EndCount(Ancestor.Get()), Counts.Count(ChildProvider.Get()), Counts.EndCount(ChildProvider.Get()),
			Counts.Count(VictimProvider.Get()), Counts.EndCount(VictimProvider.Get()));
		CHECK(Read && !RootWeak && !ChildWeak);
		CHECK(!Counts.Overflow &&
			std::all_of(Counts.Entries.begin(), Counts.Entries.end(),
				[](const auto& E)
				{
					return E.Count <= 1;
				}));
		CHECK(Counts.Count(Ancestor.Get()) == 1 && Counts.Count(ChildProvider.Get()) == 1);
		if (VictimProvider)
			CHECK(Counts.Count(VictimProvider.Get()) == 1);
	}
	for (auto* Provider : { Ancestor.Get(), ChildProvider.Get(), VictimProvider.Get() })
		if (Provider)
		{
			VARIANT Value{};
			CHECK(Provider->GetPropertyValue(UIA_NamePropertyId, &Value) == UIA_E_ELEMENTNOTAVAILABLE && Value.vt == VT_EMPTY);
			VariantClear(&Value);
		}
	Listener.Close();
	CHECK(!App.GetLastException());
	std::printf("ACCESSIBILITY_DISPOSAL_PEER_READ ancestor_live=1 sibling_removal=%d disconnect_once=1\n", RemoveSibling);
}
