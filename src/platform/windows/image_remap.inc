namespace Detail
{
	struct TImageAccess::TRemapWrite final
		: TPreparedPropertyWrite
		, TSourceCandidate
		, TImageRemapContext
	{
		struct TSource
		{
			std::unique_ptr<TDataWrite> Data;
			bool Changed;
		};

		struct TActionIndex
		{
			TComponentRef<TAction> Action;
			int Before, After;
			TComponentRef<TActionList> List;
			TComponentRef<TImageList> Images;
			std::uint64_t ImageVersion;

			TActionIndex(TAction& A, int Next)
				: Action(A)
				, Before(A.GetImageIndex())
				, After(Next)
				, List(A.GetActionList())
				, Images(List ? List.Get()->GetImages() : TComponentRef<TImageList>{})
				, ImageVersion(Images ? ImageRevision(*Images.Get()) : 0)
			{
			}

			bool Current() const
			{
				return Action && Action.Get()->GetImageIndex() == Before && Action.Get()->GetActionList().Get() == List.Get() &&
					(!List || List.Get()->GetImages().Get() == Images.Get()) && (!Images || ImageRevision(*Images.Get()) == ImageVersion);
			}
		};

		std::vector<TImageListEditRequest> Requests;
		std::vector<TSource> Sources;
		std::vector<TDataWrite*> SourceRefs;
		std::vector<TActionIndex> Actions;
		std::vector<std::unique_ptr<TPreparedOwnerImageRemap>> Owners;
		std::vector<TImageClientStamp::TActionSource> ActionLists;
		std::vector<std::pair<TComponentRef<TComponent>, std::unique_ptr<TPreparedPropertyWrite>>> Extra;
		std::unique_ptr<TImageSourceChange> Native;
		bool Changes = false;

		TDataWrite* Data(TComponentRef<TImageList> Ref) override
		{
			if (auto* S = Source(Ref); S && S->Changed)
				return S->Data.get();
			return nullptr;
		}

		std::span<TDataWrite* const> AllData() const override
		{
			return SourceRefs;
		}

		bool Remapping() const noexcept override
		{
			return true;
		}

		bool SameMapping(TComponentRef<TImageList> A, TComponentRef<TImageList> B) const override
		{
			const auto* Left = Find(A);
			const auto* Right = Find(B);
			return Left && Right && Left->Value.OriginalToFinal == Right->Value.OriginalToFinal;
		}

		void RequireCurrent() const
		{
			if (!IsCurrent())
				throw std::logic_error("Image remapping preparation was superseded.");
		}

		const TImageListEditRequest* Find(TComponentRef<TImageList> Ref) const
		{
			for (const auto& R : Requests)
				if (R.Source.Get() == Ref.Get())
					return &R;
			return nullptr;
		}

		TSource* Source(TComponentRef<TImageList> Ref)
		{
			for (auto& S : Sources)
				if (S.Data->Self.Get() == Ref.Get())
					return &S;
			return nullptr;
		}

		int Map(TComponentRef<TImageList> Ref, int Index) const override
		{
			if (Index < 0 || !Ref)
				return Index;
			const auto* R = Find(Ref);
			if (!R)
				return Index;
			const auto& Next = R->Value.OriginalToFinal.at(static_cast<std::size_t>(Index));
			return Next ? static_cast<int>(*Next) : -1;
		}

		int ActionIndex(TAction& A) const override
		{
			for (const auto& Entry : Actions)
				if (Entry.Action.Get() == &A)
					return Entry.After;
			return A.GetImageIndex();
		}

		bool Contains(TComponentRef<TImageList> Images) const override
		{
			return Find(Images) != nullptr;
		}

		void Claim(TAction& A, TComponentRef<TImageList> Images) override
		{
			const auto Next = Map(Images, A.GetImageIndex());
			for (const auto& Entry : Actions)
				if (Entry.Action.Get() == &A)
				{
					if (Entry.After != Next)
						throw std::invalid_argument("Action image sources require the same index mapping.");
					return;
				}
			Actions.emplace_back(A, Next);
		}

		explicit TRemapWrite(std::span<const TImageListEditRequest> Input, std::span<const TImageRemapParticipant> Participants)
			: Requests(Input.begin(), Input.end())
		{
			if (Requests.empty())
				throw std::invalid_argument("Image remapping requires a source.");
			auto* First = Requests.front().Source.Get();
			if (!First || !First->IsApplicationReady())
				throw std::logic_error("Image remapping requires committed Runtime sources.");
			auto& Context = First->GetContext();
			for (std::size_t I = 0; I < Requests.size(); ++I)
			{
				auto& R = Requests[I];
				auto* C = R.Source.Get();
				if (!C || !C->IsApplicationReady() || &C->GetContext() != &Context || C->GetMode() != TCreationMode::Runtime)
					throw std::invalid_argument("Image remapping requires committed Runtime sources in one UI context.");
				for (std::size_t J = 0; J < I; ++J)
					if (Requests[J].Source.Get() == C)
						throw std::invalid_argument("Duplicate image edit source.");
				if (R.Value.OriginalToFinal.size() != C->GetCount())
					throw std::invalid_argument("Image identity mapping length differs from its source.");
				RequireEditableImageProfile(R.Value, R.ProfileEditable, C->Size_, C->DisplaySize_, C->Depth_);
				std::vector<bool> Used(R.Value.Images.GetCount(), false);
				bool Changed =
					!SameImages(C->State_->Entries, R.Value.Images) || !ImageEditProfileMatches(R.Value, C->Size_, C->DisplaySize_, C->Depth_);
				for (std::size_t J = 0; J < R.Value.OriginalToFinal.size(); ++J)
				{
					const auto Next = R.Value.OriginalToFinal[J];
					if (Next)
					{
						if (*Next >= Used.size() || *Next > INT_MAX || Used[*Next])
							throw std::invalid_argument("Image identity mapping must be injective and within the candidate.");
						Used[*Next] = true;
					}
					Changed = Changed || Next != std::optional<std::size_t>(J);
				}
				const std::array<TPropertyValue, 6> Values{ std::int64_t{ R.Value.SourceSize.Width }, std::int64_t{ R.Value.SourceSize.Height },
					std::int64_t{ R.Value.DisplaySize.Width }, std::int64_t{ R.Value.DisplaySize.Height }, ImageDepthValue(R.Value.Depth),
					R.Value.Images };
				Sources.push_back({ std::make_unique<TDataWrite>(*C, Values), Changed });
				Changes = Changes || Changed;
			}
			Initialize(Context, Participants);
		}

		void Initialize(TUiContext& Context, std::span<const TImageRemapParticipant> Participants)
		{
			if (const auto Session = ExistingSession(Context))
				for (const auto& Weak : Session->NativeOwners)
					if (auto S = Weak.lock())
						if (auto Prepared = S->PrepareImageRemap())
							Owners.push_back(std::move(Prepared));
			for (auto& S : Sources)
			{
				if (S.Changed)
					SourceRefs.push_back(S.Data.get());
				for (const auto& Ref : S.Data->ActionRegistry)
					if (auto* List = Ref.Get(); List && List->GetImages().Get() == S.Data->Self.Get())
						for (std::size_t I = 0; I < List->GetActionCount(); ++I)
							Claim(List->GetAction(I), S.Data->Self);
			}
			for (auto& Owner : Owners)
				Owner->Prepare(*this);
			for (const auto& A : Actions)
			{
				if (A.List)
				{
					const auto Images = A.List.Get()->GetImages();
					if (Images && Map(Images, A.Before) != A.After)
						throw std::invalid_argument("Action List and toolbar image mappings conflict.");
					if (std::none_of(ActionLists.begin(), ActionLists.end(),
							[&](const auto& L)
							{
								return L.Self.Get() == A.List.Get();
							}))
						ActionLists.emplace_back(*A.List.Get());
				}
				for (const auto& Owner : Owners)
					Owner->ValidateAction(*A.Action.Get(), A.Before, A.After, *this);
			}
			if (Changes)
			{
				Native = std::make_unique<TImageSourceChange>(*this);
				Native->Prepare();
			}
			if (Changes)
				for (const auto& Participant : Participants)
				{
					RequireCurrent();
					if (!Participant.Owner || !Participant.Owner.Get()->IsApplicationReady() || &Participant.Owner.Get()->GetContext() != &Context ||
						Participant.Owner.Get()->GetMode() != TCreationMode::Runtime || !Participant.Prepare)
						throw std::invalid_argument("Image remap participants require a committed Runtime owner and preparer.");
					for (const auto& Entry : Extra)
						if (Entry.first.Get() == Participant.Owner.Get())
							throw std::invalid_argument("Duplicate image remap participant.");
					auto Plan = ApplicationCallback(
						[&]
						{
							return Participant.Prepare(Requests);
						});
					if (!Plan)
						throw std::logic_error("Image remap participant returned no operation.");
					Extra.emplace_back(Participant.Owner, std::move(Plan));
					RequireCurrent();
				}
			RequireCurrent();
		}

		bool IsCurrent() const override
		{
			if (Native && !Native->IsCurrent())
				return false;
			for (const auto& E : Extra)
				if (!E.first ||
					!ApplicationCallback(
						[&]
						{
							return E.second->IsCurrent();
						}) ||
					!E.first)
					return false;
			for (const auto& E : Extra)
				if (!E.first)
					return false;
			for (const auto& S : Sources)
				if (!S.Data->IsCurrent())
					return false;
			for (const auto& A : Actions)
				if (!A.Current())
					return false;
			for (const auto& A : ActionLists)
				if (!A.Current())
					return false;
			for (const auto& Owner : Owners)
				if (!Owner->IsCurrent())
					return false;
			return true;
		}

		void Publish() noexcept override
		{
			for (auto& S : Sources)
				if (S.Changed)
					S.Data->Publish();
			for (const auto& A : Actions)
				TCommandAccess::PublishActionScalar(*A.Action.Get(), TCommandAccess::TActionProperty::ImageIndex, A.After);
			for (const auto& Owner : Owners)
				Owner->Publish();
			if (Native)
				Native->Publish();
			for (auto& E : Extra)
				E.second->Publish();
		}

		void Complete() override
		{
			TProjectionFailureScope ProjectionScope(TDeferredFailureSource::CommandViews);
			TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
			std::exception_ptr Failure;
			const auto Attempt = [&](auto&& Work)
			{
				try
				{
					Work();
				}
				catch (...)
				{
					if (!Failure)
						Failure = std::current_exception();
				}
			};
			if (Native)
				Attempt(
					[&]
					{
						Native->Complete();
					});
			for (auto& E : Extra)
				if (E.first)
					Attempt(
						[&]
						{
							ApplicationCallback(
								[&]
								{
									E.second->Complete();
								});
						});
			TCallbackFailureScope::Check();
			if (Failure)
				std::rethrow_exception(Failure);
			if (Native)
				TImageAccess::CompleteNotifications(Native->Notifications);
			TCallbackFailureScope::Check();
		}
	};

	struct TImageAccess::TSourceWrite final
		: TPreparedPropertyWrite
		, TSourceCandidate
	{
		std::unique_ptr<TDataWrite> Source;
		std::array<TDataWrite*, 1> Sources;
		TImageSourceChange Native;

		explicit TSourceWrite(std::unique_ptr<TDataWrite> Value)
			: Source(std::move(Value))
			, Sources{ Source.get() }
			, Native(*this)
		{
			Native.Prepare();
		}

		TDataWrite* Data(TComponentRef<TImageList> Ref) override
		{
			return Ref.Get() == Source->Self.Get() ? Source.get() : nullptr;
		}

		std::span<TDataWrite* const> AllData() const override
		{
			return Sources;
		}

		bool IsCurrent() const override
		{
			return Native.IsCurrent();
		}

		void Publish() noexcept override
		{
			Source->Publish();
			Native.Publish();
		}

		void Complete() override
		{
			TProjectionFailureScope ProjectionScope(TDeferredFailureSource::CommandViews);
			TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
			std::exception_ptr Failure;
			try
			{
				Native.Complete();
			}
			catch (...)
			{
				Failure = std::current_exception();
			}
			TCallbackFailureScope::Check();
			if (Failure)
				std::rethrow_exception(Failure);
			TImageAccess::CompleteNotifications(Native.Notifications);
			TCallbackFailureScope::Check();
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TImageAccess::PrepareData(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TSourceWrite>(std::make_unique<TDataWrite>(DescriptorReceiver<TImageList>(C), V));
	}

	void TImageAccess::Commit(TImageList& C, TEntries Values, TPixelSize Source, TLogicalSize Display, TImageColorDepth Depth)
	{
		TSourceWrite Prepared(std::make_unique<TDataWrite>(C, std::move(Values), Source, Display, Depth));
		if (!Prepared.IsCurrent())
			throw TImageError(TImageErrorCode::Superseded, "Image edit was superseded.");
		Prepared.Publish();
		Prepared.Complete();
	}
}

struct TPreparedImageListEdit::TStorage
{
	std::unique_ptr<Detail::TImageAccess::TRemapWrite> Operation;
	bool Attempted = false, Published = false;
};

TPreparedImageListEdit::TPreparedImageListEdit(std::unique_ptr<TStorage> Value)
	: Storage_(std::move(Value))
{
}

TPreparedImageListEdit::~TPreparedImageListEdit() = default;
TPreparedImageListEdit::TPreparedImageListEdit(TPreparedImageListEdit&&) noexcept = default;
TPreparedImageListEdit& TPreparedImageListEdit::operator=(TPreparedImageListEdit&&) noexcept = default;

bool TPreparedImageListEdit::HasChanges() const noexcept
{
	return Storage_ && Storage_->Operation->Changes;
}

bool TPreparedImageListEdit::WasPublished() const noexcept
{
	return Storage_ && Storage_->Published;
}

bool TPreparedImageListEdit::IsCurrent() const
{
	if (!Storage_ || Storage_->Attempted)
		return false;
	const auto Ref = Storage_->Operation->Requests.front().Source;
	if (!Ref)
		return false;
	TDispatchScope Scope(Ref.Get()->GetContext());
	return Storage_->Operation->IsCurrent();
}

void TPreparedImageListEdit::Apply()
{
	(void)ApplyGuarded({});
}

bool TPreparedImageListEdit::ApplyGuarded(const std::function<bool()>& Current)
{
	if (!Storage_ || Storage_->Attempted)
		throw std::logic_error("Prepared image remap is no longer usable.");
	auto& Data = *Storage_;
	Data.Attempted = true;
	const auto Ref = Data.Operation->Requests.front().Source;
	if (!Ref)
		throw std::logic_error("Image remap source expired.");
	TDispatchScope Scope(Ref.Get()->GetContext());
	if (!Data.Operation->IsCurrent())
		throw std::logic_error("Prepared image remap was superseded.");
	if (!Data.Operation->Changes)
		return true;
	if (Current && !Current())
		return false;
	Data.Operation->Publish();
	Data.Published = true;
	Data.Operation->Complete();
	return true;
}

TPreparedImageListEdit PrepareImageListEdit(std::span<const TImageListEditRequest> Requests, std::span<const TImageRemapParticipant> Participants)
{
	if (Requests.empty() || !Requests.front().Source)
		throw std::invalid_argument("Image remapping requires a live source.");
	TDispatchScope Scope(Requests.front().Source.Get()->GetContext());
	auto Data = std::make_unique<TPreparedImageListEdit::TStorage>();
	Data->Operation = std::make_unique<Detail::TImageAccess::TRemapWrite>(Requests, Participants);
	return TPreparedImageListEdit(std::move(Data));
}
