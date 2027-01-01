class TTransactionOwner final : public TComponent
{
public:
	explicit TTransactionOwner(TConstructionKey Key)
		: TComponent(Key)
	{
	}

	unsigned Prepared = 0, Published = 0, Completed = 0;
	bool Refuse = false, Stale = false;
	std::function<void()> OnPrepare, OnComplete, OnCurrent;
	mutable std::function<void()> OnValidateAdoption, OnValidateRemoval;

	void Move(TComponent& Child, std::size_t Position)
	{
		MoveOwnedComponent(Child, Position);
	}

	void Insert(TComponentPtr<TComponent>&& Child, std::size_t Position)
	{
		AdoptOwnedComponentAt(std::move(Child), Position);
	}

	void Batch(std::span<const TComponentRef<TComponent>> Children)
	{
		EraseOwnedComponents(Children);
	}

protected:
	void PrepareOwnedComponentAdoption(TComponent&) override
	{
		if (Refuse)
			throw std::invalid_argument("Ownership destination refused.");
	}

	void ValidatePreparedOwnedComponentAdoption(const TComponent&) const override
	{
		if (OnValidateAdoption)
		{
			auto Work = std::move(OnValidateAdoption);
			OnValidateAdoption = {};
			Work();
		}
	}

	void ValidatePreparedOwnedComponentRemoval(const TComponent&) const override
	{
		if (OnValidateRemoval)
		{
			auto Work = std::move(OnValidateRemoval);
			OnValidateRemoval = {};
			Work();
		}
	}

	struct TChange final : TPreparedOwnershipChange
	{
		TComponentRef<TTransactionOwner> Owner;
		TComponent* Destination;
		TComponentRef<TTransactionOwner> DestinationOwner;
		std::vector<TComponentRef<TComponent>> Children;
		std::size_t Position;

		TChange(TTransactionOwner& O, const TOwnershipChange& C)
			: Owner(O)
			, Destination(C.Destination)
			, Children(C.Components.begin(), C.Components.end())
			, Position(C.Position)
		{
			if (auto* D = dynamic_cast<TTransactionOwner*>(Destination))
				DestinationOwner = TComponentRef<TTransactionOwner>(*D);
		}

		bool IsCurrent() const override
		{
			if (Owner && Owner.Get()->OnCurrent)
			{
				auto Work = std::move(Owner.Get()->OnCurrent);
				Owner.Get()->OnCurrent = {};
				Work();
			}
			return Owner && !Owner.Get()->Stale && (!DestinationOwner.GetIdentity() || (DestinationOwner && !DestinationOwner.Get()->Stale));
		}

		void Publish() noexcept override
		{
			++Owner.Get()->Published;
			for (const auto& C : Children)
				CHECK(C && C.Get()->GetOwner() == Destination);
			if (Destination)
				CHECK(&Destination->GetComponent(Position) == Children.front().Get());
		}

		void Complete() override
		{
			++Owner.Get()->Completed;
			if (Owner.Get()->OnComplete)
			{
				auto Work = std::move(Owner.Get()->OnComplete);
				Owner.Get()->OnComplete = {};
				Work();
			}
		}
	};

	std::unique_ptr<TPreparedOwnershipChange> PrepareOwnershipChange(const TOwnershipChange& Change) override
	{
		++Prepared;
		if (Refuse)
			throw std::invalid_argument("Ownership transaction refused.");
		auto Result = std::make_unique<TChange>(*this, Change);
		if (OnPrepare)
		{
			auto Work = std::move(OnPrepare);
			OnPrepare = {};
			Work();
		}
		return Result;
	}
};

void OwnershipTransactions()
{
	{
		TUiContext Ui;
		const TConstructionContext Context(Ui);
		auto A = MakeComponent<TTransactionOwner>(Context), B = MakeComponent<TTransactionOwner>(Context);
		auto& First = A->Create<TComponent>();
		First.Name = "first";
		auto& Second = A->Create<TComponent>();
		Second.Name = "second";
		const auto Identity = First.GetIdentity();
		A->Move(First, 1);
		CHECK(&A->GetComponent(0) == &Second && &A->GetComponent(1) == &First && First.GetIdentity() == Identity);
		const auto Before = A->Completed;
		A->Move(First, 1);
		CHECK(A->Completed == Before);
		B->Move(First, 0);
		CHECK(First.GetOwner() == B.get() && First.GetIdentity() == Identity && A->GetComponentCount() == 1 && B->GetComponentCount() == 1);
		CHECK(A->Published == 4 && A->Completed == 4 && B->Published == 0 && B->Completed == 0);
		auto Pending = MakeComponent<TComponent>(Context);
		auto* Address = Pending.get();
		B->Insert(std::move(Pending), 0);
		CHECK(!Pending && &B->GetComponent(0) == Address && &B->GetComponent(1) == &First);
		auto Detached = B->Extract(First);
		CHECK(Detached.get() == &First && !First.GetOwner() && B->Completed == 2);
		A->Adopt(std::move(Detached));
		CHECK(First.GetOwner() == A.get());
		B->Refuse = true;
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				B->Move(First, 0);
			}));
		CHECK(First.GetOwner() == A.get() && A->GetComponentCount() == 2 && B->GetComponentCount() == 1);
		B->Refuse = false;
		B->Stale = true;
		CHECK(Throws<std::logic_error>(
			[&]
			{
				B->Move(First, 0);
			}));
		CHECK(First.GetOwner() == A.get() && B->Published == 2);
		B->Stale = false;
		CHECK(Throws<std::out_of_range>(
			[&]
			{
				B->Move(First, 9);
			}));
		Address->Name = "first";
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				B->Move(First, 0);
			}));
		Address->Name = "other";
		auto& Nested = A->Create<TTransactionOwner>();
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				Nested.Move(*A, 0);
			}));
		auto Design = MakeComponent<TTransactionOwner>(TConstructionContext(Ui, TConstructionMode::Design()));
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				Design->Move(First, 0);
			}));
		const std::array Targets{ TComponentRef<TComponent>(Second), TComponentRef<TComponent>(First) };
		const auto Completed = A->Completed;
		A->Batch(Targets);
		CHECK(A->Completed == Completed + 1 && !Targets[0] && !Targets[1] && A->GetComponentCount() == 1);
	}
	for (unsigned Boundary = 0; Boundary < 3; ++Boundary)
	{
		TUiContext Ui;
		const TConstructionContext Context(Ui);
		auto Owner = MakeComponent<TTransactionOwner>(Context);
		auto Child = MakeComponent<TComponent>(Context);
		const TComponentRef<TComponent> Ref(*Child);
		if (Boundary == 0)
		{
			Owner->OnPrepare = [&]
			{
				Owner->Create<TComponent>();
			};
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Owner->Adopt(std::move(Child));
				}));
			CHECK(Child && Ref && !Ref.Get()->GetOwner() && Owner->GetComponentCount() == 1);
		}
		else if (Boundary == 1)
		{
			Owner->OnComplete = [&]
			{
				Owner->Erase(*Ref.Get());
			};
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Owner->Adopt(std::move(Child));
				}));
			CHECK(!Child && !Ref && Owner->GetComponentCount() == 0);
		}
		else
		{
			Owner->OnComplete = [&]
			{
				Owner.reset();
			};
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Owner->Adopt(std::move(Child));
				}));
			CHECK(!Child && !Ref && !Owner);
		}
	}
	for (unsigned Boundary = 0; Boundary < 4; ++Boundary)
	{
		TUiContext Ui;
		const TConstructionContext Context(Ui);
		auto Source = MakeComponent<TTransactionOwner>(Context), Other = MakeComponent<TTransactionOwner>(Context);
		auto& Child = Source->Create<TTransactionOwner>();
		auto& Ancestor = Other->Create<TTransactionOwner>();
		auto& Destination = Ancestor.Create<TTransactionOwner>();
		const auto Published = Source->Published;
		const auto Reparent = [&]
		{
			Child.Move(Ancestor, 0);
		};
		if (Boundary == 0)
			Source->OnPrepare = Reparent;
		else if (Boundary == 1)
			Source->OnValidateRemoval = Reparent;
		else if (Boundary == 2)
			Destination.OnValidateAdoption = Reparent;
		else
			Source->OnCurrent = Reparent;
		const bool Refused = Throws<std::invalid_argument>(
			[&]
			{
				Destination.Move(Child, 0);
			});
		std::printf("OWNERSHIP_FINAL_MOVE boundary=%u refused=%d source_children=%zu destination_children=%zu inner_owner=%d published=%u/%u%c",
			Boundary, Refused, Source->GetComponentCount(), Destination.GetComponentCount(), Ancestor.GetOwner() == &Child, Source->Published,
			Published, 10);
		CHECK(Refused && Child.GetOwner() == Source.get() && Ancestor.GetOwner() == &Child && Destination.GetOwner() == &Ancestor);
		CHECK(Source->GetComponentCount() == 1 && Destination.GetComponentCount() == 0 && Other->GetComponentCount() == 0 &&
			Source->Published == Published);
	}
	for (unsigned Boundary = 0; Boundary < 3; ++Boundary)
	{
		TUiContext Ui;
		const TConstructionContext Context(Ui);
		auto Owner = MakeComponent<TTransactionOwner>(Context);
		auto& Sibling = Owner->Create<TComponent>();
		Sibling.Name = "before";
		auto Child = MakeComponent<TComponent>(Context);
		Child->Name = "candidate";
		const auto* Address = Child.get();
		const auto Published = Owner->Published;
		const auto Rename = [&]
		{
			Sibling.Name = "candidate";
		};
		if (Boundary == 0)
			Owner->OnPrepare = Rename;
		else if (Boundary == 1)
			Owner->OnValidateAdoption = Rename;
		else
			Owner->OnCurrent = Rename;
		const bool Refused = Throws<std::invalid_argument>(
			[&]
			{
				Owner->Adopt(std::move(Child));
			});
		std::printf("OWNERSHIP_FINAL_ADOPT boundary=%u refused=%d caller_owned=%d sibling_renamed=%d published=%u/%u%c", Boundary, Refused,
			Child.get() == Address && !Child->GetOwner(), Sibling.GetName() == "candidate", Owner->Published, Published, 10);
		CHECK(Refused && Child.get() == Address && !Child->GetOwner() && Owner->GetComponentCount() == 1 && Sibling.GetName() == "candidate" &&
			Owner->Published == Published);
	}
	{
		TUiContext Ui;
		const TConstructionContext Context(Ui);
		auto Other = MakeComponent<TTransactionOwner>(Context), Child = MakeComponent<TTransactionOwner>(Context);
		auto& Ancestor = Other->Create<TTransactionOwner>();
		auto& Destination = Ancestor.Create<TTransactionOwner>();
		Destination.OnPrepare = [&]
		{
			Child->Move(Ancestor, 0);
		};
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				Destination.Adopt(std::move(Child));
			}));
		CHECK(Child && !Child->GetOwner() && Ancestor.GetOwner() == Child.get() && Destination.GetOwner() == &Ancestor &&
			Destination.GetComponentCount() == 0);
	}
	std::printf(
		"OWNERSHIP_FINAL_VALIDATION ancestor_reparent=1 late_name=1 legacy_hooks=1 current_hook=1 outer_unchanged=1 inner_preserved=1 caller_owns_refused_adoption=1%c",
		10);
	std::printf(
		"OWNERSHIP_TRANSACTION atomic_move=1 positioned_adoption=1 same_identity=1 no_op=1 refusal=1 batch_once=1 completion_disposal_refused=1\n");
}
