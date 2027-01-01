namespace Detail
{
	struct TBarAccess::TWriteBasis
	{
		TComponentRef<TToolBar> Bar;
		TPopupAccess::TControlWrite::TConsumer Root;
		TPreparedChange Plan;
		TComponentRef<TImageList> Images;
		std::uint64_t ImageVersion = 0;
		bool ImageAvailable = false;
		std::vector<TActionViewValue> Actions;
		std::shared_ptr<const std::function<bool(const TAction&)>> Availability;

		TWriteBasis(TToolBar& C, TComponentRef<TAction> Additional = {}, bool Meaning = true, bool CommandIdentity = false)
			: Bar(C)
			, Root(TPopupAccess::Consumer(C))
			, Plan(PrepareChange(C, Meaning, CommandIdentity))
			, Images(C.Images_)
			, Availability(C.ActionAvailability_)
		{
			ImageAvailable = static_cast<bool>(Images);
			if (Images)
				ImageVersion = ImageRevision(*Images.Get());
			for (std::size_t I = 0; I < C.GetItemCount(); ++I)
				if (C.GetItem(I).Action_.GetIdentity())
					Actions.emplace_back(C.GetItem(I).Action_);
			if (Additional.GetIdentity())
				Actions.emplace_back(Additional);
		}

		bool Current() const
		{
			auto* C = Bar.Get();
			return C && Plan.IsCurrent() && Root.Current() && C->ActionAvailability_ == Availability &&
				C->Images_.GetIdentity() == Images.GetIdentity() && static_cast<bool>(Images) == ImageAvailable &&
				(!Images || ImageRevision(*Images.Get()) == ImageVersion) &&
				std::all_of(Actions.begin(), Actions.end(),
					[](const auto& A)
					{
						return A.Current();
					});
		}

		void Complete()
		{
			Changed(*Bar.Get(), Plan);
		}
	};

	struct TBarAccess::TItemWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TToolBarButton> Target;
		TComponentRef<TAction> Action, PreviousAction;
		TComponentRef<TContextMenu> Popup;
		std::optional<TWriteBasis> Basis;
		std::optional<TPreparedActionLink> Link;
		std::span<const TPropertyValue> Candidate;
		TToolBarButtonStyle Kind;
		std::wstring Caption, Hint;
		int Index;
		bool Enabled, Checked, Binding;

		TItemWrite(TToolBarButton& C, std::span<const TPropertyValue> V, bool Bind)
			: Target(C)
			, Action(C.Action_)
			, PreviousAction(C.Action_)
			, Popup(C.Popup_)
			, Candidate(V)
			, Kind(C.Kind_)
			, Index(C.ImageIndex_)
			, Enabled(C.Enabled_)
			, Checked(C.Checked_)
			, Binding(Bind)
		{
			if (Binding)
			{
				const auto& Ref = std::get<TComponentRef<TComponent>>(V[0]);
				auto* A = Ref.Get();
				if (Ref.GetIdentity() && !A)
					throw std::invalid_argument("Toolbar action expired.");
				Action = A ? TComponentRef<TAction>(DescriptorReceiver<TAction>(*A)) : TComponentRef<TAction>{};
				ValidateAction(C, Action);
			}
			else
			{
				Kind = PersistedToolbarKind(std::get<std::int64_t>(V[0]));
				Caption = std::get<std::wstring>(V[1]);
				Hint = std::get<std::wstring>(V[2]);
				Index = CheckedIntegerCast<int>(std::get<std::int64_t>(V[3]));
				Enabled = std::get<bool>(V[4]);
				Checked = std::get<bool>(V[5]);
				ValidateLocal(C, Kind, Caption, Hint, Index, Enabled, Checked);
			}
			if (auto* Bar = Owner(C))
			{
				ValidateItems(*Bar, &C, Kind, Checked, Index, Action);
				const bool Meaning = Binding || Kind != C.Kind_ ||
					(!C.Action_.GetIdentity() && (Enabled != C.Enabled_ || CommandCaptionMeaningChanged(C.Caption_, Caption)));
				Basis.emplace(*Bar, Action, Meaning, Binding || Kind != C.Kind_);
				Basis->Plan.Members = PrepareMembers(*Bar, &C, Kind, Checked);
			}
			if (Binding)
				Link.emplace(PrepareActionLink(C, Action, Owner(C)));
		}

		bool IsCurrent() const override
		{
			auto* C = Target.Get();
			if (!C || (Link && !Link->Current()))
				return false;
			if (Owner(*C) != (Basis ? Basis->Bar.Get() : nullptr) || (Basis && !Basis->Current()))
				return false;
			if (Binding)
				return C->Kind_ == Kind && C->ImageIndex_ == Index && C->Checked_ == Checked;
			if (C->Action_.GetIdentity() != PreviousAction.GetIdentity() || C->Popup_.GetIdentity() != Popup.GetIdentity())
				return false;
			if (Kind == TToolBarButtonStyle::Separator && C->OnClick_.GetBindingKind() != TEventBindingKind::Empty)
				return false;
			return true;
		}

		void Publish() noexcept override
		{
			auto& C = *Target.Get();
			if (Binding)
			{
				PublishAction(C, Action);
				Link->Publish();
			}
			else
				PublishLocal(C, Kind, Caption, Hint, Index, Enabled, Checked);
		}

		void Complete() override
		{
			TProjectionFailureScope Projection(TDeferredFailureSource::ToolBars);
			TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
			if (Basis)
				Basis->Complete();
			TCallbackFailureScope::Check();
			if (!Target)
				throw std::logic_error("Prepared Toolbar item publication was superseded.");
			const auto& C = *Target.Get();
			if (Binding)
			{
				if (C.Action_.Get() != Action.Get())
					throw std::logic_error("Prepared Toolbar Action publication was superseded.");
			}
			else if (C.Kind_ != Kind || C.Caption_ != std::get<std::wstring>(Candidate[1]) || C.Hint_ != std::get<std::wstring>(Candidate[2]) ||
				C.ImageIndex_ != Index || C.Enabled_ != Enabled || C.Checked_ != Checked)
				throw std::logic_error("Prepared Toolbar presentation was superseded.");
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TBarAccess::PrepareItemWrite(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TItemWrite>(DescriptorReceiver<TToolBarButton>(C), V, false);
	}

	std::unique_ptr<TPreparedPropertyWrite> TBarAccess::PrepareActionWrite(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TItemWrite>(DescriptorReceiver<TToolBarButton>(C), V, true);
	}

	struct TBarAccess::TImagesBinding
	{
		TComponentRef<TImageList> Images;
		std::shared_ptr<TImageState> Source;
		TImageMembershipWrite Membership;
		std::uint64_t Revision = 0;
		std::shared_ptr<TImageProjection> Projection;

		bool Current() const
		{
			return Membership.Current() && (Source ? TImageAccess::Current(Images, Source, Revision) : !Images.GetIdentity());
		}

		void Publish(TToolBar& C) noexcept
		{
			Membership.Publish();
			C.Images_ = Images;
			TToolbarImageDelivery::Publish(C, C.Handle_, C.NativeGeneration_, Detail::TBarAccess::State(C), 0, Projection);
		}
	};

	TBarAccess::TImagesBinding TBarAccess::PrepareImagesBinding(TToolBar& C, TComponentRef<TImageList> Value)
	{
		TImagesBinding P;
		P.Images = Value;
		if (Value.GetIdentity() && !Value)
			throw std::invalid_argument("Toolbar image list expired.");
		if (auto* Images = Value.Get())
		{
			C.CheckRelationship(*Images);
			if (Images->GetMode() != C.GetMode())
				throw std::invalid_argument("Toolbar images require the same mode.");
			for (std::size_t I = 0; I < C.GetItemCount(); ++I)
				if ((C.GetItem(I).GetImageIndex() >= 0 && static_cast<std::size_t>(C.GetItem(I).GetImageIndex()) >= Images->GetCount()) ||
					(C.GetItem(I).GetLocalImageIndex() >= 0 && static_cast<std::size_t>(C.GetItem(I).GetLocalImageIndex()) >= Images->GetCount()))
					throw std::out_of_range("Toolbar image index is outside its image list.");
			P.Source = Images->State_;
			P.Revision = P.Source->Revision;
		}
		P.Membership.Bind(std::weak_ptr<TNativeControlOwner>(Detail::TBarAccess::State(C)), std::array{ C.Images_ }, std::array{ Value });
		if (C.Handle_ && Value)
			P.Projection = TImageAccess::ToolbarImages(*Value.Get(), *C.GetWindowDpi());
		return P;
	}

	struct TBarAccess::TToolbarWrite final : TPreparedPropertyWrite
	{
		TWriteBasis Basis;
		std::optional<TImagesBinding> Images;
		bool ShowCaptions = false;

		TToolbarWrite(TToolBar& C, bool V)
			: Basis(C, {}, V != C.ShowCaptions_)
			, ShowCaptions(V)
		{
		}

		TToolbarWrite(TToolBar& C, TComponentRef<TImageList> V)
			: Basis(C, {}, false)
			, Images(PrepareImagesBinding(C, V))
		{
		}

		bool IsCurrent() const override
		{
			return Basis.Current() && (!Images || Images->Current());
		}

		void Publish() noexcept override
		{
			if (Images)
				Images->Publish(*Basis.Bar.Get());
			else
				PublishShowCaptions(*Basis.Bar.Get(), ShowCaptions);
		}

		void Complete() override
		{
			TProjectionFailureScope Projection(TDeferredFailureSource::ToolBars);
			TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
			Basis.Complete();
			TCallbackFailureScope::Check();
			if (!Basis.Bar || (Images ? Basis.Bar.Get()->Images_.Get() != Images->Images.Get() : Basis.Bar.Get()->ShowCaptions_ != ShowCaptions))
				throw std::logic_error("Prepared Toolbar publication was superseded.");
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TBarAccess::PrepareShowCaptionsWrite(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TToolbarWrite>(DescriptorReceiver<TToolBar>(C), std::get<bool>(V[0]));
	}

	struct TBarAccess::TDrawingStyleWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TToolBar> Target;
		TBarDrawingStyle Before;
		TBarDrawingStyle After;

		TDrawingStyleWrite(TToolBar& Bar, TBarDrawingStyle Value)
			: Target(Bar)
			, Before(Bar.DrawingStyle_)
			, After(Value)
		{
			Bar.CheckMutable();
		}

		bool IsCurrent() const override
		{
			return Target && Target.Get()->DrawingStyle_ == Before;
		}

		void Publish() noexcept override
		{
			Target.Get()->DrawingStyle_ = After;
		}

		void Complete() override
		{
			DrawingStyleChanged(*Target.Get());
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TBarAccess::PrepareDrawingStyleWrite(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TDrawingStyleWrite>(DescriptorReceiver<TToolBar>(C), BarDrawingStyle(V[0]));
	}

	std::unique_ptr<TPreparedPropertyWrite> TBarAccess::PrepareImagesWrite(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		const auto& Ref = std::get<TComponentRef<TComponent>>(V[0]);
		auto* Images = Ref.Get();
		if (Ref.GetIdentity() && !Images)
			throw std::invalid_argument("Toolbar image list expired.");
		return std::make_unique<TToolbarWrite>(DescriptorReceiver<TToolBar>(C),
			Images ? TComponentRef<TImageList>(DescriptorReceiver<TImageList>(*Images)) : TComponentRef<TImageList>{});
	}

	struct TPopupAccess::TToolbarWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TToolBarButton> Target;
		TComponentRef<TContextMenu> Old, Next;
		std::shared_ptr<TMenuState> OldState, NextState;
		std::shared_ptr<const TPopupConsumers> PreviousOld, PreviousNext, Removed, Added;
		std::vector<TControlWrite::TConsumer> Consumers;
		std::optional<TBarAccess::TWriteBasis> Basis;
		TToolBarButtonStyle Kind;
		std::uint64_t OldMeaning = 0, NextMeaning = 0;

		TToolbarWrite(TToolBarButton& C, TComponentRef<TContextMenu> V)
			: Target(C)
			, Old(C.Popup_)
			, Next(V)
			, Kind(C.Kind_)
		{
			ValidateToolbar(C, V);
			if (Old)
			{
				OldState = Old.Get()->State_;
				PreviousOld = OldState->Consumers;
				OldMeaning = OldState->Meaning;
				Removed = PrepareConsumers(PreviousOld, Consumer(C), false);
			}
			if (Next)
			{
				NextState = Next.Get()->State_;
				PreviousNext = NextState->Consumers;
				NextMeaning = NextState->Meaning;
				Added = PrepareConsumers(PreviousNext, Consumer(C), true);
			}
			Consumers.emplace_back(Consumer(C));
			for (const auto& Registry : { PreviousOld, PreviousNext })
				if (Registry)
					for (const auto& Ref : *Registry)
						if (Ref)
							Consumers.emplace_back(Ref);
			if (auto* Bar = TBarAccess::Owner(C))
				Basis.emplace(*Bar, TComponentRef<TAction>{}, true, true);
		}

		bool IsCurrent() const override
		{
			auto* C = Target.Get();
			if (!C || C->Kind_ != Kind)
				return false;
			if (TBarAccess::Owner(*C) != (Basis ? Basis->Bar.Get() : nullptr) || (Basis && !Basis->Current()))
				return false;
			if (OldState && (!Old || OldState->Meaning != OldMeaning || OldState->Consumers != PreviousOld))
				return false;
			if (NextState && (!Next || NextState->Meaning != NextMeaning || NextState->Consumers != PreviousNext))
				return false;
			return std::all_of(Consumers.begin(), Consumers.end(),
				[](const auto& Entry)
				{
					return Entry.Current();
				});
		}

		void Publish() noexcept override
		{
			PublishToolbar(*Target.Get(), Next, Removed, Added);
		}

		void Complete() override
		{
			TProjectionFailureScope Projection(TDeferredFailureSource::ToolBars);
			TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
			if (Basis)
				Basis->Complete();
			TCallbackFailureScope::Check();
			if (!Target || Target.Get()->Popup_.GetIdentity() != Next.GetIdentity() || (Next.GetIdentity() && !Next))
				throw std::logic_error("Prepared Dropdown publication was superseded.");
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TPopupAccess::PrepareToolbar(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		const auto& Ref = std::get<TComponentRef<TComponent>>(V[0]);
		auto* Menu = Ref.Get();
		if (Ref.GetIdentity() && !Menu)
			throw std::invalid_argument("DropDownMenu requires a live Context Menu.");
		return std::make_unique<TToolbarWrite>(DescriptorReceiver<TToolBarButton>(C),
			Menu ? TComponentRef<TContextMenu>(DescriptorReceiver<TContextMenu>(*Menu)) : TComponentRef<TContextMenu>{});
	}
}

void TToolBar::SetImages(TComponentRef<TImageList> Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Value.GetIdentity() && !Value)
		throw std::invalid_argument("Toolbar image list expired.");
	if (Images_.GetIdentity() == Value.GetIdentity())
		return;
	auto Binding = Detail::TBarAccess::PrepareImagesBinding(*this, Value);
	auto Plan = Detail::TBarAccess::PrepareChange(*this, false);
	Plan.CheckCurrent();
	if (!Binding.Current())
		throw std::logic_error("Toolbar images preparation was superseded.");
	Binding.Publish(*this);
	Detail::TBarAccess::Changed(*this, Plan);
}
