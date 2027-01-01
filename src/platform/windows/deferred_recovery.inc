namespace Detail
{
	void TCollectionAccess::ReportDeferred(TWinControl& C, std::exception_ptr Error) noexcept
	{
		C.Session_->ReportDeferred(
			std::move(Error), C.GetMode() == TCreationMode::Design ? TDeferredFailureSource::EditorPreview : TDeferredFailureSource::ControlViews);
	}

	bool TCollectionAccess::HasActiveBatch(const TWinControl& C)
	{
		if (C.GetClassIdentity().IsA(TTreeView::StaticIdentity()))
			return static_cast<const TTreeView&>(C).Tree_->Batch != 0;
		if (C.GetClassIdentity().IsA(TListView::StaticIdentity()))
			return static_cast<const TListView&>(C).List_->Batch != 0;
		return false;
	}

	bool TCollectionAccess::RedrawSuspended(const TWinControl& C)
	{
		if (C.GetClassIdentity().IsA(TTreeView::StaticIdentity()))
			return static_cast<const TTreeView&>(C).Tree_->RedrawDisabled;
		if (C.GetClassIdentity().IsA(TListView::StaticIdentity()))
			return static_cast<const TListView&>(C).List_->RedrawDisabled;
		return false;
	}

	TViewRetirement TDeferredAccess::Capture(TWinControl& C, TDeferredFailureSource Source)
	{
		const bool Command = Source != TDeferredFailureSource::EditorPreview && C.GetMode() == TCreationMode::Runtime &&
			((C.NativeOwner_ && C.NativeOwner_->HasCommandView()) || C.Kind_ == TWinControl::TNativeKind::Button);
		const bool Pending =
			C.DeferredRetired_ || (Command && ((C.NativeOwner_ && C.NativeOwner_->CommandRetired) || (C.Widget_ && C.Widget_->CommandRetired)));
		return { TComponentRef<TWinControl>(C), C.Handle_, C.NativeGeneration_, Source, C.NativePublished_ || Pending, Command };
	}

	void TDeferredAccess::Retire(const TViewRetirement& View) noexcept
	{
		auto* C = View.Control.Get();
		if (!C)
			return;
		if (C->Handle_ && C->NativePublished_ && (C->Handle_ != View.Window || C->NativeGeneration_ != View.NativeGeneration))
			return;
		TDeferredRetirementScope Retirement(*C->Session_);
		try
		{
			C->ReleaseHandle();
		}
		catch (...)
		{
			FatalNativeCleanup();
		}
		if (auto* Live = View.Control.Get())
		{
			Live->DeferredRetired_ = View.Published;
			Live->DeferredSource_ = View.Source;
			if (View.Command && View.Published)
			{
				if (Live->NativeOwner_)
					Live->NativeOwner_->CommandRetired = true;
				if (Live->Widget_)
					Live->Widget_->CommandRetired = true;
			}
		}
	}

	void TDeferredAccess::Retire(TWinControl& C, TDeferredFailureSource Source) noexcept
	{
		Retire(Capture(C, Source));
	}

	bool TDeferredAccess::PrepareRetry(TWinControl& C)
	{
		if (C.HandleAllocated())
			return true;
		if (!C.DeferredRetired_ || C.GetMode() != TCreationMode::Runtime || !C.GetParent() || !C.GetParent()->HandleAllocated() ||
			TCollectionAccess::HasActiveBatch(C))
			return false;
		const auto Retirement = Capture(C, C.DeferredSource_);
		try
		{
			C.Realize();
		}
		catch (...)
		{
			Retire(Retirement);
			throw;
		}
		return C.HandleAllocated();
	}

	bool TDeferredAccess::HasUnavailableView(TForm& Owner, TDeferredFailureSource Source)
	{
		Owner.GetContext().CheckThread();
		const auto& Session = *Owner.Session_;
		const auto Belongs = [&](TForm* Form)
		{
			if (!Form || !Form->HandleAllocated())
				return false;
			for (auto* Current = Form; Current; Current = Current->GetWindowOwnerReference().Get())
				if (Current == &Owner)
					return true;
			return false;
		};
		const auto Unavailable = [&](const TWinControl& Control)
		{
			auto* Form = Control.Design_ ? Control.Design_->Shell.Get() : TFormAccess::Physical(Control);
			if (!Belongs(Form))
				return false;
			return (Control.DeferredRetired_ && Control.DeferredSource_ == Source) ||
				(Source == TDeferredFailureSource::Layout && Control.NativeState_->Status == TLayoutStatus::Failed);
		};
		for (const auto& Weak : Session.Widgets)
			if (const auto State = Weak.lock())
				if (const auto* Control = State->Self.Get(); Control && Unavailable(*Control))
					return true;
		for (const auto& Weak : Session.NativeOwners)
			if (const auto State = Weak.lock())
				if (const auto* Control = State->Self.Get(); Control && Unavailable(*Control))
					return true;
		if (Source == TDeferredFailureSource::Layout)
			for (const auto& Weak : Session.Layouts)
				if (const auto State = Weak.lock())
					if (const auto* Control = State->Self.Get(); Control && Unavailable(*Control))
						return true;
		for (const auto& Weak : Session.Forms)
			if (const auto State = Weak.lock())
			{
				auto* Form = State->Self.Get();
				if (!Belongs(Form))
					continue;
				if (Unavailable(*Form))
					return true;
				if (Source == TDeferredFailureSource::CommandViews || Source == TDeferredFailureSource::Accelerators ||
					Source == TDeferredFailureSource::Menus || Source == TDeferredFailureSource::ToolBars ||
					Source == TDeferredFailureSource::Buttons)
				{
					const auto Commands = TCommandAccess::State(*Form);
					if (Commands->Failed)
						return true;
					if (Source == TDeferredFailureSource::Menus)
					{
						if (Commands->Main && (Commands->Main->Failed || Commands->Main->Unavailable))
							return true;
						for (const auto& Popup : Commands->Popups)
							if (const auto Menu = Popup.lock(); Menu && Menu->Source && (Menu->Failed || Menu->Unavailable))
								return true;
					}
				}
			}
		return false;
	}

	void TDeferredAccess::Recover(TNativeSession& S, TPumpFrame& Pump)
	{
		++S.DeferredRecoveryDepth;

		struct TDepth
		{
			TNativeSession& S;

			~TDepth()
			{
				--S.DeferredRecoveryDepth;
			}
		} Depth{ S };

		if (S.AutomaticRecovery())
		{
			const auto Recover = [&](const auto& State)
			{
				auto* C = State->Self.Get();
				if (!C || !C->DeferredRetired_ || C->DeferredRecoveryTurn_ == S.DeferredTurn)
					return;
				C->DeferredRecoveryTurn_ = S.DeferredTurn;
				TProjectionFailureScope Projection(C->DeferredSource_);
				const auto Source = C->DeferredSource_;
				try
				{
					PrepareRetry(*C);
				}
				catch (...)
				{
					S.ReportDeferred(std::current_exception(), Source);
				}
			};
			for (const auto& Stamp : Pump.Endpoints())
				if (!S.Error)
					if (auto* Form = Stamp.State->Self.Get(); Form && TFormAccess::Eligible(*Form))
					{
						auto* Root = TFormAccess::CommandRoot(*Form);
						const auto Commands = TCommandAccess::State(*Root);
						if (Commands && Commands->Failed && Commands->RecoveryTurn != S.DeferredTurn)
						{
							Commands->RecoveryAllowed = true;
							TCommandAccess::Update(Commands);
						}
						if (!S.Error)
							TCommandAccess::RecoverMenuStructure(Commands);
					}
			for (const auto& Stamp : Pump.Widgets())
				if (!S.Error && !Stamp.Window)
					Recover(Stamp.State);
			for (const auto& Stamp : Pump.Bars())
				if (!S.Error && !Stamp.Window)
					Recover(Stamp.State);
			for (const auto& Stamp : Pump.Endpoints())
				if (!S.Error && Stamp.Window)
					if (auto* F = Stamp.State->Self.Get(); F && F->GetHandle() == Stamp.Window)
						TLayoutAccess::RetryPending(*F);
			for (const auto& Stamp : Pump.Widgets())
				if (!S.Error && Stamp.Window)
					if (auto* C = Stamp.State->Self.Get(); C && C->GetHandle() == Stamp.Window)
						TLayoutAccess::RetryPending(*C);
			for (const auto& Stamp : Pump.Bars())
				if (!S.Error && Stamp.Window)
					if (auto* C = Stamp.State->Self.Get(); C && C->GetHandle() == Stamp.Window)
						TLayoutAccess::RetryPending(*C);
		}
		for (const auto& Stamp : Pump.Endpoints())
			if (!S.Error && Stamp.State->DeferredWork && Stamp.State->DeferredWorkTurn != S.DeferredTurn)
			{
				auto* Form = Stamp.State->Self.Get();
				if (!Form || !Stamp.Window || Form->GetHandle() != Stamp.Window)
					continue;
				Stamp.State->DeferredWorkTurn = S.DeferredTurn;
				Stamp.State->DeferredWork(*Form);
			}
	}
}
