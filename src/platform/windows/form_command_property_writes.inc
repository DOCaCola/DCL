namespace Detail
{
	void TCommandAccess::ValidateFormActions(TForm& F, TComponentRef<TActionList> Value)
	{
		if (F.UseOwnerCommands_ && Value.GetIdentity())
			throw std::invalid_argument("Delegated form cannot own an action list.");
		if (Value.GetIdentity())
		{
			auto* List = Value.Get();
			if (!List)
				throw std::invalid_argument("Action list expired.");
			F.CheckRelationship(*List);
			if (List->GetMode() != F.GetMode())
				throw std::invalid_argument("Action list requires the form's creation mode.");
			if (List->Form_.GetIdentity() && List->Form_.Get() != &F)
				throw std::invalid_argument("Action list already attached.");
		}
	}

	void TCommandAccess::ValidateFormMenu(TForm& F, TComponentRef<TMainMenu> Value)
	{
		if (F.UseOwnerCommands_ && Value.GetIdentity())
			throw std::invalid_argument("Delegated form cannot own a main menu.");
		if (Value.GetIdentity())
		{
			if (const auto* Menus = ExistingSession(F.GetContext())->Menus)
				Menus->ValidateMenu(F);
			auto* Menu = Value.Get();
			if (!Menu)
				throw std::invalid_argument("Main menu expired.");
			F.CheckRelationship(*Menu);
			if (Menu->GetMode() != F.GetMode())
				throw std::invalid_argument("Main menu requires the form's creation mode.");
			if (auto* Attached = Menu->State_->Form.Get(); Attached && Attached != &F)
				throw std::invalid_argument(
					"Main menu '" + std::string(Menu->GetName()) + "' is already attached to form '" + std::string(Attached->GetName()) + "'.");
			ValidateMenu(*Menu, { F.ActionList_.Get() });
		}
	}

	struct TCommandAccess::TFormBinding final : TPreparedPropertyWrite
	{
		struct TConsumer
		{
			TComponentRef<TWinControl> Ref;
			std::uint64_t Generation;
		};

		struct TPopup
		{
			std::shared_ptr<TMenuState> State;
			std::shared_ptr<const TPopupConsumers> Registry;
			std::uint64_t Meaning;
			std::vector<TPopupAccess::TControlWrite::TConsumer> Consumers;

			explicit TPopup(std::shared_ptr<TMenuState> S)
				: State(std::move(S))
				, Registry(State->Consumers)
				, Meaning(State->Meaning)
			{
				if (Registry)
					for (const auto& Ref : *Registry)
						if (Ref)
							Consumers.emplace_back(Ref);
			}

			bool Current() const
			{
				return State->Source && State->Consumers == Registry && State->Meaning == Meaning &&
					std::all_of(Consumers.begin(), Consumers.end(),
						[](const auto& C)
						{
							return C.Current();
						});
			}
		};

		TForm* ConstructionTarget;
		TComponentRef<TForm> Self, NextAttached;
		TComponentRef<TActionList> BeforeActions, Actions;
		TComponentRef<TMainMenu> BeforeMenu, Menu;
		std::shared_ptr<TNativeSession> Session;
		std::shared_ptr<TFormCommands> Commands;
		std::shared_ptr<TMenuState> OldMenu, NextMenu, ValidatedMenu;
		std::shared_ptr<const TActionMembership::TMembers> Membership;
		std::vector<std::pair<TComponentRef<TAction>, std::optional<TShortcut>>> Chords;
		std::vector<TActionViewValue> ActionValues;
		std::vector<TConsumer> Consumers;
		std::vector<TPopup> Popups;
		std::optional<TPreparedMenu> Native;
		TNativeCommandReservation Ids;
		std::shared_ptr<TAccelerators> Accelerators;
		TPreparedCommandInvalidation Plan;
		std::uint64_t NativeGeneration, MenuMeaning = 0, ValidatedMeaning = 0, Epoch = 0;
		std::uint64_t IdRevision = 0;
		std::size_t IssuedCount = 0;
		bool ActionBinding, Committed, Delegated, Realized;

		static std::uint64_t Generation(TWinControl& C)
		{
			return Consumer(C)->CommandValues().Generation;
		}

		bool Related(TWinControl& C) const
		{
			const auto V = Consumer(C);
			return V && V->CommandControl() && TPopupAccess::Root(C) == ConstructionTarget;
		}

		bool Related(const std::shared_ptr<TMenuState>& S) const
		{
			if (!S->Source || !S->Consumers)
				return false;
			for (const auto& Ref : *S->Consumers)
				if (Ref && TPopupAccess::Root(Ref) == ConstructionTarget)
					return true;
			return false;
		}

		TFormBinding(TForm& F, TComponentRef<TActionList> A, TComponentRef<TMainMenu> M, bool BindActions)
			: ConstructionTarget(&F)
			, Self(F)
			, BeforeActions(F.ActionList_)
			, Actions(A)
			, BeforeMenu(F.MainMenu_)
			, Menu(M)
			, Session(ExistingSession(F.GetContext()))
			, Commands(F.Commands_)
			, NativeGeneration(TFormAccess::NativeGeneration(F))
			, ActionBinding(BindActions)
			, Committed(F.IsConstructionComplete())
			, Delegated(F.UseOwnerCommands_)
			, Realized(F.HandleAllocated())
		{
			if (ActionBinding)
			{
				ValidateFormActions(F, Actions);
				TPopupAccess::ValidateActions(F, Actions.Get());
				if (Commands && (Actions || F.GetMode() == TCreationMode::Design))
				{
					ValidateCommandActions(Commands, Actions.Get(), TCommandViewStage::Compound);
					ValidateCommandActions(Commands, Actions.Get(), TCommandViewStage::Single);
				}
				if (Menu)
				{
					ValidateMenu(*Menu.Get(), { Actions.Get() });
					ValidatedMenu = Menu.Get()->State_;
					ValidatedMeaning = ValidatedMenu->Meaning;
				}
				if (Actions)
				{
					auto Entries = ValidateShortcuts(*Actions.Get());
					NextAttached = Actions.Get()->Form_;
					Membership = Actions.Get()->Membership_->Current;
					if (Commands)
					{
						for (const auto& Ref : *Membership)
							if (auto* Item = Ref.Get())
							{
								Chords.emplace_back(Ref, Item->GetShortcut());
								ActionValues.emplace_back(Ref);
							}
						if (F.HandleAllocated())
							Accelerators = BuildAccelerators(std::move(Entries));
					}
				}
			}
			else
			{
				ValidateFormMenu(F, Menu);
				if (Menu)
				{
					NextMenu = Menu.Get()->State_;
					NextAttached = NextMenu->Form;
					MenuMeaning = NextMenu->Meaning;
				}
				if (BeforeMenu)
					OldMenu = BeforeMenu.Get()->State_;
				if (Commands)
				{
					Ids = ReserveIds(Commands);
					if (BeforeMenu && BeforeMenu.Get() != Menu.Get())
						Ids->RetireRoot(BeforeMenu.GetIdentity());
					if (F.HandleAllocated() && Menu)
						Native = PrepareMenu(F, NextMenu, true, nullptr, {}, nullptr, Ids);
				}
			}
			if (Commands)
			{
				Epoch = Commands->Epoch;
				IdRevision = Commands->Ids.Revision();
				IssuedCount = Commands->Issued.size();
				Plan = PrepareInvalidation(Commands, true);
				Plan.BindingMeaning = true;
				ReserveEpoch(Commands);
				for (const auto& Weak : Session->NativeOwners)
					if (auto S = Weak.lock())
						if (auto* C = S->Self.Get(); C && Related(*C))
							Consumers.push_back({ TComponentRef<TWinControl>(*C), Generation(*C) });
				for (const auto& Weak : Session->Widgets)
					if (auto S = Weak.lock())
						if (auto* C = S->Self.Get(); C && Related(*C))
							Consumers.push_back({ TComponentRef<TWinControl>(*C), Generation(*C) });
				if (ActionBinding)
					for (const auto& Weak : Session->ContextMenus)
						if (auto S = Weak.lock(); S && Related(S))
							Popups.emplace_back(S);
			}
			if (!IsCurrent())
				throw std::logic_error("Form binding preparation was superseded.");
		}

		bool IsCurrent() const override
		{
			if (Committed && !Self)
				return false;
			const auto& F = *ConstructionTarget;
			if (F.Commands_ != Commands || TFormAccess::NativeGeneration(F) != NativeGeneration || F.UseOwnerCommands_ != Delegated ||
				F.ActionList_.GetIdentity() != BeforeActions.GetIdentity() || F.MainMenu_.GetIdentity() != BeforeMenu.GetIdentity() ||
				!Plan.IsCurrent())
				return false;
			if (ActionBinding && Actions.GetIdentity())
			{
				if (!Actions || Actions.Get()->Form_.GetIdentity() != NextAttached.GetIdentity() || Actions.Get()->Membership_->Current != Membership)
					return false;
				for (const auto& [Ref, Chord] : Chords)
					if (!Ref || Ref.Get()->GetShortcut() != Chord)
						return false;
			}
			if (NextMenu && (!Menu || NextMenu->Form.GetIdentity() != NextAttached.GetIdentity() || NextMenu->Meaning != MenuMeaning))
				return false;
			if (ValidatedMenu && (!Menu || ValidatedMenu->Meaning != ValidatedMeaning))
				return false;
			for (const auto& A : ActionValues)
				if (!A.Current())
					return false;
			if (Native &&
				(Commands->Window != Native->Window || Commands->Ids.Revision() != IdRevision || Commands->Issued.size() != IssuedCount ||
					!Native->Native->ImagesCurrent()))
				return false;
			if (!Commands)
				return true;
			std::size_t Count = 0;
			const auto Check = [&](TWinControl& C)
			{
				if (!Related(C))
					return true;
				++Count;
				return std::any_of(Consumers.begin(), Consumers.end(),
					[&](const auto& Entry)
					{
						return Entry.Ref.Get() == &C && Entry.Generation == Generation(C);
					});
			};
			for (const auto& Weak : Session->NativeOwners)
				if (auto S = Weak.lock())
					if (auto* C = S->Self.Get(); C && !Check(*C))
						return false;
			for (const auto& Weak : Session->Widgets)
				if (auto S = Weak.lock())
					if (auto* C = S->Self.Get(); C && !Check(*C))
						return false;
			if (Count != Consumers.size())
				return false;
			Count = 0;
			if (ActionBinding)
				for (const auto& Weak : Session->ContextMenus)
					if (auto S = Weak.lock(); S && Related(S))
					{
						++Count;
						if (std::none_of(Popups.begin(), Popups.end(),
								[&](const auto& P)
								{
									return P.State == S && P.Current();
								}))
							return false;
					}
			return Count == Popups.size();
		}

		void Publish() noexcept override
		{
			auto& F = *ConstructionTarget;
			if (ActionBinding)
			{
				if (auto* Old = F.ActionList_.Get())
					Old->Form_ = {};
				F.ActionList_ = Actions;
				if (Actions && !ModuleCommand(*Actions.Get()))
					Actions.Get()->Form_ = Self;
				if (Commands)
					Commands->Actions = Actions;
			}
			else
			{
				if (BeforeMenu)
					BeforeMenu.Get()->State_->Form = {};
				F.MainMenu_ = Menu;
				if (Menu)
					Menu.Get()->State_->Form = Self;
				if (Commands && !Realized)
					Commands->Main = NextMenu;
			}
		}

		bool PublishedCurrent() const
		{
			return (!Committed || Self) && (!Commands || Commands->Epoch == Epoch + 1) &&
				(ActionBinding ? ConstructionTarget->ActionList_.GetIdentity() == Actions.GetIdentity()
							   : ConstructionTarget->MainMenu_.GetIdentity() == Menu.GetIdentity());
		}

		void Complete() override
		{
			if (!Commands)
				return;
			TProjectionFailureScope Projection(ActionBinding ? TDeferredFailureSource::CommandViews : TDeferredFailureSource::Menus);
			TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
			TCommandAccess::Publication(ConstructionTarget->GetContext(),
				[&]
				{
					CompleteProjection();
					TCallbackFailureScope::Check();
				});
		}

		void CompleteProjection()
		{
			// Recheck late input after every logical attachment has changed.
			try
			{
				PrepareCommandRetirement(Plan, TCommandViewStage::Compound);
				PrepareCommandRetirement(Plan, TCommandViewStage::Single);
			}
			catch (...)
			{
				const auto Error = std::current_exception();
				if ((!Committed || Self) && Plan.IsCurrent())
				{
					Invalidate(Plan);
					RetireCommandViews(Plan);
				}
				ReportCommandProjectionFailure(Session, Error, TProjectionContext::Reporting,
					ActionBinding ? TDeferredFailureSource::CommandViews : TDeferredFailureSource::Menus);
				TCallbackFailureScope::Check();
				return;
			}
			Invalidate(Plan);
			if (!PublishedCurrent())
				return;
			auto& F = *ConstructionTarget;
			if (ActionBinding)
			{
				if (F.HandleAllocated())
				{
					Commands->Accelerators = std::move(Accelerators);
					Commands->AcceleratorsDirty = false;
				}
				if (Commands->Main)
					Commands->Main->Dirty = true;
				TCommandAccess::Complete(Plan);
				TCallbackFailureScope::Check();
				return;
			}
			try
			{
				if (Ids)
					Ids->Publish();
				if (Native)
					InstallMenu(std::move(*Native), true, Epoch + 1, TProjectionContext::Reporting, true);
				else if (F.HandleAllocated() && OldMenu)
				{
					EndTracking(Commands);
					if (!PublishedCurrent())
						return;
					if (auto* Frame = TEmbeddedFrame::Get(Commands->Window))
						Frame->ReleaseMenu();
					if (!PublishedCurrent())
						return;
					if (OldMenu->Native)
						F.ReleaseMainMenu(Commands->Window, OldMenu->Native.get(), false);
				}
			}
			catch (...)
			{
				const auto Error = std::current_exception();
				if (PublishedCurrent() && OldMenu && !OldMenu->Form.GetIdentity())
				{
					if (OldMenu->Native)
						F.ReleaseMainMenu(Commands->Window, OldMenu->Native.get(), false);
					if (PublishedCurrent())
					{
						OldMenu->Native.reset();
						OldMenu->Entries.clear();
						OldMenu->Dirty = true;
					}
				}
				if (PublishedCurrent())
				{
					Commands->Main = NextMenu;
					Commands->Failed = true;
					Commands->Pending = false;
				}
				ReportCommandProjectionFailure(Session, Error, TProjectionContext::Reporting, TDeferredFailureSource::Menus);
				TCallbackFailureScope::Check();
				return;
			}
			if (!PublishedCurrent())
				return;
			Commands->Main = NextMenu;
			if (!NextMenu && OldMenu && F.HandleAllocated())
				F.RefreshMainMenu();
			if (OldMenu && !OldMenu->Form.GetIdentity())
			{
				OldMenu->Native.reset();
				OldMenu->Entries.clear();
				OldMenu->Dirty = true;
			}
			TCommandAccess::Complete(Plan);
			TCallbackFailureScope::Check();
		}
	};

	void TCommandAccess::SetFormActions(TForm& F, TComponentRef<TActionList> A)
	{
		TFormBinding Plan(F, A, F.MainMenu_, true);
		Plan.Publish();
		Plan.Complete();
	}

	void TCommandAccess::SetFormMenu(TForm& F, TComponentRef<TMainMenu> M)
	{
		TFormBinding Plan(F, F.ActionList_, M, false);
		Plan.Publish();
		Plan.Complete();
	}

	std::unique_ptr<TPreparedPropertyWrite> TCommandAccess::PrepareFormActions(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		auto& F = DescriptorReceiver<TForm>(C);
		const auto& Ref = std::get<TComponentRef<TComponent>>(V[0]);
		auto* A = Ref.Get();
		if (Ref.GetIdentity() && !A)
			throw std::invalid_argument("ActionList requires a live Action List.");
		return std::make_unique<TFormBinding>(
			F, A ? TComponentRef<TActionList>(DescriptorReceiver<TActionList>(*A)) : TComponentRef<TActionList>{}, F.MainMenu_, true);
	}

	std::unique_ptr<TPreparedPropertyWrite> TCommandAccess::PrepareFormMenu(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		auto& F = DescriptorReceiver<TForm>(C);
		const auto& Ref = std::get<TComponentRef<TComponent>>(V[0]);
		auto* M = Ref.Get();
		if (Ref.GetIdentity() && !M)
			throw std::invalid_argument("MainMenu requires a live Main Menu.");
		return std::make_unique<TFormBinding>(
			F, F.ActionList_, M ? TComponentRef<TMainMenu>(DescriptorReceiver<TMainMenu>(*M)) : TComponentRef<TMainMenu>{}, false);
	}
}
