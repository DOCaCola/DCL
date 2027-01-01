class TPoolIdentityOwner final : public Dcl::Detail::TNativeCommandIdentityOwner
{
public:
	bool IdentityCurrent(const TComponent& Item, const TComponent& Root, const void*) const noexcept override
	{
		return Item.GetOwner() == &Root;
	}
};

void NativeCommandQuarantine()
{
	using TPool = Dcl::Detail::TNativeCommandIds;
	{
		Dcl::Detail::TNativeCommandDrain Drain;
		const auto Before = Drain.Sequence();
		{
			Dcl::Detail::TNativeCommandDrain::TNativeLoop Outer(Drain);
			Drain.ObserveEmpty();
			CHECK(Drain.Sequence() == Before);
			{
				Dcl::Detail::TNativeCommandDrain::TNativeLoop Inner(Drain);
				Drain.ObserveEmpty();
				CHECK(Drain.Sequence() == Before);
			}
			Drain.ObserveEmpty();
			CHECK(Drain.Sequence() == Before);
		}
		CHECK(Drain.Sequence() == Before);
		Drain.ObserveEmpty();
		CHECK(Drain.Sequence() == Before + 1);
	}
	TUiContext Ui;
	const TConstructionContext Context(Ui);
	std::uint64_t Sequence = 1;
	auto Root = MakeComponent<TComponent>(Context);
	auto Owner = std::make_shared<TPoolIdentityOwner>();
	TPool Pool(Root.get(), Sequence);
	auto& A = Root->Create<TComponent>();
	auto& B = Root->Create<TComponent>();
	auto& C = Root->Create<TComponent>();
	TPool::TReservation Initial(Pool);
	const auto AId = Initial.Resolve(A, *Root, Owner);
	Initial.Publish();
	Pool.Release(A.GetIdentity());
	TPool::TReservation BeforeDrain(Pool);
	const auto BId = BeforeDrain.Resolve(B, *Root, Owner);
	BeforeDrain.Publish();
	CHECK(AId != BId && !Pool.Matches(AId, A.GetIdentity()));
	++Sequence;
	TPool::TReservation AfterDrain(Pool);
	const auto CId = AfterDrain.Resolve(C, *Root, Owner);
	AfterDrain.Publish();
	CHECK(CId == AId && Pool.Matches(CId, C.GetIdentity()) && !Pool.Matches(AId, A.GetIdentity()));
	TPool::TReservation Candidate(Pool);
	Candidate.RetireRoot(Root->GetIdentity());
	++Sequence;
	auto& D = Root->Create<TComponent>();
	const auto DId = Candidate.Resolve(D, *Root, Owner);
	CHECK(DId != BId && DId != CId);
	Candidate.Publish();
	auto& E = Root->Create<TComponent>();
	TPool::TReservation StillHeld(Pool);
	const auto EId = StillHeld.Resolve(E, *Root, Owner);
	CHECK(EId != BId && EId != CId);
	StillHeld.Publish();
	++Sequence;
	auto& F = Root->Create<TComponent>();
	TPool::TReservation Released(Pool);
	const auto FId = Released.Resolve(F, *Root, Owner);
	CHECK(FId == BId || FId == CId);
	Released.Publish();
	auto& G = Root->Create<TComponent>();
	TPool::TReservation ExhaustedDuringPreparation(Pool);
	const auto UnpublishedId = ExhaustedDuringPreparation.Resolve(G, *Root, Owner);
	Sequence = UINT64_MAX;
	CHECK(!ExhaustedDuringPreparation.Current() && !Pool.Matches(UnpublishedId, G.GetIdentity()));
	TPool::TReservation Terminal(Pool);
	CHECK(Terminal.Resolve(F, *Root, Owner) == FId);
	CHECK(Throws<std::overflow_error>(
		[&]
		{
			Terminal.Resolve(G, *Root, Owner);
		}));
	Pool.Release(F.GetIdentity());
	CHECK(!Pool.Matches(FId, F.GetIdentity()));
	{
		std::uint64_t Drain = 1;
		auto From = MakeComponent<TTransactionOwner>(Context), To = MakeComponent<TTransactionOwner>(Context);
		auto& Item = From->Create<TComponent>();
		TPool Moving(From.get(), Drain);
		TPool::TReservation Original(Moving);
		const auto Id = Original.Resolve(Item, *From, Owner);
		Original.Publish();
		TPool::TReservation Transfer(Moving);
		CHECK(Transfer.Relocate(Item, *To, Owner) == Id);
		From->Move(Item, 0);
		CHECK(Moving.Matches(Id, Item.GetIdentity()));
		To->Move(Item, 0);
		Transfer.Publish();
		CHECK(Moving.Matches(Id, Item.GetIdentity()) && Item.GetOwner() == To.get());
		TPool::TReservation Departure(Moving);
		Departure.RetireItem(Item.GetIdentity());
		++Drain;
		Departure.Publish();
		auto& Replacement = To->Create<TComponent>();
		TPool::TReservation NewClaim(Moving);
		const auto ReplacementId = NewClaim.Resolve(Replacement, *To, Owner);
		CHECK(ReplacementId != Id);
		NewClaim.Publish();
		To->Erase(Replacement);
		++Drain;
		auto& Swept = To->Create<TComponent>();
		TPool::TReservation Sweep(Moving);
		const auto SweptId = Sweep.Resolve(Swept, *To, Owner);
		Sweep.Publish();
		CHECK(SweptId == Id && SweptId != ReplacementId);
		auto& NotYet = To->Create<TComponent>();
		TPool::TReservation HeldSweep(Moving);
		CHECK(HeldSweep.Resolve(NotYet, *To, Owner) != ReplacementId);
		HeldSweep.Publish();
		++Drain;
		auto& Reused = To->Create<TComponent>();
		TPool::TReservation ReuseSweep(Moving);
		CHECK(ReuseSweep.Resolve(Reused, *To, Owner) == ReplacementId);
		ReuseSweep.Publish();
	}
	{
		std::uint64_t Drain = 1;
		auto CapacityRoot = MakeComponent<TComponent>(Context);
		TPool Capacity(CapacityRoot.get(), Drain);
		TPool::TReservation Fill(Capacity);
		TComponent* First = nullptr;
		std::uint16_t FirstId = 0;
		for (unsigned I = 0; I < TPool::Count; ++I)
		{
			auto& Item = CapacityRoot->Create<TComponent>();
			const auto Id = Fill.Resolve(Item, *CapacityRoot, Owner);
			if (I == 0)
			{
				First = &Item;
				FirstId = Id;
			}
		}
		Fill.Publish();
		CHECK(Capacity.LiveCount() == TPool::Count);
		Capacity.Release(First->GetIdentity());
		auto& Extra = CapacityRoot->Create<TComponent>();
		TPool::TReservation Quarantined(Capacity);
		CHECK(Throws<std::overflow_error>(
			[&]
			{
				Quarantined.Resolve(Extra, *CapacityRoot, Owner);
			}));
		CHECK(Capacity.LiveCount() == TPool::Count - 1);
		++Drain;
		TPool::TReservation Reusable(Capacity);
		CHECK(Reusable.Resolve(Extra, *CapacityRoot, Owner) == FirstId);
		Reusable.Publish();
		CHECK(Capacity.LiveCount() == TPool::Count);
	}
#ifdef DCL_RUNTIME_INSTRUMENTED
	{
		std::uint64_t Drain = 1;
		auto CleanupRoot = MakeComponent<TComponent>(Context);
		auto& First = CleanupRoot->Create<TComponent>();
		auto& Last = CleanupRoot->Create<TComponent>();
		TPool Cleanup(CleanupRoot.get(), Drain);
		TPool::TReservation Fill(Cleanup);
		const auto FirstId = Fill.Resolve(First, *CleanupRoot, Owner), LastId = Fill.Resolve(Last, *CleanupRoot, Owner);
		Fill.Publish();
		Cleanup.AdvanceRevisionForTesting(UINT64_MAX - 2);
		Drain = UINT64_MAX;
		TPool::TReservation Remove(Cleanup);
		Remove.RetireItem(First.GetIdentity());
		CHECK(Remove.Current());
		Remove.Publish();
		CHECK(!Cleanup.Matches(FirstId, First.GetIdentity()) && Cleanup.Matches(LastId, Last.GetIdentity()) && Cleanup.Revision() == UINT64_MAX - 1);
		TPool::TReservation Final(Cleanup);
		Final.RetireRoot(CleanupRoot->GetIdentity());
		CHECK(Final.Current());
		Final.Publish();
		CHECK(Cleanup.LiveCount() == 0 && Cleanup.Revision() == UINT64_MAX);
		TPool::TReservation Refused(Cleanup);
		CHECK(Throws<std::overflow_error>(
			[&]
			{
				Refused.Resolve(First, *CleanupRoot, Owner);
			}));
		CHECK(Cleanup.LiveCount() == 0 && Cleanup.Revision() == UINT64_MAX);
	}
	std::puts("NATIVE_COMMAND_CLEANUP terminal_item=1 terminal_root=1 exhausted_drain=1 reserved_releases=1 allocation_refused=1 wrap=0");
#endif
	std::printf(
		"NATIVE_COMMAND_QUARANTINE release=1 no_reuse_before_drain=1 reuse_after_drain=1 candidate_release_stamped_at_publication=1 full_capacity=28672 sequence_exhaustion=1 same_binding_move=1 dead_owner_sweep=1 nested_native_hold=1 prepared_exhaustion=1\n");
}
