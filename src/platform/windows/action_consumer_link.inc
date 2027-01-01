namespace Detail
{
	TActionConsumerLink::TActionConsumerLink(TComponent& B, TComponentRef<TAction> A, const std::shared_ptr<TCommandViewConsumer>& V)
		: Binding(B)
		, Action(A)
		, Owner(V)
	{
	}

	TActionConsumerLink::~TActionConsumerLink() noexcept
	{
		TCommandLinkAccess::Unlink(*this);
	}

	TActionConsumerLink* TCommandLinkAccess::First(const TAction& A) noexcept
	{
		return A.Consumers_;
	}

	void TCommandLinkAccess::Link(TActionConsumerLink& L) noexcept
	{
		auto& A = *L.Action.Get();
		const auto V = L.Owner.lock();
		auto** At = &A.Consumers_;
		TActionConsumerLink* Previous = nullptr;
		while (*At)
		{
			const auto Other = (*At)->Owner.lock();
			if (V && (!Other || std::pair{ Other->Stage, Other->RegistrationOrder } > std::pair{ V->Stage, V->RegistrationOrder }))
				break;
			Previous = *At;
			At = &Previous->ActionNext;
		}
		L.ActionPrevious = Previous;
		L.ActionNext = *At;
		if (*At)
			(*At)->ActionPrevious = &L;
		*At = &L;
		if (V)
		{
			L.OwnerNext = V->ActionLinks;
			if (V->ActionLinks)
				V->ActionLinks->OwnerPrevious = &L;
			V->ActionLinks = &L;
		}
		L.LinkedAction = &A;
		L.Linked = true;
	}

	void TCommandLinkAccess::Unlink(TActionConsumerLink& L) noexcept
	{
		if (!L.Linked)
			return;
		{
			auto* A = L.LinkedAction;
			if (L.ActionPrevious)
				L.ActionPrevious->ActionNext = L.ActionNext;
			else
				A->Consumers_ = L.ActionNext;
			if (L.ActionNext)
				L.ActionNext->ActionPrevious = L.ActionPrevious;
		}
		if (auto V = L.Owner.lock())
		{
			if (L.OwnerPrevious)
				L.OwnerPrevious->OwnerNext = L.OwnerNext;
			else
				V->ActionLinks = L.OwnerNext;
			if (L.OwnerNext)
				L.OwnerNext->OwnerPrevious = L.OwnerPrevious;
		}
		L.ActionPrevious = nullptr;
		L.ActionNext = nullptr;
		L.OwnerPrevious = nullptr;
		L.OwnerNext = nullptr;
		L.LinkedAction = nullptr;
		L.Linked = false;
	}

	void TCommandLinkAccess::Detach(TCommandViewConsumer& V) noexcept
	{
		while (V.ActionLinks)
			Unlink(*V.ActionLinks);
	}

	void TCommandLinkAccess::Detach(TAction& A) noexcept
	{
		while (A.Consumers_)
			Unlink(*A.Consumers_);
	}

	TPreparedActionLink::TPreparedActionLink(
		TComponent& B, std::shared_ptr<TActionConsumerLink>& S, const std::shared_ptr<TCommandViewConsumer>& V, TComponentRef<TAction> A)
		: Binding(B)
		, Owner(V)
		, Slot(&S)
		, Before(S)
	{
		if (A)
		{
			if (Before && Before->Linked && Before->Action.GetIdentity() == A.GetIdentity() && Before->Owner.lock() == V)
				After = Before;
			else
				After = std::make_shared<TActionConsumerLink>(B, A, V);
		}
	}

	bool TPreparedActionLink::Current() const
	{
		return Binding && *Slot == (Published ? After : Before) && (!Owner || Owner->CommandControl()) && (!After || After->Action);
	}

	void TPreparedActionLink::Publish() const noexcept
	{
		if (Before == After)
		{
			Published = true;
			return;
		}
		if (Before)
			TCommandLinkAccess::Unlink(*Before);
		if (After)
			TCommandLinkAccess::Link(*After);
		*Slot = After;
		Published = true;
	}
}
