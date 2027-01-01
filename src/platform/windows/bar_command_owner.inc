namespace Detail
{
	std::shared_ptr<TNativeCommandIdentityOwner> TBarState::IdentityOwner() const
	{
		return Toolbar ? TBarAccess::State(*Self.Get()) : nullptr;
	}

	bool TBarState::IdentityCurrent(const TComponent& Item, const TComponent& Root, const void* Binding) const noexcept
	{
		if (!Toolbar || Self.Get() != &Root || Item.GetOwner() != &Root)
			return false;
		for (auto* C = Self.Get(); C; C = C->GetParent())
			if (auto* F = TControlAccess::Form(*C))
				return TCommandAccess::State(*F).get() == Binding;
		return false;
	}

	TWinControl* TBarState::CommandControl() const noexcept
	{
		return Toolbar ? Self.Get() : nullptr;
	}

	bool TBarState::UsesAction(TComponentId Id) const
	{
		auto* C = static_cast<TToolBar*>(CommandControl());
		if (!C)
			return false;
		for (std::size_t I = 0; I < C->GetItemCount(); ++I)
			if (C->GetItem(I).GetAction().GetIdentity() == Id)
				return true;
		return false;
	}

	bool TBarState::RelatedCommands(const std::shared_ptr<TFormCommands>& Commands) const
	{
		return CommandControl() && Form && TFormAccess::CommandRoot(*Form.Get()) == Commands->Form.Get();
	}

	void TBarState::ValidateActionList(const std::shared_ptr<TFormCommands>& Commands, TActionList* List) const
	{
		auto* C = static_cast<TToolBar*>(CommandControl());
		if (!C || ComponentCommandRoot(*C) != Commands->Form.Get())
			return;
		for (std::size_t I = 0; I < C->GetItemCount(); ++I)
			if (auto A = C->GetItem(I).GetAction(); A && !IncludesActionList(*Commands->Form.Get(), List, A.Get()->GetActionList().Get()))
				throw std::invalid_argument("Toolbar action is outside the replacement form action list.");
	}

	void TBarState::ValidateActionValue(TAction& A, int Index, bool Checked, std::span<const TComponentRef<TAction>> Peers) const
	{
		if (UsesAction(A.GetIdentity()))
			TBarAccess::ValidateItems(
				*static_cast<TToolBar*>(CommandControl()), nullptr, TToolBarButtonStyle::Push, false, -1, {}, &A, Index, Checked, false, Peers);
	}

	TCommandViewValues TBarState::CommandValues() const
	{
		return { Generation, InputMeaning, Window, 0 };
	}

	const char* TBarState::PreparationFailure() const noexcept
	{
		return "Bar preparation was superseded.";
	}

	void TBarState::ReserveCommand(const TPreparedCommandInvalidation& Plan)
	{
		TBarAccess::CounterCapacity(TBarAccess::State(*Self.Get())).Ordinary(2, Plan.InputMeaning ? 1u : 0u);
	}

	void TBarState::PrepareCommandRetirement(const TPreparedCommandInvalidation& Plan)
	{
		if (Plan.InputMeaning)
			TBarAccess::PrepareRetirement(TBarAccess::State(*Self.Get()));
	}

	void TBarState::InvalidateCommand(const TPreparedCommandInvalidation& Plan, bool Design)
	{
		if (Plan.InputMeaning || Plan.ChangedAction.GetIdentity() || !Plan.DepartingActions.empty() || Plan.LocalOwner.GetIdentity())
			TBarAccess::Advance(TBarAccess::State(*Self.Get()), false, Plan.InputMeaning);
		Dirty = true;
		if (Design)
			Failed = false;
	}

	bool TBarState::HasCommandProjection(const std::shared_ptr<TFormCommands>& Commands) const
	{
		auto* C = CommandControl();
		return C && (Dirty || CommandRetired) && (Window || CommandRetired) && ParentForm(*C) &&
			TFormAccess::CommandRoot(*ParentForm(*C)) == Commands->Form.Get();
	}

	void TBarState::ProjectCommand(const std::shared_ptr<TFormCommands>& Commands, TCommandViewProjection Projection)
	{
		auto* C = static_cast<TToolBar*>(CommandControl());
		if (!C)
			return;
		if (Projection == TCommandViewProjection::Design)
		{
			if ((Dirty || CommandRetired) && C->HandleAllocated())
				ProjectionSource(TDeferredFailureSource::ToolBars,
					[&]
					{
						TBarAccess::ToolBar(*C, TNativePublicationPurpose::SourceChange, TNativePresentationMode::Live);
					});
			return;
		}
		if (!HasCommandProjection(Commands) || (CommandRetired && (!C->GetParent() || !C->GetParent()->HandleAllocated())))
			return;
		TDeferredAccess::ProjectCommandView(*C, TDeferredFailureSource::ToolBars,
			[&]
			{
				if (CommandRetired)
				{
					C->Rebuild();
					CommandRetired = false;
				}
				else
					TBarAccess::ToolBar(*C, TNativePublicationPurpose::SourceChange, TNativePresentationMode::Live);
			});
	}

	void TBarState::RetireCommandProjection(const TPreparedCommandInvalidation*) noexcept
	{
		if (auto* Control = CommandControl())
			TDeferredAccess::Retire(*Control, TDeferredFailureSource::ToolBars);
	}
}
