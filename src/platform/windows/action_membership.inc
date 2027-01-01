static std::shared_ptr<const TMenuActionRetirement> PrepareMenuActionRetirement(TMenuItem& Item, TAction& Action)
{
	if (Item.RetiredAction_ && Item.RetiredAction_->Action == Action.GetIdentity())
		return Item.RetiredAction_;
	if (const auto Menu = MenuState(Item); Menu && Menu->Native)
	{
		const auto At = std::find_if(Menu->Entries.begin(), Menu->Entries.end(),
			[&](const auto& Entry)
			{
				return Entry.Item.GetIdentity() == Item.GetIdentity() && Entry.Action.GetIdentity() == Action.GetIdentity();
			});
		if (At != Menu->Entries.end())
		{
			const auto& Row = Menu->Native->Rows[At - Menu->Entries.begin()];
			// Authored captions cannot contain tabs; the suffix belongs to the installed shortcut.
			return std::make_shared<TMenuActionRetirement>(
				Action.GetIdentity(), Row.Caption.substr(0, Row.Caption.find(L'	')), (Row.State & MFS_CHECKED) != 0);
		}
	}
	// A row that has never been installed retains its current effective presentation.
	return std::make_shared<TMenuActionRetirement>(Action.GetIdentity(), std::wstring(Action.GetCaption()), Action.GetChecked());
}

struct TActionMembershipPlan final : TActionList::TPreparedOwnershipChange
{
	TUiContext& Context;
	TComponentRef<TActionList> List;
	TPreparedCommandInvalidation Views;
	std::vector<std::shared_ptr<TCommandViewConsumer>> Consumers;
	std::vector<TMenuOverride> MenuValues;
	std::vector<TComponentRef<TMenuItem>> MenuItems;
	TImageMembershipWrite ImageMembership;
	std::unique_ptr<TMenuOwnershipPlan> Menus;
	std::shared_ptr<TAccelerators> Accelerators;
	std::shared_ptr<TFormCommands> Commands;

	struct TSharedRoot
	{
		std::shared_ptr<TFormCommands> State;
		std::uint64_t Revision;
		std::shared_ptr<TAccelerators> Table;
	};

	std::vector<TSharedRoot> Shared;
	std::uint64_t Revision = 0;
	bool TableChanged = false, Published = false;

	explicit TActionMembershipPlan(TActionList& Owner, const TActionList::TOwnershipChange& Change)
		: Context(Owner.GetContext())
		, List(Owner)
	{
		if (Change.Source && Change.Destination)
			throw std::invalid_argument("Action membership does not support atomic reparenting.");
		const bool Removing = Change.Source != nullptr;
		if (auto* Form = Owner.Form_.Get())
			Commands = State(*Form);
		if (Commands)
			Revision = Commands->Revision;
		Views.State = Commands;
		Views.Revision = Revision;
		Views.Epoch = Commands ? Commands->Epoch : 0;
		Views.FormAvailable = Commands && Commands->Form;
		if (Owner.GetMode() == TCreationMode::Design)
			Views.DesignActions = List;
		for (const auto& Ref : Change.Components)
		{
			auto& Action = static_cast<TAction&>(*Ref.Get());
			TableChanged |= Action.Shortcut_.has_value();
			for (auto* Link = TCommandLinkAccess::First(Action); Link; Link = Link->ActionNext)
				if (auto* Button = ActionButton(Link->Binding.Get()))
					TButtonAccess::ImageMembership(*Button, Removing ? TComponentRef<TImageList>{} : Owner.GetImages(), ImageMembership);
			if (!Removing)
				continue;
			Views.DepartingActions.emplace_back(Action);
			for (auto* Link = TCommandLinkAccess::First(Action); Link; Link = Link->ActionNext)
			{
				auto* Binding = Link->Binding.Get();
				if (!Binding)
					continue;
				if (auto View = Link->Owner.lock(); View && View->CommandControl())
				{
					if (std::find(Consumers.begin(), Consumers.end(), View) == Consumers.end())
						Consumers.push_back(std::move(View));
				}
				else if (auto* Item = MenuItem(Binding))
				{
					if (Item->Action_.GetIdentity() != Action.GetIdentity())
						continue;
					auto Retired = PrepareMenuActionRetirement(*Item, Action);
					MenuItems.emplace_back(*Item);
					MenuValues.push_back(
						{ Item, Item->Kind_, Item->Caption_, Item->Enabled_, Item->Checked_, Item->Action_, Item->Visible_, std::move(Retired) });
				}
			}
		}
		if (ModuleCommand(Owner) && (TableChanged || !Consumers.empty()))
			for (auto& C : ListRoots(Owner))
			{
				ReserveRevision(C, InvalidationAdvances(C));
				Shared.push_back({ C, C->Revision, {} });
			}
		if (Commands && (TableChanged || !Consumers.empty() || !MenuItems.empty()))
			ReserveRevision(Commands, InvalidationAdvances(Commands));
		for (const auto& View : Consumers)
		{
			(View->Stage == TCommandViewStage::Compound ? Views.CompoundViews : Views.SingleViews).push_back(View);
			Views.Claims.push_back({ View, View->CommandValues(), View->PreparationFailure() });
			View->ReserveCommand(Views);
		}
		if (!MenuValues.empty())
			Menus = std::make_unique<TMenuOwnershipPlan>(TMenuItem::TOwnershipChange{ nullptr, nullptr, {}, 0 }, nullptr, nullptr, false, MenuValues);
		if (TableChanged && ((Commands && Commands->Window) || !Shared.empty()))
		{
			std::vector<ACCEL> Entries;
			const auto Add = [&](const TAction& Action, TActionId Id)
			{
				if (const auto S = Action.Shortcut_)
					Entries.push_back(
						{ static_cast<BYTE>(FVIRTKEY | FNOINVERT | (S->Control ? FCONTROL : 0) | (S->Shift ? FSHIFT : 0) | (S->Alt ? FALT : 0)),
							S->Key, Id });
			};
			for (const auto& Ref : Owner.Actions_)
				if (const auto* Action = Ref.Get())
				{
					if (Removing &&
						std::any_of(Change.Components.begin(), Change.Components.end(),
							[&](const auto& R)
							{
								return R.Get() == Action;
							}))
						continue;
					Add(*Action, Action->Id_);
				}
			if (!Removing)
				for (std::size_t I = 0; I < Change.Components.size(); ++I)
					Add(static_cast<const TAction&>(*Change.Components[I].Get()), PreparedActionId(Owner));
			for (auto& Root : Shared)
				if (Root.State->Actions.Get() == &Owner && Root.State->Window)
					Root.Table = BuildAccelerators(Entries);
			if (Commands)
				Accelerators = BuildAccelerators(std::move(Entries));
		}
	}

	bool IsCurrent() const override
	{
		if (Published)
			return true;
		if (!ImageMembership.Current())
			return false;
		for (const auto& Root : Shared)
			if (!Root.State->Form || Root.State->Revision != Root.Revision)
				return false;
		if (Commands && (Commands->Revision != Revision || !Views.IsCurrent()))
			return false;
		if (Menus && !Menus->IsCurrent())
			return false;
		for (std::size_t I = 0; I < MenuItems.size(); ++I)
			if (!MenuItems[I] || MenuItems[I].Get()->Action_.GetIdentity() != MenuValues[I].Action.GetIdentity())
				return false;
		return PreparedViewsCurrent(Views);
	}

	void Publish() noexcept override
	{
		ImageMembership.Publish();
		for (std::size_t I = 0; I < MenuItems.size(); ++I)
			MenuItems[I].Get()->RetiredAction_ = MenuValues[I].Retirement;
		if (Menus)
			Menus->Publish();
		else if (Commands && (TableChanged || !Consumers.empty()))
			++Commands->Revision;
		if (Commands && TableChanged)
		{
			if (Accelerators)
			{
				Commands->Accelerators = std::move(Accelerators);
				Commands->AcceleratorsDirty = false;
			}
			else
				Commands->AcceleratorsDirty = true;
		}
		for (const auto& View : Consumers)
			View->InvalidateCommand(Views, static_cast<bool>(Views.DesignActions));
		for (auto& Root : Shared)
		{
			auto& C = *Root.State;
			if (C.Revision == Root.Revision)
				++C.Revision;
			if (TableChanged && C.Actions.GetIdentity() == List.GetIdentity())
			{
				C.Accelerators = std::move(Root.Table);
				C.AcceleratorsDirty = !C.Accelerators;
			}
			if (!Consumers.empty())
			{
				C.Pending = true;
				C.Failed = false;
			}
		}
		if (Commands && !Consumers.empty())
		{
			Commands->Pending = true;
			Commands->Failed = false;
		}
		Published = true;
	}

	void Complete() override
	{
		if (!Menus && Consumers.empty())
			return;
		const auto Source = Views.DesignActions ? TDeferredFailureSource::EditorPreview : TDeferredFailureSource::CommandViews;
		TProjectionFailureScope Projection(Source);
		TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
		try
		{
			Publication(Context,
				[&]
				{
					if (Menus)
						Menus->Complete();
					if (!Consumers.empty())
					{
						auto* Owner = CompletionOwner(Context);
						if (Owner->Failed)
							RetireCompletionViews(Views, true);
						else if (Shared.empty())
							Owner->Add(Views);
						else
							for (const auto& Root : Shared)
							{
								Views.State = Root.State;
								Owner->Add(Views);
							}
					}
				});
		}
		catch (...)
		{
			ReportCommandProjectionFailure(ExistingSession(Context), std::current_exception(), TProjectionContext::Reporting, Source);
			if (Menus)
				Menus->Work->RetireShared();
			else
				RetireCompletionViews(Views, true);
		}
		TCallbackFailureScope::Check();
	}
};
