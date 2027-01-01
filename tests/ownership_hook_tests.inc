class THookOwner final : public TComponent
{
public:
	explicit THookOwner(TConstructionKey Key)
		: TComponent(Key)
	{
	}

	unsigned Prepared = 0, Added = 0, Removed = 0;
	bool Reject = false, Reenter = false;
	bool RejectRemoval = false, ReenterRemoval = false;
	unsigned RemovalPrepared = 0;

protected:
	void PrepareOwnedComponentAdoption(TComponent&) override
	{
		++Prepared;
		if (Reject)
			throw std::invalid_argument("Owned preparation rejected.");
		if (Reenter)
		{
			Reenter = false;
			Create<TComponent>();
		}
	}

	void OwnedComponentAdded(TComponent& C) noexcept override
	{
		++Added;
		CHECK(C.GetOwner() == this);
	}

	void PrepareOwnedComponentRemoval(TComponent& C) override
	{
		++RemovalPrepared;
		CHECK(C.GetOwner() == this);
		if (RejectRemoval)
			throw std::invalid_argument("Removal preparation rejected.");
		if (ReenterRemoval)
		{
			ReenterRemoval = false;
			Create<TComponent>();
		}
	}

	void OwnedComponentRemoved(TComponent& C) noexcept override
	{
		++Removed;
		CHECK(!C.GetOwner());
	}
};

void OwnershipHooks()
{
	TUiContext Ui;
	auto Owner = MakeComponent<THookOwner>(TConstructionContext(Ui));
	auto Child = MakeComponent<TComponent>(TConstructionContext(Ui));
	const auto Id = Child->GetIdentity();
	Owner->Reject = true;
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Owner->Adopt(std::move(Child));
		}));
	CHECK(Child && Child->GetIdentity() == Id && !Child->GetOwner() && Owner->GetComponentCount() == 0 && Owner->Prepared == 1 && Owner->Added == 0);
	Owner->Reject = false;
	Owner->Reenter = true;
	CHECK(Throws<std::logic_error>(
		[&]
		{
			Owner->Adopt(std::move(Child));
		}));
	CHECK(Child && !Child->GetOwner() && Owner->GetComponentCount() == 1 && Owner->Added == 1);
	auto& Result = Owner->Adopt(std::move(Child));
	CHECK(!Child && Result.GetIdentity() == Id && Owner->GetComponentCount() == 2 && Owner->Added == 2);
	auto Removed = Owner->Extract(Result);
	CHECK(Removed && Removed->GetIdentity() == Id && Owner->Removed == 1);
	Owner->Adopt(std::move(Removed));
	CHECK(!Removed && Owner->Added == 3);
	const auto Before = Owner->GetComponentCount();
	Owner->RejectRemoval = true;
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Owner->Erase(Result);
		}));
	CHECK(Result.GetOwner() == Owner.get() && Owner->GetComponentCount() == Before && Owner->Removed == 1);
	Owner->RejectRemoval = false;
	Owner->ReenterRemoval = true;
	CHECK(Throws<std::logic_error>(
		[&]
		{
			Owner->Extract(Result);
		}));
	CHECK(Result.GetOwner() == Owner.get() && Owner->GetComponentCount() == Before + 1 && Owner->Removed == 1);
	Removed = Owner->Extract(Result);
	CHECK(Removed.get() == &Result && !Result.GetOwner() && Owner->Removed == 2 && Owner->RemovalPrepared == 4);
}
