Microsoft::WRL::ComPtr<IRawElementProviderFragment> AccessibleSelectedFragment(IRawElementProviderSimple&);

struct TAccessibleSameOwnerState
{
	std::array<unsigned, 3> Resolved{};
	bool NestedThird = false;
};

class TAccessibleSameOwnerAdapter final : public Detail::TNativeAccessibleSourceAdapter
{
public:
	TAccessibleSameOwnerAdapter(TMultipleSelectionFixture& C, std::shared_ptr<TAccessibleSameOwnerState> State)
		: Owner_(C)
		, State_(std::move(State))
	{
	}

	bool LocalMember(const Detail::TNativeAccessiblePresentationSource& Source, const TAccessibleReference& Reference) const override
	{
		return Reference.Owner.GetIdentity() == Owner_.GetIdentity() && Reference.Part == Source.RootPart;
	}

	Detail::TNativeAccessiblePresentationReference Resolve(
		const Detail::TNativeAccessiblePresentationSource& Source, const TAccessibleReference& Reference) const override
	{
		if (Reference.Owner.GetIdentity() != Owner_.GetIdentity())
			return TNativeAccessibleSourceAdapter::Resolve(Source, Reference);
		const auto Root = Source.Kind == Detail::TNativeAccessibleSourceKind::WindowRoot ? Source.shared_from_this() : Source.FragmentRoot.lock();
		if (!Root || !Root->Current())
			throw std::out_of_range("Same-owner source missing.");
		if (!Reference.Part)
			return { Root, 0 };
		const auto& Parts = Owner_.Get()->Parts;
		const auto Found = std::find(Parts.begin(), Parts.end(), Reference.Part);
		if (Found == Parts.end())
			throw std::out_of_range("Same-owner part missing.");
		++State_->Resolved[static_cast<std::size_t>(Found - Parts.begin())];
		if (State_->NestedThird && Reference.Part == Parts[2])
		{
			const auto Anchor = Detail::TNativeAccessibilityTestAccess::ChildSource(*Root, { Owner_, Parts[0] });
			return { Detail::TNativeAccessibilityTestAccess::ChildSource(*Anchor, Reference), Reference.Part };
		}
		return { Detail::TNativeAccessibilityTestAccess::ChildSource(*Root, Reference), Reference.Part };
	}

private:
	TComponentRef<TMultipleSelectionFixture> Owner_;
	std::shared_ptr<TAccessibleSameOwnerState> State_;
};

struct TAccessibleSameOwnerDisconnect
{
	using A = Detail::TNativeAccessibilityTestAccess;
	inline static TAccessibleSameOwnerDisconnect* Active = nullptr;
	A::TObserver Previous;
	TMultipleSelectionFixture& Owner;
	IRawElementProviderSimple& Raw;
	Microsoft::WRL::ComPtr<ISelectionProvider> Selection;
	Microsoft::WRL::ComPtr<IRawElementProviderFragment> Fragment;
	Microsoft::WRL::ComPtr<IAccessible> Legacy;
	HWND Window;
	bool Ran = false, Valid = false;

	explicit TAccessibleSameOwnerDisconnect(TMultipleSelectionFixture& C, IRawElementProviderSimple& P)
		: Owner(C)
		, Raw(P)
		, Window(C.GetHandle())
	{
		Selection = NativeAccessiblePattern<ISelectionProvider>(P, UIA_SelectionPatternId);
		CHECK(P.QueryInterface(IID_PPV_ARGS(&Fragment)) == S_OK && P.QueryInterface(IID_PPV_ARGS(&Legacy)) == S_OK);
		Active = this;
		Previous = A::Observe(Observe);
	}

	~TAccessibleSameOwnerDisconnect()
	{
		A::Observe(Previous);
		Active = nullptr;
	}

	static void Observe(const A::TObservation& O) noexcept
	{
		auto& S = *Active;
		if (S.Previous)
			S.Previous(O);
		if (S.Ran || O.Window != S.Window || std::string_view(O.Event) != "disconnect-begin")
			return;
		S.Ran = true;
		try
		{
			const auto Providers = A::ProviderResidue()[0];
			const auto Domains = A::DomainCount(S.Owner);
			VARIANT Value{};
			const auto Read = S.Raw.GetPropertyValue(UIA_NamePropertyId, &Value);
			VariantClear(&Value);
			SAFEARRAY* Items = nullptr;
			const auto Selection = S.Selection->GetSelection(&Items);
			Microsoft::WRL::ComPtr<IRawElementProviderFragment> Child;
			const auto Navigation = S.Fragment->Navigate(NavigateDirection_FirstChild, &Child);
			VARIANT Id{};
			Id.vt = VT_I4;
			Id.lVal = 1;
			Microsoft::WRL::ComPtr<IDispatch> Legacy;
			const auto Msaa = S.Legacy->get_accChild(Id, &Legacy);
			S.Valid = Read == S_OK && Selection == UIA_E_ELEMENTNOTAVAILABLE && !Items && Navigation == UIA_E_ELEMENTNOTAVAILABLE && !Child &&
				Msaa == CO_E_OBJNOTCONNECTED && !Legacy && A::ProviderResidue()[0] == Providers && A::DomainCount(S.Owner) == Domains;
			if (Items)
				SafeArrayDestroy(Items);
			std::printf("ACCESSIBILITY_SAME_OWNER_DISCONNECT read=%08lx selection=%08lx navigation=%08lx msaa=%08lx valid=%d\n",
				static_cast<unsigned long>(Read), static_cast<unsigned long>(Selection), static_cast<unsigned long>(Navigation),
				static_cast<unsigned long>(Msaa), S.Valid);
		}
		catch (...)
		{
			S.Valid = false;
		}
	}
};

struct TAccessibleSameOwnerTag
{
};

struct TAccessibleInitialFragmentProbe
{
	using A = Detail::TNativeAccessibilityTestAccess;
	inline static TAccessibleInitialFragmentProbe* Active = nullptr;
	A::TObserver Previous;
	TComponentId ParentIdentity;
	TMultipleSelectionFixture& Child;
	Microsoft::WRL::ComPtr<IRawElementProviderSimple> Raw;
	bool Fired = false, Failed = false;

	TAccessibleInitialFragmentProbe(TMultipleSelectionFixture& Parent, TMultipleSelectionFixture& C)
		: ParentIdentity(Parent.GetIdentity())
		, Child(C)
	{
		Active = this;
		Previous = A::Observe(Observe);
	}

	~TAccessibleInitialFragmentProbe()
	{
		A::Observe(Previous);
		Active = nullptr;
	}

	static void Observe(const A::TObservation& O) noexcept
	{
		auto& S = *Active;
		if (S.Previous)
			S.Previous(O);
		if (S.Fired || std::string_view(O.Event) != "source-read" || O.OwnerIdentity != S.ParentIdentity || O.Part)
			return;
		S.Fired = true;
		try
		{
			S.Raw = NativeAccessibleRaw(S.Child);
		}
		catch (...)
		{
			S.Failed = true;
		}
	}
};

void AccessibilitySameOwnerLazy()
{
	using Microsoft::WRL::ComPtr;
	using A = Detail::TNativeAccessibilityTestAccess;
	TNativeFixtureLease<TAccessibleSameOwnerTag> F;
	auto& Root = *F.Host();
	auto& C = Root.Create<TMultipleSelectionFixture>();
	C.Parent = &Root;
	C.Mask = 1;
	auto State = std::make_shared<TAccessibleSameOwnerState>();
	A::ConfigureSource(C, C, std::make_shared<const TAccessibleSameOwnerAdapter>(C, State));
	RealizeHost(Root, TDesktopPolicy::Hidden);
	const auto Before = A::ProviderResidue()[0];
	auto Raw = NativeAccessibleRaw(C);
	CHECK(A::DomainCount(C) == 1 && A::ProviderResidue()[0] == Before + 1 && !State->Resolved[1] && !State->Resolved[2]);
	auto Held = AccessibleSelectedFragment(*Raw.Get());
	const auto Identity = AccessibleItemRuntime(*Held.Get());
	CHECK(A::DomainCount(C) == 2 && !State->Resolved[1] && !State->Resolved[2]);
	ComPtr<IRawElementProviderFragment> Fragment, Parent;
	CHECK(Raw.As(&Fragment) == S_OK);
	CHECK(Held->Navigate(NavigateDirection_Parent, &Parent) == S_OK && Parent == Fragment);
	{
		TAccessiblePublicationTrace Trace(
			C.GetHandle(), nullptr,
			+[](const A::TObservation& O) noexcept
			{
				return std::string_view(O.Event) == "provider-created";
			});
		const auto Print = [&](const char* Phase)
		{
			std::printf("ACCESSIBILITY_SAME_OWNER_LISTENER phase=%s domains=%zu resolved=%u,%u,%u created=%zu\n", Phase, A::DomainCount(C),
				State->Resolved[0], State->Resolved[1], State->Resolved[2], Trace.Entries().size());
			for (const auto& E : Trace.Entries())
				std::printf("ACCESSIBILITY_SAME_OWNER_CREATED phase=%s part=%llu presentation=%llu\n", Phase, static_cast<unsigned long long>(E.Part),
					static_cast<unsigned long long>(E.Presentation));
		};
		Print("before-registration");
		TAccessibilityEventClient Client(C.GetHandle());
		CHECK(Client.Code == S_OK && UiaClientsAreListening());
		Print("after-registration");
		C.SetMask(5);
		Print("after-selection");
		CHECK(A::DomainCount(C) == 3 && !State->Resolved[1] && State->Resolved[2]);
		Client.Selection();
		CHECK(Client.Code == S_OK && Client.SelectedNames == std::vector<std::wstring>({ L"multi 0", L"multi 2" }));
		CHECK(AccessibleItemRuntime(*Held.Get()) == Identity);
		Client.Close();
	}
	ComPtr<IRawElementProviderFragment> Sibling, Back;
	CHECK(Held->Navigate(NavigateDirection_NextSibling, &Sibling) == S_OK && Sibling);
	CHECK(Sibling->Navigate(NavigateDirection_PreviousSibling, &Back) == S_OK && Back == Held);
	CHECK(A::DomainCount(C) == 4);
	auto& Nested = Root.Create<TMultipleSelectionFixture>();
	Nested.Parent = &Root;
	Nested.Mask = 4;
	auto NestedState = std::make_shared<TAccessibleSameOwnerState>();
	NestedState->NestedThird = true;
	A::ConfigureSource(Nested, Nested, std::make_shared<const TAccessibleSameOwnerAdapter>(Nested, NestedState));
	Nested.Realize();
	auto NestedRaw = NativeAccessibleRaw(Nested);
	CHECK(A::DomainCount(Nested) == 1);
	auto NestedHeld = AccessibleSelectedFragment(*NestedRaw.Get());
	const auto NestedIdentity = AccessibleItemRuntime(*NestedHeld.Get());
	CHECK(A::DomainCount(Nested) == 3 && !NestedState->Resolved[1]);
	ComPtr<IRawElementProviderFragmentRoot> NestedRoot;
	ComPtr<IRawElementProviderFragmentRoot> HeldRoot;
	CHECK(NestedRaw.As(&NestedRoot) == S_OK && NestedHeld->get_FragmentRoot(&HeldRoot) == S_OK && HeldRoot == NestedRoot);
	CHECK(AccessibleItemRuntime(*AccessibleSelectedFragment(*NestedRaw.Get()).Get()) == NestedIdentity && A::DomainCount(Nested) == 3);
	auto& Initial = Root.Create<TMultipleSelectionFixture>();
	Initial.Parent = &Root;
	Initial.Mask = 0;
	auto InitialState = std::make_shared<TAccessibleSameOwnerState>();
	A::ConfigureSource(Initial, Initial, std::make_shared<const TAccessibleSameOwnerAdapter>(Initial, InitialState));
	Initial.Realize();
	const auto BeforeFocus = GetFocus();
	SetFocus(Initial.GetHandle());
	CHECK(GetFocus() == Initial.GetHandle());
	auto InitialRaw = NativeAccessibleRaw(Initial);
	CHECK(A::DomainCount(Initial) == 2 && InitialState->Resolved[0] && !InitialState->Resolved[1] && !InitialState->Resolved[2]);
	ComPtr<IRawElementProviderFragmentRoot> InitialRoot;
	ComPtr<IRawElementProviderFragment> InitialFocused;
	CHECK(InitialRaw.As(&InitialRoot) == S_OK && InitialRoot->GetFocus(&InitialFocused) == S_OK && InitialFocused);
	ComPtr<IRawElementProviderFragment> InitialFragment, InitialFirst;
	CHECK(InitialRaw.As(&InitialFragment) == S_OK && InitialFragment->Navigate(NavigateDirection_FirstChild, &InitialFirst) == S_OK &&
		InitialFirst == InitialFocused);
	SetFocus(BeforeFocus);
	CHECK(GetFocus() == BeforeFocus);
	auto& Logical = Root.Create<TMultipleSelectionFixture>();
	Logical.Parent = &Root;
	Logical.Mask = 0;
	auto& Windowed = Root.Create<TMultipleSelectionFixture>();
	Windowed.Parent = &Logical;
	Windowed.Mask = 0;
	auto LogicalState = std::make_shared<TAccessibleSameOwnerState>(), WindowedState = std::make_shared<TAccessibleSameOwnerState>();
	A::ConfigureSource(Logical, Logical, std::make_shared<const TAccessibleSameOwnerAdapter>(Logical, LogicalState));
	A::ConfigureSource(
		Windowed, Windowed, std::make_shared<const TAccessibleSameOwnerAdapter>(Windowed, WindowedState), TComponentRef<TWinControl>(Logical));
	Logical.Realize();
	Windowed.Realize();
	{
		TAccessibleInitialFragmentProbe Probe(Logical, Windowed);
		auto LogicalRaw = NativeAccessibleRaw(Logical);
		CHECK(Probe.Fired && !Probe.Failed && Probe.Raw && A::DomainCount(Logical) == 1 && A::DomainCount(Windowed) == 1);
		ComPtr<IRawElementProviderFragmentRoot> LogicalRoot, ChildRoot;
		ComPtr<IRawElementProviderFragment> ChildFragment;
		CHECK(LogicalRaw.As(&LogicalRoot) == S_OK && Probe.Raw.As(&ChildFragment) == S_OK);
		CHECK(ChildFragment->get_FragmentRoot(&ChildRoot) == S_OK && ChildRoot == LogicalRoot);
	}
	auto& Quiet = Root.Create<TMultipleSelectionFixture>();
	Quiet.Parent = &Root;
	Quiet.Mask = 4;
	auto QuietState = std::make_shared<TAccessibleSameOwnerState>();
	QuietState->NestedThird = true;
	A::ConfigureSource(Quiet, Quiet, std::make_shared<const TAccessibleSameOwnerAdapter>(Quiet, QuietState));
	Quiet.Realize();
	auto QuietRaw = NativeAccessibleRaw(Quiet);
	CHECK(A::DomainCount(Quiet) == 1 && !QuietState->Resolved[1]);
	{
		TAccessibleDisconnectionGuard Guard;
		TAccessibleSameOwnerDisconnect Probe(Quiet, *QuietRaw.Get());
		Root.Erase(Quiet);
		CHECK(Probe.Ran && Probe.Valid);
	}
	CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
	std::puts(
		"ACCESSIBILITY_SAME_OWNER_LAZY root_only=1 quiet_selected_absent=1 named_domain=1 held_identity=1 listener_named_only=1 parent_sibling=1 nested_anchor=1 initial_focus_candidate=1 initial_fragment_candidate=1 disconnect_no_creation=1");
}
