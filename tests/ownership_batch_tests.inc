class TBatchOwner final : public TComponent
{
public:
	explicit TBatchOwner(TConstructionKey Key)
		: TComponent(Key)
	{
	}

	std::array<TComponentId, 16> Prepared{}, Notified{};
	unsigned PrepareCount = 0, NotifyCount = 0;
	int RejectAt = -1;
	std::function<void()> Reenter;

	void Batch(std::span<const TComponentRef<TComponent>> Targets)
	{
		EraseOwnedComponents(Targets);
	}

protected:
	void PrepareOwnedComponentRemoval(TComponent& C) override
	{
		Prepared[PrepareCount++] = C.GetIdentity();
		if (RejectAt >= 0 && PrepareCount == static_cast<unsigned>(RejectAt))
			throw std::invalid_argument("Batch preparation refused.");
		if (Reenter)
		{
			auto Work = std::move(Reenter);
			Reenter = {};
			Work();
		}
	}

	void OwnedComponentRemoved(TComponent& C) noexcept override
	{
		CHECK(!C.GetOwner());
		Notified[NotifyCount++] = C.GetIdentity();
	}
};

void OwnershipBatch()
{
	{
		TUiContext Ui;
		TTrace Trace;
		auto Owner = MakeComponent<TBatchOwner>(TConstructionContext(Ui));
		auto& A = Owner->Create<TProbe>(Trace, 1);
		auto& B = Owner->Create<TProbe>(Trace, 2);
		auto& C = Owner->Create<TProbe>(Trace, 3);
		const std::array Targets{ TComponentRef<TComponent>(C), TComponentRef<TComponent>(A) };
		const auto AId = A.GetIdentity(), CId = C.GetIdentity();
		Trace.Watched[0] = Targets[0];
		Trace.Watched[1] = Targets[1];
		Trace.CheckInvalidation = true;
		Owner->Batch(Targets);
		CHECK(Owner->GetComponentCount() == 1 && &Owner->GetComponent(0) == &B && !Targets[0] && !Targets[1]);
		CHECK(Owner->PrepareCount == 2 && Owner->NotifyCount == 2 && Owner->Prepared[0] == CId && Owner->Prepared[1] == AId &&
			Owner->Notified[0] == CId && Owner->Notified[1] == AId);
		CHECK(Trace.DestructionCount == 2 && Trace.DestructionOrder[0] == 3 && Trace.DestructionOrder[1] == 1);
		Trace.CheckInvalidation = false;
	}
	for (unsigned Kind = 0; Kind < 4; ++Kind)
	{
		TUiContext Ui;
		auto Owner = MakeComponent<TBatchOwner>(TConstructionContext(Ui));
		auto& A = Owner->Create<TComponent>();
		auto& B = Owner->Create<TComponent>();
		const std::array Targets{ TComponentRef<TComponent>(A), TComponentRef<TComponent>(B) };
		if (Kind == 0)
		{
			Owner->RejectAt = 2;
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Owner->Batch(Targets);
				}));
			CHECK(Owner->GetComponentCount() == 2 && Targets[0] && Targets[1] && Owner->NotifyCount == 0);
			Owner->RejectAt = -1;
			Owner->PrepareCount = 0;
			Owner->Batch(Targets);
			CHECK(!Targets[0] && !Targets[1]);
		}
		else
		{
			if (Kind == 1)
				Owner->Reenter = [&]
				{
					Owner->Erase(B);
				};
			if (Kind == 2)
				Owner->Reenter = [&]
				{
					Owner->Create<TComponent>();
				};
			if (Kind == 3)
				Owner->Reenter = [&]
				{
					Owner.reset();
				};
			const TComponentRef<TBatchOwner> Ref(*Owner);
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Owner->Batch(Targets);
				}));
			if (Kind == 1)
				CHECK(Ref && Targets[0] && !Targets[1] && Owner->GetComponentCount() == 1);
			if (Kind == 2)
				CHECK(Ref && Targets[0] && Targets[1] && Owner->GetComponentCount() == 3 && Owner->NotifyCount == 0);
			if (Kind == 3)
				CHECK(!Ref && !Targets[0] && !Targets[1]);
		}
	}
	{
		TUiContext Ui;
		auto Owner = MakeComponent<TBatchOwner>(TConstructionContext(Ui));
		auto& A = Owner->Create<TComponent>();
		const std::array Targets{ TComponentRef<TComponent>(A), TComponentRef<TComponent>(A) };
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				Owner->Batch(Targets);
			}));
		CHECK(Owner->GetComponentCount() == 1 && Owner->PrepareCount == 0);
	}
}
