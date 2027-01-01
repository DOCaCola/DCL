namespace Detail
{
	struct TCommandAccess::TActionWrite final : TPreparedPropertyWrite
	{
		struct TConsumer
		{
			TComponentRef<TControl> Control;
			TCommandViewValues Values;
		};

		TComponentRef<TAction> Target;
		TActionProperty Kind;
		const TPropertyValue& Candidate;
		TComponentRef<TActionList> List;
		TComponentRef<TForm> Form;
		std::shared_ptr<const TActionMembership::TMembers> Membership;
		std::shared_ptr<TNativeSession> Session;
		std::vector<TConsumer> Consumers;
		std::vector<std::pair<TComponentRef<TAction>, std::optional<TShortcut>>> Chords;
		TComponentRef<TImageList> Images;
		std::uint64_t ImageVersion = 0, Epoch = 0;
		int PreviousIndex = -1;
		bool PreviousChecked = false;
		std::int64_t PreviousGroup, Group;
		bool CheckValue = false;
		std::vector<TComponentRef<TAction>> CheckedPeers;
		std::wstring Text;
		std::optional<TShortcut> ShortcutValue;

		struct TMenuConsumer
		{
			TComponentRef<TMenuItem> Item;
			std::shared_ptr<TActionConsumerLink> Link;
		};

		std::vector<TMenuConsumer> MenuConsumers;
		TPreparedCommandInvalidation Plan;

		TActionWrite(TAction& A, TActionProperty K, const TPropertyValue& V, std::optional<std::int64_t> NewGroup = {})
			: Target(A)
			, Kind(K)
			, Candidate(V)
			, List(A.GetActionList())
			, Session(ExistingSession(A.GetContext()))
			, PreviousIndex(A.ImageIndex_)
			, PreviousChecked(A.Checked_)
			, PreviousGroup(A.GroupIndex_)
			, Group(NewGroup.value_or(A.GroupIndex_))
		{
			if (List)
			{
				Form = List.Get()->Form_;
				Membership = List.Get()->Membership_->Current;
				Images = List.Get()->GetImages();
			}
			if (Images)
				ImageVersion = ImageRevision(*Images.Get());
			std::vector<ACCEL> Entries;
			switch (Kind)
			{
				case TActionProperty::Caption:
				case TActionProperty::Hint:
					Text = std::get<std::wstring>(V);
					TCommandAccess::Text(Text, Kind == TActionProperty::Caption);
					break;
				case TActionProperty::Enabled:
					break;
				case TActionProperty::Checked:
					CheckValue = std::get<bool>(V);
					if (CheckValue && List && Group != 0)
					{
						for (const auto& Ref : *Membership)
						{
							auto* Peer = Ref.Get();
							if (Peer && Peer != &A && Peer->Checked_ && Peer->GroupIndex_ == Group)
								CheckedPeers.push_back(Ref);
						}
						if (PreviousChecked && PreviousGroup != Group && !CheckedPeers.empty())
							CheckValue = false;
						if (CheckValue)
							for (const auto& Ref : CheckedPeers)
								ValidateControlAction(*Ref.Get(), Ref.Get()->ImageIndex_, false);
					}
					ValidateControlAction(A, A.ImageIndex_, CheckValue, CheckValue ? std::span(CheckedPeers) : std::span<TComponentRef<TAction>>{});
					break;
				case TActionProperty::ImageIndex:
				{
					const auto Index = CheckedIntegerCast<int>(std::get<std::int64_t>(V));
					if (Index < -1 || (Images && Index >= 0 && static_cast<std::size_t>(Index) >= Images.Get()->GetCount()))
						throw std::out_of_range("Action image index exceeds image count.");
					ValidateControlAction(A, Index, A.Checked_);
					break;
				}
				case TActionProperty::Shortcut:
					ShortcutValue = ParseShortcut(std::get<std::wstring>(V));
					if (List)
					{
						Entries = ValidateShortcuts(*List.Get(), &A, ShortcutValue);
						for (const auto& Ref : *Membership)
							if (auto* Other = Ref.Get())
								Chords.emplace_back(Ref, Other->GetShortcut());
					}
					break;
			}
			const bool InputMeaning = (Kind == TActionProperty::Enabled && std::get<bool>(Candidate) != A.Enabled_) ||
				(Kind == TActionProperty::Caption && CommandCaptionMeaningChanged(A.Caption_, Text));
			if (CheckValue && !CheckedPeers.empty())
				Plan = PrepareListInvalidation(*List.Get(), false, Target, false, CheckedPeers);
			else
				Plan = PrepareActionInvalidation(A, Kind == TActionProperty::Shortcut, InputMeaning);
			if (Kind == TActionProperty::Shortcut && List)
				PrepareShortcutTables(Plan, *List.Get(), std::move(Entries));
			Epoch = Plan.Epoch;
			CaptureConsumers(A);
			for (const auto& Ref : Plan.UncheckedActions)
				CaptureConsumers(*Ref.Get());
		}

		void CaptureConsumers(TAction& A)
		{
			for (auto* Link = TCommandLinkAccess::First(A); Link; Link = Link->ActionNext)
				if (auto* Item = MenuItem(Link->Binding.Get()))
					MenuConsumers.push_back({ TComponentRef<TMenuItem>(*Item), Item->ActionLink_ });
			if (Session)
				TCommandLinkAccess::Visit(A,
					[&](const auto& V)
					{
						Consumers.push_back({ TComponentRef<TControl>(*V->CommandControl()), V->ActionClaim() });
						return true;
					});
		}

		bool IsCurrent() const override
		{
			auto* A = Target.Get();
			if (!A || A->GetActionList().Get() != List.Get() || ExistingSession(A->GetContext()) != Session)
				return false;
			if (List.GetIdentity() && (!List || List.Get()->Form_.Get() != Form.Get() || List.Get()->Membership_->Current != Membership))
				return false;
			if (Kind == TActionProperty::Checked)
			{
				if (A->Checked_ != PreviousChecked || A->GroupIndex_ != PreviousGroup)
					return false;
				if (Membership && Group != 0 && std::get<bool>(Candidate))
				{
					std::size_t Count = 0;
					for (const auto& Ref : *Membership)
					{
						const auto* Peer = Ref.Get();
						if (!Peer || Peer == A || !Peer->Checked_ || Peer->GroupIndex_ != Group)
							continue;
						if (Count == CheckedPeers.size() || CheckedPeers[Count++].Get() != Peer)
							return false;
					}
					if (Count != CheckedPeers.size() || !PreparedViewsCurrent(Plan))
						return false;
				}
			}
			if (Form && State(*Form.Get()) != Plan.State)
				return false;
			if (List && ModuleCommand(*List.Get()))
			{
				if (!std::ranges::equal(ListRoots(*List.Get()), Plan.Roots, {}, std::identity{}, &TPreparedCommandInvalidation::State))
					return false;
				for (const auto& Root : Plan.Roots)
					if (!Root.State->Form || Root.State->Epoch != Root.Epoch || !CanAdvanceRevision(Root.State, InvalidationAdvances(Root.State)))
						return false;
			}
			if (Plan.State && (!Plan.State->Form || Plan.State->Epoch != Epoch || !CanAdvanceRevision(Plan.State, InvalidationAdvances(Plan.State))))
				return false;
			if (Kind == TActionProperty::ImageIndex || Kind == TActionProperty::Checked)
			{
				if ((Kind == TActionProperty::ImageIndex && A->Checked_ != PreviousChecked) ||
					(Kind == TActionProperty::Checked && A->ImageIndex_ != PreviousIndex))
					return false;
				if (List && List.Get()->GetImages().Get() != Images.Get())
					return false;
				if (Images.GetIdentity() && (!Images || ImageRevision(*Images.Get()) != ImageVersion))
					return false;
			}
			for (const auto& [Ref, Value] : Chords)
				if (!Ref || Ref.Get()->GetShortcut() != Value)
					return false;
			std::size_t Count = 0, MenuCount = 0;
			if (!ConsumersCurrent(*A, Count, MenuCount))
				return false;
			for (const auto& Ref : Plan.UncheckedActions)
			{
				if (!Ref || !ConsumersCurrent(*Ref.Get(), Count, MenuCount))
					return false;
			}
			return Count == Consumers.size() && MenuCount == MenuConsumers.size();
		}

		bool ConsumersCurrent(TAction& A, std::size_t& Count, std::size_t& MenuCount) const
		{
			if (Session &&
				!TCommandLinkAccess::Visit(A,
					[&](const auto& V)
					{
						++Count;
						const auto* C = V->CommandControl();
						return std::any_of(Consumers.begin(), Consumers.end(),
							[&](const auto& Entry)
							{
								return Entry.Control.Get() == C && V->ActionClaim() == Entry.Values;
							});
					}))
				return false;
			for (auto* Link = TCommandLinkAccess::First(A); Link; Link = Link->ActionNext)
				if (auto* Item = MenuItem(Link->Binding.Get()))
				{
					++MenuCount;
					if (std::none_of(MenuConsumers.begin(), MenuConsumers.end(),
							[&](const auto& Entry)
							{
								return Entry.Item.Get() == Item && Entry.Link.get() == Link && Item->ActionLink_ == Entry.Link;
							}))
						return false;
				}
			return true;
		}

		void Publish() noexcept override
		{
			if (Plan.State)
				Plan.Revision = Plan.State->Revision;
			for (auto& Root : Plan.Roots)
				Root.Revision = Root.State->Revision;
			for (auto& Change : Plan.MenuInput)
				Change.Before = Change.Item.Get()->InputMeaning_;
			auto& A = *Target.Get();
			switch (Kind)
			{
				case TActionProperty::Caption:
				case TActionProperty::Hint:
					PublishActionText(A, Kind == TActionProperty::Hint, Text);
					break;
				case TActionProperty::Checked:
					A.GroupIndex_ = Group;
					A.Checked_ = CheckValue;
					if (CheckValue)
						for (const auto& Ref : CheckedPeers)
							Ref.Get()->Checked_ = false;
					break;
				case TActionProperty::Enabled:
					PublishActionScalar(A, Kind, std::get<bool>(Candidate));
					break;
				case TActionProperty::ImageIndex:
					PublishActionScalar(A, Kind, std::get<std::int64_t>(Candidate));
					break;
				case TActionProperty::Shortcut:
					PublishActionShortcut(A, ShortcutValue);
					break;
			}
		}

		void Complete() override
		{
			TProjectionFailureScope Projection(TDeferredFailureSource::CommandViews);
			TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
			// Input can have arrived since preparation; retire it after the entire
			// logical publication and before the new command meaning becomes active.
			try
			{
				PrepareCommandRetirement(Plan, TCommandViewStage::Compound);
				PrepareCommandRetirement(Plan, TCommandViewStage::Single);
			}
			catch (...)
			{
				const auto Error = std::current_exception();
				if (Target && (!Plan.State || (Plan.State->Revision == Plan.Revision && Plan.State->Epoch == Plan.Epoch)))
				{
					Target.Get()->Changed(Plan);
					RetireCommandViews(Plan);
				}
				ReportCommandProjectionFailure(Session, Error, TProjectionContext::Reporting, TDeferredFailureSource::CommandViews);
				TCallbackFailureScope::Check();
				return;
			}
			Target.Get()->Changed(Plan);
			TCallbackFailureScope::Check();
			if (!Target || (Plan.State && (!Plan.State->Form || Plan.State->Revision != Plan.Revision + 1 || Plan.State->Epoch != Epoch)))
				throw std::logic_error("Prepared Action publication was superseded.");
			for (const auto& Root : Plan.Roots)
				if (!Root.State->Form || Root.State->Revision != Root.Revision + 1 || Root.State->Epoch != Root.Epoch)
					throw std::logic_error("Prepared shared action publication was superseded.");
			if (Kind == TActionProperty::Shortcut && Target.Get()->Shortcut_ != ShortcutValue)
				throw std::logic_error("Prepared Action shortcut publication was superseded.");
			TCommandAccess::Complete(Plan);
			TCallbackFailureScope::Check();
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TCommandAccess::PrepareActionCheck(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TActionWrite>(DescriptorReceiver<TAction>(C), TActionProperty::Checked, V[0], std::get<std::int64_t>(V[1]));
	}

	void TCommandAccess::SetActionCheck(TAction& A, bool Checked, std::int64_t Group)
	{
		TDispatchScope Scope(A.GetContext());
		A.CheckMutable();
		CheckActionGroup(Group);
		if (A.Checked_ == Checked && A.GroupIndex_ == Group)
			return;
		const TPropertyValue Value = Checked;
		TActionWrite Write(A, TActionProperty::Checked, Value, Group);
		if (!Write.IsCurrent())
			throw std::logic_error("Action check preparation was superseded.");
		Write.Publish();
		Write.Complete();
	}

	template<TCommandAccess::TActionProperty Kind>
	std::unique_ptr<TPreparedPropertyWrite> TCommandAccess::PrepareActionWrite(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TActionWrite>(DescriptorReceiver<TAction>(C), Kind, V[0]);
	}
}
