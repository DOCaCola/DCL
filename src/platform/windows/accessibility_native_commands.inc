namespace Detail
{
	bool TNativeAccessibilityAccess::PublicationActive(const std::weak_ptr<TNativeSession>& Weak) noexcept
	{
		const auto S = Weak.lock();
		return S && TAccessibilityAccess::PublicationActive(S->Context);
	}

	void TNativeAccessibilityAccess::DrainAfterPublication(const std::weak_ptr<TNativeSession>& Weak) noexcept
	{
		if (const auto S = Weak.lock())
			TAccessibilityAccess::AfterPublication(S->Context, Drain);
	}

	std::uint64_t TNativeAccessibilityTestAccess::InputGeneration(const TWinControl& C)
	{
		return TNativeAccessibilityAccess::CaptureSource(*const_cast<TWinControl*>(&C)).Input;
	}

	bool TNativeAccessibilityAccess::InputAllowed(const TWinControl& C)
	{
		C.GetContext().CheckThread();
		return Ready(C) && TFormAccess::Input(C) && TCollectionAccess::InputActive(C);
	}

	bool TNativeAccessibilityAccess::CanFocus(const TWinControl& C)
	{
		if (C.GetMode() != TCreationMode::Runtime || !InputAllowed(C))
			return false;
		for (auto* Control = static_cast<const TControl*>(&C); Control; Control = Control->GetParent())
			if (!Control->GetVisible() || !Control->GetEnabled())
				return false;
		const auto Window = C.GetHandle();
		if (!IsWindowVisible(Window))
			return false;
		for (auto Current = Window;;)
		{
			if (!IsWindowEnabled(Current))
				return false;
			if (!(GetWindowLongPtrW(Current, GWL_STYLE) & WS_CHILD))
				break;
			Current = ::GetParent(Current);
		}
		return true;
	}

	bool TNativeAccessibilityAccess::FocusAllowed(const TWinControl& C)
	{
		return CanFocus(C) && GetFocus() == C.GetHandle();
	}

	void TNativeAccessibilityAccess::FocusNative(TWinControl& C, HWND Window)
	{
		TFormAccess::Focus(C, Window);
	}

	void TNativeAccessibilityAccess::FocusLost(TWinControl& C)
	{
		if (const auto& State = C.NativeState_->AccessibilityWindow)
		{
			if (State->FocusGeneration == UINT64_MAX)
				throw std::overflow_error("Accessible native focus generation exhausted.");
			++State->FocusGeneration;
		}
	}

	std::shared_ptr<TNativeAccessibleWindowLifetime>& TNativeAccessibilityAccess::WindowState(TWinControl& C)
	{
		C.GetContext().CheckThread();
		return C.NativeState_->AccessibilityWindow;
	}

	std::shared_ptr<TNativeAccessiblePresentationSource>& TNativeAccessibilityAccess::SourceState(TWinControl& C)
	{
		C.GetContext().CheckThread();
		return C.NativeState_->AccessibilitySource;
	}

	std::optional<TNativeAccessibleSourceConfiguration>& TNativeAccessibilityAccess::SourceConfiguration(TWinControl& C)
	{
		C.GetContext().CheckThread();
		return C.NativeState_->AccessibilitySourceConfiguration;
	}

	std::uint64_t TNativeAccessibilityAccess::Meaning(const TWinControl& C)
	{
		return C.NativePopupGeneration();
	}

	TNativeAccessibleSource TNativeAccessibilityAccess::CaptureSource(TWinControl& C)
	{
		if (!InputAllowed(C))
			throw std::logic_error("The native accessible input source is not eligible.");
		TNativeAccessibleSource S;
		S.Control = TComponentRef<TWinControl>(C);
		S.Window = C.Handle_;
		S.Native = C.NativeGeneration_;
		S.Meaning = C.NativePopupGeneration();
		S.ControlId = C.ControlId_;
		S.Edit = C.Widget_ ? C.Widget_->EditGeneration : 0;
		if (C.Parent_)
		{
			S.Parent = TComponentRef<TWinControl>(*C.Parent_);
			S.ParentWindow = C.NativeParentWindow();
			S.ParentNative = C.Parent_->NativeGeneration_;
		}
		auto& Root = *TFormAccess::Physical(C);
		S.Root = TComponentRef<TForm>(Root);
		S.RootWindow = Root.Handle_;
		S.RootNative = Root.NativeGeneration_;
		S.Input = Root.Endpoint_->InputGeneration;
		auto* CommandOwner = TFormAccess::CommandRoot(Root);
		if (!CommandOwner)
			throw std::logic_error("The native accessible command root is unavailable.");
		auto& CommandsRoot = *CommandOwner;
		S.CommandRoot = TComponentRef<TForm>(CommandsRoot);
		const auto Commands = TCommandAccess::State(CommandsRoot);
		S.Commands = Commands;
		if (Commands)
		{
			S.CommandEpoch = Commands->Epoch;
			S.CommandContext = Commands->CommandContext;
		}
		for (auto* P = static_cast<TControl*>(&C); P; P = P->GetParent())
			S.Enabled.push_back({ TComponentRef<TControl>(*P), P->EnabledRevision_, P->ParentRevision_ });
		return S;
	}

	bool TNativeAccessibilityAccess::TargetCurrent(const TNativeAccessibleSource& S)
	{
		auto* C = S.Control.Get();
		auto* Root = S.Root.Get();
		if (!C || !Root || !Ready(*C) || C->Handle_ != S.Window || C->NativeGeneration_ != S.Native || C->NativePopupGeneration() != S.Meaning ||
			(C->Widget_ ? C->Widget_->EditGeneration : 0) != S.Edit || C->ControlId_ != S.ControlId || C->Parent_ != S.Parent.Get() ||
			Root->Handle_ != S.RootWindow || Root->NativeGeneration_ != S.RootNative || Root->Endpoint_->InputGeneration != S.Input ||
			TFormAccess::Physical(*C) != Root || !TFormAccess::Input(*C) || !TCollectionAccess::InputActive(*C))
			return false;
		if (S.Parent.GetIdentity() &&
			(!S.Parent || C->NativeParentWindow() != S.ParentWindow || S.Parent.Get()->NativeGeneration_ != S.ParentNative ||
				::GetParent(S.Window) != S.ParentWindow || static_cast<unsigned>(GetDlgCtrlID(S.Window)) != S.ControlId))
			return false;
		auto* P = static_cast<TControl*>(C);
		for (const auto& E : S.Enabled)
		{
			if (!P || E.Control.Get() != P || P->EnabledRevision_ != E.Revision || P->ParentRevision_ != E.ParentRevision || !P->GetEnabled())
				return false;
			if (auto* Native = TControlAccess::Window(*P); Native && (!Native->Handle_ || !IsWindowEnabled(Native->Handle_)))
				return false;
			P = P->GetParent();
		}
		return !P;
	}

	bool TNativeAccessibilityAccess::SourceCurrent(const TNativeAccessibleSource& S)
	{
		if (!TargetCurrent(S))
			return false;
		auto* CommandsRoot = S.CommandRoot.Get();
		if (!CommandsRoot || TFormAccess::CommandRoot(*S.Root.Get()) != CommandsRoot)
			return false;
		const auto Commands = TCommandAccess::State(*CommandsRoot);
		if (S.CommandEpoch)
		{
			if (S.Commands.lock() != Commands || !Commands || Commands->Epoch != S.CommandEpoch || Commands->CommandContext != S.CommandContext)
				return false;
		}
		else if (Commands)
			return false;
		return true;
	}

	TNativeAccessibleOwnerClaim TNativeAccessibilityAccess::CaptureOwner(TComponent& Owner, const TWinControl& Physical)
	{
		if (!TAccessibilityAccess::Ready(Owner) || Owner.GetMode() != TCreationMode::Runtime)
			throw std::logic_error("The semantic accessible owner is not eligible for input.");
		TNativeAccessibleOwnerClaim Claim;
		Claim.Owner = TComponentRef<TComponent>(Owner);
		if (Owner.GetClassIdentity().IsA(TSpeedButton::StaticIdentity()))
			Claim.CommandRevision = TGraphicAccess::CommandRevision(static_cast<const TSpeedButton&>(Owner));
		if (&Owner != &Physical && Owner.GetClassIdentity().IsA(TControl::StaticIdentity()))
		{
			for (auto* P = static_cast<TControl*>(&Owner); P; P = P->GetParent())
				Claim.Enabled.push_back({ TComponentRef<TControl>(*P), P->EnabledRevision_, P->ParentRevision_ });
		}
		return Claim;
	}

	bool TNativeAccessibilityAccess::OwnerCurrent(const TNativeAccessibleOwnerClaim& Claim)
	{
		auto* Owner = Claim.Owner.Get();
		if (!Owner || !TAccessibilityAccess::Ready(*Owner) || Owner->GetMode() != TCreationMode::Runtime)
			return false;
		if (Claim.CommandRevision && TGraphicAccess::CommandRevision(static_cast<const TSpeedButton&>(*Owner)) != *Claim.CommandRevision)
			return false;
		if (Claim.Enabled.empty())
			return true;
		auto* P = Claim.Enabled.front().Control.Get();
		if (P != Owner)
			return false;
		for (const auto& E : Claim.Enabled)
		{
			if (!P || E.Control.Get() != P || P->EnabledRevision_ != E.Revision || P->ParentRevision_ != E.ParentRevision || !P->GetEnabled())
				return false;
			P = P->GetParent();
		}
		return !P;
	}

	std::shared_ptr<TNativeAccessibilityQueue>& TNativeAccessibilityAccess::Queue(const TWinControl& C)
	{
		C.GetContext().CheckThread();
		return C.Session_->AccessibilityCommands;
	}

	void TNativeAccessibilityAccess::WakeCommands(const std::weak_ptr<TNativeSession>& Weak) noexcept
	{
		if (const auto S = Weak.lock(); S && S->AccessibilityCommands)
			S->AccessibilityCommands->Wake();
	}

	void TNativeAccessibilityAccess::DrainCommands(TWinControl& C) noexcept
	{
		const auto Queue = C.Session_->AccessibilityCommands;
		if (Queue)
			Queue->Drain();
	}

	void TNativeAccessibilityAccess::RetireCommands(const std::weak_ptr<TNativeSession>& Weak, std::uint64_t Presentation) noexcept
	{
		if (const auto S = Weak.lock(); S && S->AccessibilityCommands)
			S->AccessibilityCommands->Retire(Presentation);
	}
}
