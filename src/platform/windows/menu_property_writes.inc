namespace Detail
{
	struct TCommandAccess::TMenuWrite final : TPreparedPropertyWrite
	{
		struct TConsumer
		{
			TPopupConsumer Source;
			TComponentRef<TForm> Root;
			TComponentRef<TActionList> Actions;

			explicit TConsumer(const TPopupConsumer& C)
				: Source(C)
			{
				if (auto* F = TPopupAccess::Root(C))
				{
					Root = TComponentRef<TForm>(*F);
					Actions = F->GetActionList();
				}
			}

			bool Current() const
			{
				return Source && TPopupAccess::Root(Source) == Root.Get() &&
					(!Root.GetIdentity() || (Root && Root.Get()->GetActionList().Get() == Actions.Get()));
			}
		};

		TComponentRef<TMenuItem> Target;
		TComponentRef<TAction> Action;
		TComponentRef<TActionList> ActionList;
		TComponentRef<TForm> Form;
		std::shared_ptr<TMenuState> Menu;
		std::shared_ptr<TFormCommands> Commands;
		std::shared_ptr<TNativeSession> Session;
		std::shared_ptr<const TPopupConsumers> Registry;
		std::vector<TConsumer> Consumers;
		std::unique_ptr<TMenuOwnershipPlan> Structure;
		std::optional<TPreparedActionLink> Link;
		TPreparedCommandInvalidation Plan;
		std::span<const TPropertyValue> Candidate;
		std::vector<TComponentRef<TMenuItem>> CheckedPeers;
		bool Radio;
		std::int64_t Group;
		bool SelectGroup = false;

		bool IsPeer(const TMenuItem& Peer) const
		{
			return &Peer != Target.Get() && Peer.RadioItem_ && Peer.Checked_ && Peer.GroupIndex_ == Group;
		}

		TMenuItemKind Kind;
		std::wstring Caption;
		bool Enabled, Checked, Visible, Binding, Effective = false, ReleaseCached = false;

		TMenuWrite(TMenuItem& C, std::span<const TPropertyValue> V, bool Bind)
			: Target(C)
			, Action(C.Action_)
			, Candidate(V)
			, Radio(C.RadioItem_)
			, Group(C.GroupIndex_)
			, Kind(C.Kind_)
			, Caption(C.Caption_)
			, Enabled(C.Enabled_)
			, Checked(C.Checked_)
			, Visible(C.Visible_)
			, Binding(Bind)
		{
			if (Binding)
			{
				const auto& Ref = std::get<TComponentRef<TComponent>>(V[0]);
				auto* A = Ref.Get();
				if (Ref.GetIdentity() && !A)
					throw std::invalid_argument("Menu action expired.");
				Action = A ? TComponentRef<TAction>(DescriptorReceiver<TAction>(*A)) : TComponentRef<TAction>{};
				ValidateMenuAction(C, Action);
				Effective = true;
				Link.emplace(C, C.ActionLink_, nullptr, Action);
			}
			else
			{
				Kind = MenuKind(std::get<std::int64_t>(V[0]));
				Caption = std::get<std::wstring>(V[1]);
				Enabled = std::get<bool>(V[2]);
				Checked = std::get<bool>(V[3]);
				Visible = std::get<bool>(V[4]);
				Radio = std::get<bool>(V[5]);
				Group = std::get<std::int64_t>(V[6]);
				ValidateMenuLocal(C, Kind, Caption, Enabled, Checked);
				SelectGroup = Checked && Radio && (!C.Checked_ || !C.RadioItem_ || Group != C.GroupIndex_);
				if (auto* Owner = C.GetOwner(); SelectGroup && Owner)
				{
					for (std::size_t I = 0; I < Owner->GetComponentCount(); ++I)
					{
						auto& Peer = Item(*Owner, I);
						if (IsPeer(Peer))
							CheckedPeers.emplace_back(Peer);
					}
				}
				Effective = Kind != C.Kind_ || Visible != C.Visible_ || Radio != C.RadioItem_ || !CheckedPeers.empty() || !C.Action_.GetIdentity();
			}
			if (Action)
				ActionList = Action.Get()->GetActionList();
			if (!Effective)
				return;
			Menu = MenuState(C);
			if (Menu)
			{
				Form = Menu->Form;
				Registry = Menu->Consumers;
				if (Registry)
					for (const auto& Ref : *Registry)
						if (Ref)
							Consumers.emplace_back(Ref);
			}
			if (Form)
				Commands = State(*Form.Get());
			if (Form && Menu->Source && Menu->Source.Get()->GetClassIdentity().IsA(TContextMenu::StaticIdentity()))
			{
				const TMenuActionScope Scope{ Form.Get()->GetActionList().Get(), Menu->Source.Get(), Form.Get() };
				ReleaseCached = (Binding && Action.GetIdentity() && !Scope.Includes(ActionList.Get())) || !MenuAvailable(*Menu->Source.Get(), Scope);
			}
			if (!ReleaseCached)
			{
				const TMenuOverride Override{ &C, Kind, Caption, Enabled, Checked, Action, Visible, {}, Binding, Radio };
				std::vector<TMenuOverride> Others;
				for (const auto& Ref : CheckedPeers)
				{
					auto& P = *Ref.Get();
					Others.push_back({ &P, P.Kind_, P.Caption_, P.Enabled_, false, P.Action_, P.Visible_, {} });
				}
				Structure =
					std::make_unique<TMenuOwnershipPlan>(TMenuItem::TOwnershipChange{ nullptr, nullptr, {}, 0 }, &Override, nullptr, false, Others);
				Session = ExistingSession(C.GetContext());
				return;
			}
			ReserveRevision(Commands, InvalidationAdvances(Commands));
			if (!Target)
				throw std::logic_error("Menu item preparation was superseded.");
			const bool Meaning = Binding || Kind != C.Kind_ || ReleaseCached;
			const bool InputMeaning =
				Meaning || (!C.Action_.GetIdentity() && (Enabled != C.Enabled_ || CommandCaptionMeaningChanged(C.Caption_, Caption)));
			Plan = PrepareMenuInvalidation(C, Meaning, InputMeaning);
			Session = ExistingSession(C.GetContext());
		}

		bool IsCurrent() const override
		{
			auto* C = Target.Get();
			if (!C || (Link && !Link->Current()))
				return false;
			if (Binding)
			{
				if (C->Kind_ != Kind || (Action.GetIdentity() && (!Action || Action.Get()->GetActionList().Get() != ActionList.Get())))
					return false;
				if (!Action.GetIdentity() && (C->Caption_ != Caption || C->Enabled_ != Enabled || C->Checked_ != Checked))
					return false;
			}
			else
			{
				if (Kind != TMenuItemKind::Command && (C->Action_.GetIdentity() || C->OnClick_.GetBindingKind() != TEventBindingKind::Empty))
					return false;
				if (Kind != TMenuItemKind::Submenu && C->GetComponentCount())
					return false;
				if (SelectGroup)
				{
					std::size_t Found = 0;
					if (auto* Owner = C->GetOwner())
					{
						for (std::size_t I = 0; I < Owner->GetComponentCount(); ++I)
						{
							auto& Peer = Item(*Owner, I);
							if (!IsPeer(Peer))
								continue;
							if (Found == CheckedPeers.size() || CheckedPeers[Found++].Get() != &Peer)
								return false;
						}
					}
					if (Found != CheckedPeers.size())
						return false;
				}
				if (!Effective)
					return C->Action_.GetIdentity() != 0;
				if (C->Action_.Get() != Action.Get())
					return false;
			}
			if (MenuState(*C) != Menu || !Plan.IsCurrent())
				return false;
			if (Menu && (Menu->Form.Get() != Form.Get() || Menu->Consumers != Registry))
				return false;
			if (!std::all_of(Consumers.begin(), Consumers.end(),
					[&](const auto& Entry)
					{
						return Entry.Current() &&
							(!Binding || !Action || !Entry.Root || Entry.Root.Get()->IsLoading() ||
								TMenuActionScope{ Entry.Actions.Get(), Menu->Source.Get(), Entry.Root.Get() }.Includes(ActionList.Get()));
					}))
				return false;
			if (Structure)
				return Structure->IsCurrent();
			return true;
		}

		void Publish() noexcept override
		{
			auto& C = *Target.Get();
			if (Binding)
				PublishMenuAction(C, Action);
			else
			{
				PublishMenuLocal(C, Kind, Caption, Enabled, Checked, Visible);
				C.RadioItem_ = Radio;
				C.GroupIndex_ = Group;
				for (const auto& Peer : CheckedPeers)
					Peer.Get()->Checked_ = false;
			}
			if (Link)
				Link->Publish();
			if (Structure)
				Structure->Publish();
		}

		void Complete() override
		{
			if (!Effective)
				return;
			if (Structure)
			{
				TProjectionFailureScope Projection(TDeferredFailureSource::Menus);
				TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
				Structure->Complete();
				TCallbackFailureScope::Check();
				if (!Target)
					throw std::logic_error("Prepared menu presentation target retired.");
				const auto& C = *Target.Get();
				if (Binding)
				{
					if (C.Action_.GetIdentity() != Action.GetIdentity())
						throw std::logic_error("Prepared menu Action was superseded.");
				}
				else if (C.Kind_ != Kind || C.Caption_ != std::get<std::wstring>(Candidate[1]) || C.Enabled_ != Enabled || C.Checked_ != Checked ||
					C.Visible_ != Visible || C.RadioItem_ != Radio || C.GroupIndex_ != Group)
					throw std::logic_error("Prepared menu presentation was superseded.");
				return;
			}
			TProjectionFailureScope Projection(TDeferredFailureSource::Menus);
			TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
			TCommandAccess::Publication(Target.Get()->GetContext(),
				[&]
				{
					try
					{
						Plan.CheckCurrent();
						if ((Plan.PopupConsumers ? TPopupAccess::PrepareMeaning(Menu) : Menu->Consumers) != Registry)
							throw std::logic_error("Popup consumer preparation was superseded.");
						PrepareCommandRetirement(Plan, TCommandViewStage::Compound);
						PrepareCommandRetirement(Plan, TCommandViewStage::Single);
					}
					catch (...)
					{
						const auto Error = std::current_exception();
						if (Target && Plan.IsCurrent())
						{
							Target.Get()->Changed(Plan);
							RetireCommandViews(Plan);
						}
						if (!Session)
							std::rethrow_exception(Error);
						ReportCommandProjectionFailure(Session, Error, TProjectionContext::Reporting, TDeferredFailureSource::Menus);
						TCallbackFailureScope::Check();
						return;
					}
					Target.Get()->Changed(Plan);
					if (ReleaseCached && Target && Menu->Meaning == Plan.MenuMeaning + 1 && Commands->Epoch == Plan.Epoch)
					{
						TInputRetirement Input(Commands, true, false, false);
						ReleaseMenu(Menu);
						if (Target && Menu->Meaning == Plan.MenuMeaning + 1 && Commands->Epoch == Plan.Epoch)
						{
							ReleaseIdentityTree(Commands, *Menu->Source.Get());
							Menu->Form = {};
						}
					}
					TCallbackFailureScope::Check();
					if (!Target)
						throw std::logic_error("Prepared Menu publication was superseded.");
					const auto& C = *Target.Get();
					if (Binding)
					{
						if (C.Action_.Get() != Action.Get())
							throw std::logic_error("Prepared Menu Action publication was superseded.");
					}
					else if (C.Kind_ != Kind || C.Caption_ != std::get<std::wstring>(Candidate[1]) || C.Enabled_ != Enabled ||
						C.Checked_ != Checked || C.Visible_ != Visible || C.RadioItem_ != Radio || C.GroupIndex_ != Group)
						throw std::logic_error("Prepared Menu presentation was superseded.");
					TCommandAccess::Complete(Plan);
					TCallbackFailureScope::Check();
				});
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TCommandAccess::PrepareMenuWrite(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TMenuWrite>(DescriptorReceiver<TMenuItem>(C), V, false);
	}

	std::unique_ptr<TPreparedPropertyWrite> TCommandAccess::PrepareMenuActionWrite(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TMenuWrite>(DescriptorReceiver<TMenuItem>(C), V, true);
	}
}
