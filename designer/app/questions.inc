void TDesignerShell::SetQuestionPhase(TQuestionPhase Phase, bool Retiring) noexcept
{
	const bool SuppressionChanged = (QuestionPhase_ == TQuestionPhase::Idle) != (Phase == TQuestionPhase::Idle);
	QuestionPhase_ = Phase;
	StatusDirty_ = true;
	if (!SuppressionChanged)
		return;
	DeferredProjection(TDeferredFailureSource::CommandViews,
		[&]
		{
			InvalidateCommandContext();
		});
	RestorePending_ = true;
	if (!Retiring && HandleAllocated() && Canvas_->IsViewActive())
		DeferredProjection(TDeferredFailureSource::Adornments,
			[&]
			{
				QueueAdornment();
			});
}

bool TDesignerShell::QuestionCurrent(std::uint64_t Serial) const
{
	return Self_ && HandleAllocated() && Session_ && Serial == QuestionSerial_ && SessionSerial_ == QuestionSessionSerial_ && QuestionSnapshot_ &&
		&QuestionSnapshot_.GetDocument() == &Session_->GetSnapshot().GetDocument();
}

void TDesignerShell::ScheduleQuestion()
{
	if (QuestionPhase_ != TQuestionPhase::Pending || QuestionQueued_ || QuestionRetryBlocked_ || Busy_ || NativeAdornmentWork_ || !Self_ ||
		!HandleAllocated() || GetNativePopupActive() || GetDialogActive())
		return;
	if (!PostMessageW(GetHandle(), QuestionMessage, static_cast<WPARAM>(QuestionSerial_), 0))
		throw std::system_error(GetLastError(), std::system_category(), "Designer question continuation");
	QuestionQueued_ = true;
}

void TDesignerShell::ShowQuestion(std::uint64_t Serial)
{
	TCommandScope Completion(*this);
	const auto Endpoint = Self_;
	const auto Complete = [&]
	{
		if (Serial != QuestionSerial_ || QuestionPhase_ != TQuestionPhase::Pending)
			return;
		if (!QuestionCurrent(Serial))
		{
			CancelTransition();
			DeferredProjection(TDeferredFailureSource::Status,
				[&]
				{
					Status(L"Question became obsolete; current document retained.");
				});
			return;
		}
		if (Busy_ || GetNativePopupActive() || GetDialogActive())
		{
			ScheduleQuestion();
			return;
		}
		PrepareDeferredSite(TDeferredPreparationSite::Question);
		const auto Self = Self_;
		TQuestionOptions Options;
		Options.Title = L"Direct Component Library Designer";
		Options.Instruction = L"Save changes before continuing?";
		Options.Content = SavedPath_.empty() ? L"The current form has unsaved changes." : L"The form has unsaved changes: " + SavedPath_.native();
		TQuestionResult Answer = TQuestionResult::Aborted;
		const auto Decision = QuestionDecision_;
		struct THandoff
		{
			TComponentRef<TDesignerShell> Shell;
			std::uint64_t Serial;
		};
		THandoff State{ Self, Serial };
		Detail::TDialogHandoffScope Handoff(
			*this,
			+[](void* Data) noexcept
			{
				auto& S = *static_cast<THandoff*>(Data);
				if (S.Shell && S.Shell.Get()->QuestionSerial_ == S.Serial)
					S.Shell.Get()->SetQuestionPhase(TQuestionPhase::Showing);
			},
			&State);
		try
		{
			TModalCommandScope Modal(*this);
			if (Decision)
				Detail::TDialogHandoffScope::Enter(*this);
			Answer = Decision ? Decision(Options) : AskSaveChanges(*this, Options);
		}
		catch (...)
		{
			if (Self && Serial == QuestionSerial_)
			{
				if (!Handoff.Entered())
				{
					SetQuestionPhase(TQuestionPhase::Pending);
					QuestionRetryBlocked_ = true;
				}
				else
					CancelTransition();
			}
			throw;
		}
		if (!Self)
			return;
		if (!QuestionCurrent(Serial))
		{
			if (Serial == QuestionSerial_)
				CancelTransition();
			return;
		}
		if (Answer == TQuestionResult::Cancel || Answer == TQuestionResult::Aborted)
		{
			CancelTransition();
			DeferredProjection(TDeferredFailureSource::Status,
				[&]
				{
					Status(L"Command cancelled; document retained.");
				});
			return;
		}
		TWork Work(*this);
		if (!AcceptPendingProperty())
		{
			CancelTransition();
			return;
		}
		if (!QuestionCurrent(Serial))
		{
			CancelTransition();
			DeferredProjection(TDeferredFailureSource::Status,
				[&]
				{
					Status(L"The document changed; current document retained.");
				});
			return;
		}
		if (Answer == TQuestionResult::DontSave)
		{
			FinishTransition();
			return;
		}
		if (Answer != TQuestionResult::Save)
		{
			CancelTransition();
			throw std::logic_error("Unknown question decision.");
		}
		SetQuestionPhase(TQuestionPhase::Saving);
		Save(false);
	};
	try
	{
		Complete();
	}
	catch (...)
	{
		if (Endpoint)
		{
			if (QuestionPhase_ == TQuestionPhase::Pending)
				QuestionRetryBlocked_ = true;
			else
				CancelTransition();
		}
		throw;
	}
}
