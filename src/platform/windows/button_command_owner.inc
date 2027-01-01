namespace Detail
{
	TWinControl* TWidgetState::CommandControl() const noexcept
	{
		return ButtonSource ? Self.Get() : nullptr;
	}

	bool TWidgetState::UsesAction(TComponentId Id) const
	{
		const auto* C = static_cast<TButtonControl*>(CommandControl());
		return C && C->GetAction().GetIdentity() == Id;
	}

	bool TWidgetState::RelatedCommands(const std::shared_ptr<TFormCommands>& Commands) const
	{
		auto* C = static_cast<TButtonControl*>(CommandControl());
		return C && C->GetAction().GetIdentity() && ParentForm(*C) && TFormAccess::CommandRoot(*ParentForm(*C)) == Commands->Form.Get();
	}

	void TWidgetState::ValidateActionList(const std::shared_ptr<TFormCommands>& Commands, TActionList* List) const
	{
		if (!List && Commands->Form.Get()->GetMode() == TCreationMode::Runtime)
			return;
		auto* C = static_cast<TButtonControl*>(CommandControl());
		if (!C || ComponentCommandRoot(*C) != Commands->Form.Get())
			return;
		if (auto A = C->GetAction(); A && !IncludesActionList(*Commands->Form.Get(), List, A.Get()->GetActionList().Get()))
			throw std::invalid_argument("Button action is outside the replacement form action list.");
	}

	void TWidgetState::ValidateActionValue(TAction& A, int, bool Checked, std::span<const TComponentRef<TAction>> Peers) const
	{
		if (auto* C = static_cast<TButtonControl*>(CommandControl()))
			TCheckAccess::ValidateActionValue(*C, A, Checked, Peers);
	}

	TCommandViewValues TWidgetState::CommandValues() const
	{
		const auto* C = Self.Get();
		return { Generation, 0, C ? C->GetHandle() : nullptr, C ? TNativeAccessibilityAccess::Generation(*C) : 0 };
	}

	const char* TWidgetState::PreparationFailure() const noexcept
	{
		return "Button preparation was superseded.";
	}

	void TWidgetState::ReserveCommand(const TPreparedCommandInvalidation& Plan)
	{
		TWidgetAccess::Reserve(*this, 2, Plan.InputMeaning ? 2u : 0u);
	}

	void TWidgetState::PrepareCommandRetirement(const TPreparedCommandInvalidation& Plan)
	{
		if (Plan.InputMeaning)
			TWidgetAccess::Purge(TWidgetAccess::State(*Self.Get()), Self.Get()->GetHandle(), Generation);
	}

	void TWidgetState::InvalidateCommand(const TPreparedCommandInvalidation& Plan, bool Design)
	{
		if (Plan.InputMeaning || Plan.ChangedAction.GetIdentity() || !Plan.DepartingActions.empty() || Plan.LocalOwner.GetIdentity())
		{
			if (Design)
				TButtonAccess::CommitRetirement(*static_cast<TButtonControl*>(Self.Get()), Plan.InputMeaning);
			else
				TWidgetAccess::Commit(*this, Plan.InputMeaning);
		}
		ButtonDirty = true;
	}

	bool TWidgetState::HasCommandProjection(const std::shared_ptr<TFormCommands>& Commands) const
	{
		auto* C = CommandControl();
		return C && (ButtonDirty || CommandRetired) && (C->HandleAllocated() || CommandRetired) && ParentForm(*C) &&
			TFormAccess::CommandRoot(*ParentForm(*C)) == Commands->Form.Get();
	}

	void TWidgetState::ProjectCommand(const std::shared_ptr<TFormCommands>& Commands, TCommandViewProjection Mode)
	{
		auto* C = static_cast<TButtonControl*>(CommandControl());
		if (!C)
			return;
		if (Mode == TCommandViewProjection::Prepared)
		{
			TButtonAccess::ProjectNoThrow(*C, TNativePublicationPurpose::SourceChange, TNativePresentationMode::Live);
			return;
		}
		if (!(ButtonDirty || CommandRetired))
			return;
		if (Mode == TCommandViewProjection::Design)
		{
			ProjectionSource(TDeferredFailureSource::Buttons,
				[&]
				{
					TButtonAccess::Project(*C, TNativePublicationPurpose::SourceChange, TNativePresentationMode::Live);
				});
			return;
		}
		if (!ParentForm(*C) || TFormAccess::CommandRoot(*ParentForm(*C)) != Commands->Form.Get() ||
			(CommandRetired && (!C->GetParent() || !C->GetParent()->HandleAllocated())))
			return;
		TDeferredAccess::ProjectCommandView(*C, TDeferredFailureSource::Buttons,
			[&]
			{
				if (CommandRetired)
				{
					C->Realize();
					CommandRetired = false;
				}
				TButtonAccess::Project(*C, TNativePublicationPurpose::SourceChange, TNativePresentationMode::Live);
			});
	}

	void TWidgetState::RetireCommandProjection(const TPreparedCommandInvalidation*) noexcept
	{
		if (auto* Control = CommandControl())
			TDeferredAccess::Retire(*Control, TDeferredFailureSource::Buttons);
	}
}
