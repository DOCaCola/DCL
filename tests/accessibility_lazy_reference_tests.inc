struct TAccessibleLazyReferencesTag
{
};

struct TAccessibleLazyDisconnectProbe
{
	using A = Detail::TNativeAccessibilityTestAccess;
	inline static TAccessibleLazyDisconnectProbe* Active = nullptr;
	A::TObserver Previous = nullptr;
	TWinControl& Host;
	TPanel& Unbound;
	TAccessibleViewsControl& Child;
	TAccessibleViewsState& State;
	IRawElementProviderSimple& Raw;
	Microsoft::WRL::ComPtr<ISelectionProvider> Selection;
	Microsoft::WRL::ComPtr<IRawElementProviderFragment> Fragment;
	Microsoft::WRL::ComPtr<IAccessible> Legacy;
	Detail::TNativeAccessibleObservedReference Invocation;
	HWND Window;
	bool Ran = false, Failed = false, NoCreation = false, PreparationQuiet = false, NativeRefusal = false;
	HRESULT ExistingCode = E_PENDING, SelectionCode = E_PENDING, NavigationCode = E_PENDING, LegacyCode = E_PENDING;

	TAccessibleLazyDisconnectProbe(TWinControl& H, TPanel& U, TAccessibleViewsControl& C, TAccessibleViewsState& S, IRawElementProviderSimple& P)
		: Host(H)
		, Unbound(U)
		, Child(C)
		, State(S)
		, Raw(P)
		, Window(H.GetHandle())
	{
		Selection = NativeAccessiblePattern<ISelectionProvider>(P, UIA_SelectionPatternId);
		CHECK(P.QueryInterface(IID_PPV_ARGS(&Fragment)) == S_OK && P.QueryInterface(IID_PPV_ARGS(&Legacy)) == S_OK);
		Invocation = A::PrepareObservedReference(H, { TComponentRef<TComponent>(H), 0 }, true);
		Active = this;
		Previous = A::Observe(Observe);
	}

	~TAccessibleLazyDisconnectProbe()
	{
		A::Observe(Previous);
		Active = nullptr;
	}

	static void Observe(const A::TObservation& O) noexcept
	{
		auto& P = *Active;
		if (P.Previous)
			P.Previous(O);
		if (P.Ran || O.Window != P.Window || std::string_view(O.Event) != "disconnect-begin")
			return;
		P.Ran = true;
		try
		{
			const auto Providers = A::ProviderResidue()[0], Factories = P.State.Factories;
			Microsoft::WRL::ComPtr<IAccessible> NativeLegacy;
			const auto Msaa = AccessibleObjectFromWindow(P.Unbound.GetHandle(), static_cast<DWORD>(OBJID_CLIENT), IID_PPV_ARGS(&NativeLegacy));
			Microsoft::WRL::ComPtr<IRawElementProviderSimple> NativeRaw;
			const auto NativeProvider = NativeLegacy ? NativeLegacy.As(&NativeRaw) : E_POINTER;
			P.NativeRefusal = Msaa == S_OK && NativeLegacy && NativeProvider == E_NOINTERFACE && A::DomainCount(P.Unbound) == 0;
			std::printf("ACCESSIBILITY_DISCONNECT_CLIENT msaa=%08lx raw_provider=%08lx native_fallback=%d\n", static_cast<unsigned long>(Msaa),
				static_cast<unsigned long>(NativeProvider), P.NativeRefusal);
			VARIANT Name{};
			P.ExistingCode = P.Raw.GetPropertyValue(UIA_NamePropertyId, &Name);
			VariantClear(&Name);
			SAFEARRAY* Items = nullptr;
			P.SelectionCode = P.Selection->GetSelection(&Items);
			if (Items)
			{
				P.Failed = true;
				SafeArrayDestroy(Items);
			}
			Microsoft::WRL::ComPtr<IRawElementProviderFragment> Child;
			P.NavigationCode = P.Fragment->Navigate(NavigateDirection_FirstChild, &Child);
			if (Child)
				P.Failed = true;
			VARIANT Id{};
			Id.vt = VT_I4;
			Id.lVal = 1;
			Microsoft::WRL::ComPtr<IDispatch> LegacyChild;
			P.LegacyCode = P.Legacy->get_accChild(Id, &LegacyChild);
			if (LegacyChild)
				P.Failed = true;
			const auto Prepared = A::PrepareObservedReference(P.Host, { TComponentRef<TComponent>(P.Child), 0 }, true);
			P.PreparationQuiet = Prepared.Reference.Source.expired();
			A::CompleteInvocation(P.Invocation);
			P.NoCreation = P.State.Factories == Factories && Factories == 0 && A::DomainCount(P.Child) == 0 &&
				!Detail::TAccessibilityAccess::Peer(P.Child) && A::ProviderResidue()[0] == Providers;
		}
		catch (...)
		{
			P.Failed = true;
		}
	}
};

struct TAccessibleLazyDisconnectTag
{
};

void AccessibilityLazyDisconnect()
{
	using A = Detail::TNativeAccessibilityTestAccess;
	TNativeFixtureLease<TAccessibleLazyDisconnectTag> F;
	auto& Root = *F.Host();
	auto State = std::make_shared<TAccessibleViewsState>();
	auto& C = Root.Create<TAccessibleViewsControl>(State);
	auto& Host = Root.Create<TAccessibleAuxiliaryHost>(C, State, true, 0, true);
	Host.Parent = &Root;
	auto& Unbound = Root.Create<TPanel>();
	Unbound.Parent = &Root;
	RealizeHost(Root, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(Host);
	CHECK(A::DomainCount(Unbound) == 0 && Detail::TAccessibilityAccess::Ready(Unbound) && IsWindow(Unbound.GetHandle()));
	CHECK(State->Factories == 0 && A::DomainCount(C) == 0 && !Detail::TAccessibilityAccess::Peer(C));
	{
		TAccessibleDisconnectionGuard Guard;
		TAccessibleLazyDisconnectProbe Probe(Host, Unbound, C, *State, *Raw.Get());
		Root.Erase(Host);
		CHECK(Probe.Ran && !Probe.Failed && Probe.NoCreation && Probe.PreparationQuiet && Probe.NativeRefusal);
		CHECK(Probe.ExistingCode == S_OK && Probe.SelectionCode == UIA_E_ELEMENTNOTAVAILABLE && Probe.NavigationCode == UIA_E_ELEMENTNOTAVAILABLE &&
			Probe.LegacyCode == CO_E_OBJNOTCONNECTED);
		std::printf(
			"ACCESSIBILITY_LAZY_DISCONNECT ran=%d existing=%08lx selection=%08lx navigation=%08lx msaa=%08lx no_creation=%d helpers_quiet=%d native_client_refusal=%d\n",
			Probe.Ran, static_cast<unsigned long>(Probe.ExistingCode), static_cast<unsigned long>(Probe.SelectionCode),
			static_cast<unsigned long>(Probe.NavigationCode), static_cast<unsigned long>(Probe.LegacyCode), Probe.NoCreation, Probe.PreparationQuiet,
			Probe.NativeRefusal);
	}
	Root.Erase(C);
	CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
}
