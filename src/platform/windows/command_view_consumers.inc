namespace Detail
{
	TCommandViewSnapshot& CommandViews(TPreparedCommandInvalidation& P, TCommandViewStage S)
	{
		return S == TCommandViewStage::Compound ? P.CompoundViews : P.SingleViews;
	}

	const TCommandViewSnapshot& CommandViews(const TPreparedCommandInvalidation& P, TCommandViewStage S)
	{
		return S == TCommandViewStage::Compound ? P.CompoundViews : P.SingleViews;
	}

	template<class F>
	void VisitCommandViews(TNativeSession& Session, TCommandViewStage Stage, F&& Visit, std::optional<std::size_t> Limit = {})
	{
		if (Stage == TCommandViewStage::Compound)
		{
			const auto Count = Limit.value_or(Session.NativeOwners.size());
			for (std::size_t I = 0; I < Count && I < Session.NativeOwners.size(); ++I)
				if (auto Owner = Session.NativeOwners[I].lock())
					Visit(std::shared_ptr<TCommandViewConsumer>(Owner));
		}
		else
		{
			const auto Count = Limit.value_or(Session.SingleCommandViews.size());
			for (std::size_t I = 0; I < Count && I < Session.SingleCommandViews.size(); ++I)
				if (auto Owner = Session.SingleCommandViews[I].lock())
					Visit(std::shared_ptr<TCommandViewConsumer>(Owner));
		}
	}

	void TCommandAccess::UpdateShared(const std::shared_ptr<TFormCommands>& Commands, TUpdatedLists& Updated, TProjectionContext Context)
	{
		const auto Session = Commands->Session.lock();
		const auto First = Updated.size();
		const auto Add = [&](TComponentRef<TActionList> List)
		{
			if (List && ModuleCommand(*List.Get()) &&
				std::ranges::find(Updated, List.GetIdentity(), &TComponentRef<TActionList>::GetIdentity) == Updated.end())
				Updated.push_back(List);
		};
		Add(Commands->Actions);
		if (Commands->Main && Commands->Main->Source)
			CollectPopupActionLists(*Commands->Main->Source.Get(), Commands->Actions.Get(), Updated);
		for (auto Stage : { TCommandViewStage::Single, TCommandViewStage::Compound })
			VisitCommandViews(*Session, Stage,
				[&](const auto& V)
				{
					if (V->ActionLinks && V->RelatedCommands(Commands))
						for (auto* Link = V->ActionLinks; Link; Link = Link->OwnerNext)
							if (Link->Action)
								Add(Link->Action.Get()->GetActionList());
				});
		for (auto I = First; I < Updated.size(); ++I)
			if (auto* List = Updated[I].Get())
				UpdateActions(*List, Context);
	}

	TCommandViewSnapshot SnapshotCommandViews(TNativeSession& Session, TCommandViewStage Stage)
	{
		TCommandViewSnapshot Result;
		if (Stage == TCommandViewStage::Compound)
		{
			Result.reserve(Session.NativeOwners.size());
			for (const auto& W : Session.NativeOwners)
				Result.emplace_back(W);
		}
		else
			Result = Session.SingleCommandViews;
		return Result;
	}

	bool RelatedView(const TPreparedCommandInvalidation& P, const TCommandViewConsumer& V)
	{
		if (auto* List = P.DesignActions.Get())
			return TDesignConstruction::For(*List)->Related(V, *List);
		return P.State && V.RelatedCommands(P.State);
	}

	void CaptureCommandClaims(TPreparedCommandInvalidation& P, TCommandViewStage Stage)
	{
		for (const auto& W : CommandViews(P, Stage))
			if (auto V = W.lock(); V && RelatedView(P, *V) && P.Affects(*V))
				P.Claims.push_back({ V, V->CommandValues(), V->PreparationFailure() });
	}

	void PrepareCommandInvalidation(TPreparedCommandInvalidation& P, TCommandViewStage Stage)
	{
		const auto Session = P.State->Session.lock();
		if (!Session)
			return;
		bool Work = false;
		VisitCommandViews(*Session, Stage,
			[&](const auto& V)
			{
				if (V->RelatedCommands(P.State) && P.Affects(*V))
					Work = true;
			});
		if (!Work)
			return;
		CommandViews(P, Stage) = SnapshotCommandViews(*Session, Stage);
		CaptureCommandClaims(P, Stage);
		for (const auto& W : CommandViews(P, Stage))
			if (auto V = W.lock(); V && RelatedView(P, *V) && P.Affects(*V))
				V->ReserveCommand(P);
	}

	void PrepareCommandRetirement(const TPreparedCommandInvalidation& P, TCommandViewStage Stage)
	{
		for (const auto& Root : P.Roots)
			PrepareCommandRetirement(Root, Stage);
		if (!P.InputMeaning)
			return;
		for (const auto& W : CommandViews(P, Stage))
			if (auto V = W.lock(); V && P.State && V->RelatedCommands(P.State) && P.Affects(*V))
			{
				V->PrepareCommandRetirement(P);
				P.CheckCurrent();
			}
	}

	void InvalidateCommandViews(const TPreparedCommandInvalidation& P, TCommandViewStage Stage) noexcept
	{
		const auto Revision = P.State->Revision;
		for (const auto& W : CommandViews(P, Stage))
		{
			if (P.State->Revision != Revision || !P.State->Form)
				return;
			if (auto V = W.lock(); V && V->RelatedCommands(P.State) && P.Affects(*V))
				V->InvalidateCommand(P, false);
		}
	}

	void ValidateCommandActions(const std::shared_ptr<TFormCommands>& C, TActionList* List, TCommandViewStage Stage)
	{
		if (auto Session = C->Session.lock())
			VisitCommandViews(*Session, Stage,
				[&](const auto& V)
				{
					V->ValidateActionList(C, List);
				});
	}

	void ValidateControlAction(TAction& A, int Index, bool Checked, std::span<const TComponentRef<TAction>> Peers)
	{
		TCommandLinkAccess::Visit(A,
			[&](const auto& V)
			{
				V->ValidateActionValue(A, Index, Checked, Peers);
				return true;
			});
	}

	void ProjectCommandViews(const std::shared_ptr<TFormCommands>& C, TCommandViewStage Stage)
	{
		const auto Session = C->Session.lock();
		if (!Session)
			return;
		if (Stage == TCommandViewStage::Single)
		{
			bool Work = false;
			VisitCommandViews(*Session, Stage,
				[&](const auto& V)
				{
					if (V->HasCommandProjection(C))
						Work = true;
				});
			if (!Work)
				return;
		}
		const auto Snapshot = SnapshotCommandViews(*Session, Stage);
		for (const auto& W : Snapshot)
			if (auto V = W.lock())
				V->ProjectCommand(C, TCommandViewProjection::Runtime);
	}

	void ProjectPreparedButtons(const TPreparedCommandInvalidation& P) noexcept
	{
		const auto C = P.State;
		if (!C)
			return;
		const auto Revision = C->Revision, Epoch = C->Epoch;
		for (const auto& W : P.SingleViews)
		{
			if (!C->Form || C->Revision != Revision || C->Epoch != Epoch)
				return;
			if (auto V = W.lock(); V && V->RelatedCommands(C) && P.Affects(*V))
				V->ProjectCommand(C, TCommandViewProjection::Prepared);
		}
	}

	const char* PreparedViewFailure(const TPreparedCommandInvalidation& P)
	{
		for (const auto& Root : P.Roots)
			if (const auto* Failure = PreparedViewFailure(Root))
				return Failure;
		for (const auto& Claim : P.Claims)
			if (!Claim.Current())
				return Claim.Failure;
		return nullptr;
	}

	void CheckPreparedViews(const TPreparedCommandInvalidation& P)
	{
		if (const auto* Failure = PreparedViewFailure(P))
			throw std::logic_error(Failure);
	}

	bool PreparedViewsCurrent(const TPreparedCommandInvalidation& P)
	{
		return PreparedViewFailure(P) == nullptr;
	}

	void RetireCommandViews(const TPreparedCommandInvalidation& P) noexcept
	{
		for (const auto& Root : P.Roots)
			RetireCommandViews(Root);
		for (const auto Stage : { TCommandViewStage::Compound, TCommandViewStage::Single })
			for (const auto& W : CommandViews(P, Stage))
				if (auto V = W.lock(); V && RelatedView(P, *V))
					V->RetireCommandProjection(&P);
	}

	void RetireCommandViews(const std::shared_ptr<TFormCommands>& C) noexcept
	{
		if (!C)
			return;
		const auto Session = C->Session.lock();
		if (!Session)
			return;
		const auto CompoundCount = Session->NativeOwners.size(), SingleCount = Session->SingleCommandViews.size();
		for (const auto Stage : { TCommandViewStage::Compound, TCommandViewStage::Single })
			VisitCommandViews(
				*Session, Stage,
				[&](const auto& V)
				{
					if (V->RelatedCommands(C))
						V->RetireCommandProjection();
				},
				Stage == TCommandViewStage::Compound ? CompoundCount : SingleCount);
	}

}
