struct TAccessiblePagesUnrealizedScaleTag
{
};

void CheckPageScalePeers(TPageControl& Pages, const char* Phase, std::span<const TComponentRef<TTabSheet>> Allowed = {})
{
	using A = Detail::TNativeAccessibilityTestAccess;
	std::size_t Peers = 0, Domains = 0, Unexpected = 0;
	for (std::size_t I = 0; I < Pages.GetPageCount(); ++I)
	{
		auto& Page = Pages.GetPage(I);
		const auto Peer = Detail::TAccessibilityAccess::Peer(Page) != nullptr;
		const auto Count = A::DomainCount(Page);
		Peers += Peer;
		Domains += Count;
		if ((Peer || Count) &&
			std::none_of(Allowed.begin(), Allowed.end(),
				[&](const auto& Ref)
				{
					return Ref.GetIdentity() == Page.GetIdentity();
				}))
			++Unexpected;
	}
	std::printf("ACCESSIBILITY_PAGES_REALIZED_SPARSE phase=%s pages=%zu peers=%zu domains=%zu allowed=%zu unexpected=%zu\n", Phase,
		Pages.GetPageCount(), Peers, Domains, Allowed.size(), Unexpected);
	CHECK(Peers <= Allowed.size() && Domains == Peers && !Unexpected);
}

struct TPageRetiredOwnerProof
{
	using A = Detail::TNativeAccessibilityTestAccess;
	inline static TPageRetiredOwnerProof* Current = nullptr;
	TComponentRef<TTabSheet> Target;
	TComponentRef<TPageControl> Parent;
	HWND Window;
	TAccessiblePartId Header;
	unsigned Reads = 0, Events = 0, DisconnectDepth = 0, Creations = 0;
	A::TObserver Previous = nullptr;

	TPageRetiredOwnerProof(TPageControl& Owner, TTabSheet& Sheet)
		: Target(Sheet)
		, Parent(Owner)
		, Window(Owner.GetHandle())
		, Header(Detail::TPageAccessibilityAccess::Header(Sheet))
	{
		Current = this;
		Previous = A::Observe(Observe);
	}

	~TPageRetiredOwnerProof()
	{
		A::Observe(Previous);
		Current = nullptr;
		std::printf(
			"ACCESSIBILITY_PAGES_RETIRED_OWNER reads=%u events=%u disconnect_creations=%u depth=%u\n", Reads, Events, Creations, DisconnectDepth);
		CHECK(!Reads && !Events && !Creations && !DisconnectDepth);
	}

	static void Observe(const A::TObservation& O) noexcept
	{
		auto& State = *Current;
		const std::string_view Event(O.Event);
		if (Event == "disconnect-begin")
			++State.DisconnectDepth;
		if (Event == "provider-created" && State.DisconnectDepth)
			++State.Creations;
		if (Event == "disconnect-end")
			--State.DisconnectDepth;
		const auto* Sheet = State.Target.Get();
		const bool Detached = !Sheet || Sheet->GetOwner() != State.Parent.Get() || Sheet->GetPageControl().Get() != State.Parent.Get();
		if (Detached && Event == "source-read" && O.OwnerIdentity == State.Target.GetIdentity())
			++State.Reads;
		if (Detached && O.Window == State.Window && O.Part == State.Header && O.Code == S_OK &&
			(Event == "automation-raised" || Event == "property-raised" || Event == "structure-raised"))
			++State.Events;
		if (State.Previous)
			State.Previous(O);
	}
};

struct TAccessiblePagesSparseTag
{
};
