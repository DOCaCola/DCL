namespace Detail
{
	struct TCollectionAccess::TSheetCaptionWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TTabSheet> Target;
		TComponentRef<TPageControl> Owner;
		std::shared_ptr<TPreparedPages> Plan;
		std::wstring Caption, Projection;
		std::uint64_t CaptionRevision, NativeGeneration, OwnerGeneration = 0, Published = 0;

		TSheetCaptionWrite(TTabSheet& C, std::wstring Value)
			: Target(C)
			, Owner(C.Sheet_->Control)
			, Caption(std::move(Value))
			, Projection(Caption)
			, CaptionRevision(C.CaptionRevision_)
			, NativeGeneration(C.NativeGeneration_)
		{
			ValidatePageCaption(Caption);
			if (CaptionRevision == UINT64_MAX)
				throw std::overflow_error("Control caption revision exhausted.");
			if (auto* P = Owner.Get())
			{
				OwnerGeneration = P->Widget_->Generation;
				Plan = PreparePages(*P, P->Pages_->Active, P->Pages_->Configured, nullptr, nullptr, &C, &Caption);
			}
		}

		bool IsCurrent() const override
		{
			auto* C = Target.Get();
			if (!C || C->CaptionRevision_ != CaptionRevision || C->NativeGeneration_ != NativeGeneration || C->Sheet_->Control.Get() != Owner.Get())
				return false;
			return !Plan || (Owner && Owner.Get()->Pages_->Revision == Plan->Revision && Owner.Get()->Widget_->Generation == OwnerGeneration);
		}

		void Publish() noexcept override
		{
			Published = TControlAccess::AdvanceCaption(*Target.Get());
			PublishSheetCaption(*Target.Get(), Caption, Owner.Get(), Plan.get());
		}

		void Complete() override
		{
			if (Owner)
			{
				ProjectPagesNoThrow(*Owner.Get());
				if (!Target || !Owner || Target.Get()->CaptionRevision_ != Published || Owner.Get()->Pages_->Revision != Plan->Revision + 1)
					throw std::logic_error("Prepared sheet caption was superseded.");
			}
			else
			{
				auto& C = *Target.Get();
				TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
				TDeferredAccess::ProjectCommandView(C, TDeferredFailureSource::ControlViews,
					[&]
					{
						C.TWinControl::ApplyCaption(Projection);
						TCallbackFailureScope::Check();
					});
				if (!Target || Target.Get()->CaptionRevision_ != Published)
					throw std::logic_error("Prepared sheet caption was superseded.");
			}
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TCollectionAccess::PrepareSheetCaption(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TSheetCaptionWrite>(DescriptorReceiver<TTabSheet>(C), std::get<std::wstring>(V[0]));
	}

	struct TCollectionAccess::TActivePageWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TPageControl> Target;
		std::shared_ptr<TPageState> State;
		std::shared_ptr<TPreparedPages> Plan;
		TComponentRef<TTabSheet> Candidate, Configured, Previous;
		TComponentRef<TTabSheet> Header;
		bool TabVisible = true;
		TComponentRef<TWinControl> SavedFocus;
		std::uint64_t Revision, Generation, Published = 0;
		HWND Focus;
		bool MoveFocus = false, ConfigurationOnly = false;

		TActivePageWrite(TPageControl& C, TComponentRef<TTabSheet> Value, TComponentRef<TTabSheet> ChangedHeader = {}, bool Visible = true)
			: Target(C)
			, State(C.Pages_)
			, Configured(Value)
			, Previous(State->Active)
			, Header(ChangedHeader)
			, TabVisible(Visible)
			, Revision(State->Revision)
			, Generation(C.Widget_->Generation)
			, Focus(GetFocus())
		{
			if (Value.GetIdentity() && !Value)
				throw std::invalid_argument("Page candidate expired.");
			if (Header)
			{
				Candidate = Previous;
				if (!TabVisible && Header.Get() == Previous.Get() && C.GetMode() == TCreationMode::Runtime)
				{
					const auto Index = PageIndex(*State, Header.GetIdentity());
					auto Next = FindHeader(*State, Index + 1, true);
					if (!Next && Index)
						Next = FindHeader(*State, Index - 1, false);
					if (Next)
						Candidate = Next;
				}
			}
			else
				Candidate = Value.GetIdentity() ? Value : TPageControl::InitialPage(State->Pages);
			if (Candidate)
			{
				C.CheckRelationship(*Candidate.Get());
				PageIndex(*State, Candidate.GetIdentity());
			}
			ConfigurationOnly = !Header && State->Active.Get() == Candidate.Get();
			if (Revision == UINT64_MAX)
				throw std::overflow_error("Page revision exhausted.");
			if (ConfigurationOnly)
				return;
			Plan = PreparePages(C, Candidate, Configured);
			MoveFocus = Candidate.Get() != Previous.Get() && Previous && Focus &&
				(Focus == Previous.Get()->Handle_ || IsChild(Previous.Get()->Handle_, Focus));
			if (MoveFocus && IsChild(Previous.Get()->Handle_, Focus))
				SavedFocus = PageFocus(Focus);
		}

		bool IsCurrent() const override
		{
			auto* C = Target.Get();
			return C && C->Pages_ == State && State->Revision == Revision && C->Widget_->Generation == Generation &&
				(!Candidate.GetIdentity() || Candidate) && (ConfigurationOnly || GetFocus() == Focus);
		}

		void Publish() noexcept override
		{
			if (ConfigurationOnly)
			{
				State->Configured = Configured;
				++State->Revision;
				State->NativeChangeApproved = false;
			}
			else
			{
				if (Header)
					Header.Get()->Sheet_->TabVisible = TabVisible;
				if (SavedFocus)
					Previous.Get()->Sheet_->Focus = SavedFocus;
				PublishPages(*Target.Get(), *Plan);
				State->NativeChangeApproved = false;
			}
			Published = State->Revision;
		}

		void Complete() override
		{
			if (ConfigurationOnly)
				return;
			if (Header && !TabVisible)
				TNativeAccessibilityAccess::RetireChildSource(*Target.Get(), { TComponentRef<TComponent>(*Header.Get()), 0 });
			if (!Target || State->Revision != Published)
				return;
			if (Previous.Get() == Candidate.Get())
				ProjectPagesNoThrow(*Target.Get());
			else
				(void)FinishPageCompletion({ Target, Candidate, Previous, Published, MoveFocus, false, false, {}, Plan });
			if (Header && Target && State->Revision == Published)
				TAccessibilityAccess::Changed(*Target.Get(), std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
			if (!Target || State->Revision != Published)
				throw std::logic_error("Prepared active page was superseded.");
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TCollectionAccess::PrepareActivePage(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		const auto Ref = std::get<TComponentRef<TComponent>>(V[0]);
		auto* Page = Ref.Get();
		if (Ref.GetIdentity() && !Page)
			throw std::invalid_argument("Page candidate expired.");
		return std::make_unique<TActivePageWrite>(
			DescriptorReceiver<TPageControl>(C), Page ? TComponentRef<TTabSheet>(DescriptorReceiver<TTabSheet>(*Page)) : TComponentRef<TTabSheet>{});
	}
}
