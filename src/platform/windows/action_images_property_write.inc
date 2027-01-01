namespace Detail
{
	struct TCommandAccess::TListImagesWrite final : TPreparedPropertyWrite
	{
		TActionList* ConstructionTarget;
		TComponentRef<TActionList> Self;
		TComponentRef<TForm> Form;
		TComponentRef<TImageList> Images, PreviousImages;
		std::shared_ptr<TImageState> Source;
		std::shared_ptr<const TActionMembership::TMembers> Membership;
		std::vector<TComponentRef<TActionList>> PreviousRegistry;
		TImageMembershipWrite ImageMembership;
		std::vector<std::pair<TComponentRef<TAction>, int>> Indices;
		std::unique_ptr<TPreparedPropertyWrite> ClientIndices;
		std::vector<TCommandAccess::TFormBinding::TConsumer> Consumers;
		std::shared_ptr<TNativeSession> Session;
		TPreparedCommandInvalidation Plan;
		std::uint64_t Revision = 0;
		bool Committed;

		bool Uses(TWinControl& C) const
		{
			auto* B = ActionButton(&C);
			if (!B || TCheckAccess::CheckedControl(*B))
				return false;
			const auto A = B->GetAction();
			return A && A.Get()->GetActionList().Get() == Self.Get();
		}

		TListImagesWrite(TActionList& C, TComponentRef<TImageList> V)
			: ConstructionTarget(&C)
			, Self(C)
			, Form(C.Form_)
			, Images(V)
			, PreviousImages(C.Images_)
			, Membership(C.Membership_->Current)
			, Session(ExistingSession(C.GetContext()))
			, Committed(C.IsConstructionComplete())
		{
			if (V.GetIdentity() && !V)
				throw std::invalid_argument("Image List reference expired.");
			if (auto* I = Images.Get())
			{
				C.CheckRelationship(*I);
				if (I->GetMode() != C.GetMode())
					throw std::invalid_argument("Action List images require the same creation mode.");
				if (C.IsApplicationReady() && !I->IsApplicationReady())
					throw std::logic_error("Action List images require committed ancestry.");
				Source = I->State_;
				Revision = Source->Revision;
				PreviousRegistry = Source->GetActions();
			}
			ClientIndices = C.PrepareClientImageIndices(Images, nullptr);
			ImageMembership.Bind(Self, std::array{ PreviousImages }, std::array{ Images });
			for (const auto& Ref : *Membership)
				if (auto* A = Ref.Get())
				{
					const auto Index = A->GetImageIndex();
					if (Images && Index >= 0 && static_cast<std::size_t>(Index) >= Images.Get()->GetCount())
						throw std::out_of_range("Action image index exceeds image count.");
					Indices.emplace_back(Ref, Index);
				}
			Plan = TCommandAccess::PrepareListInvalidation(C, false);
			if (Session)
				for (const auto& Weak : Session->Widgets)
					if (auto S = Weak.lock())
						if (auto* W = S->Self.Get(); W && Uses(*W))
						{
							Consumers.push_back({ TComponentRef<TWinControl>(*W), TWidgetAccess::State(*W)->Generation });
							TButtonAccess::ImageMembership(static_cast<TButtonControl&>(*W), Images, ImageMembership);
						}
			if (!IsCurrent())
				throw std::logic_error("Action List image preparation was superseded.");
		}

		bool IsCurrent() const override
		{
			if (Committed && !Self)
				return false;
			const auto& C = *ConstructionTarget;
			if (C.Form_.Get() != Form.Get() || C.Membership_->Current != Membership || C.Images_.GetIdentity() != PreviousImages.GetIdentity() ||
				!Plan.IsCurrent() || !ImageMembership.Current())
				return false;
			if (Source)
			{
				if (!TImageAccess::Current(Images, Source, Revision) || Source->GetActions().size() != PreviousRegistry.size())
					return false;
				for (std::size_t I = 0; I < PreviousRegistry.size(); ++I)
					if (Source->GetActions()[I].Get() != PreviousRegistry[I].Get())
						return false;
			}
			if (ClientIndices && !ClientIndices->IsCurrent())
				return false;
			for (const auto& [Ref, Index] : Indices)
				if (!Ref || Ref.Get()->GetImageIndex() != Index)
					return false;
			std::size_t Count = 0;
			if (Session)
				for (const auto& Weak : Session->Widgets)
					if (auto S = Weak.lock())
						if (auto* W = S->Self.Get(); W && Uses(*W))
						{
							++Count;
							if (std::none_of(Consumers.begin(), Consumers.end(),
									[&](const auto& Entry)
									{
										return Entry.Ref.Get() == W && Entry.Generation == S->Generation;
									}))
								return false;
						}
			return Count == Consumers.size();
		}

		void Publish() noexcept override
		{
			ImageMembership.Publish();
			ConstructionTarget->Images_ = Images;
		}

		void Complete() override
		{
			TProjectionFailureScope Projection(TDeferredFailureSource::CommandViews);
			TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
			ConstructionTarget->Changed(Plan);
			if (Self)
				RefreshCommandViews(*Self.Get());
			if (!Committed || Self)
				TCommandAccess::Complete(Plan);
			TCallbackFailureScope::Check();
		}
	};

	void TCommandAccess::SetListImages(TActionList& C, TComponentRef<TImageList> V)
	{
		TListImagesWrite Plan(C, V);
		Plan.Publish();
		Plan.Complete();
	}

	std::unique_ptr<TPreparedPropertyWrite> TCommandAccess::PrepareListImages(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		const auto& Ref = std::get<TComponentRef<TComponent>>(V[0]);
		auto* I = Ref.Get();
		if (Ref.GetIdentity() && !I)
			throw std::invalid_argument("Images requires a live Image List.");
		return std::make_unique<TCommandAccess::TListImagesWrite>(
			DescriptorReceiver<TActionList>(C), I ? TComponentRef<TImageList>(DescriptorReceiver<TImageList>(*I)) : TComponentRef<TImageList>{});
	}
}
