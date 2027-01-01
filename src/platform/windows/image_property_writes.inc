namespace Detail
{
	struct TImageClientStamp
	{
		struct TActionSource
		{
			TComponentRef<TActionList> Self;
			TComponentRef<TImageList> Images;
			std::vector<std::pair<TComponentRef<TAction>, int>> Actions;

			explicit TActionSource(TActionList& C)
				: Self(C)
				, Images(C.GetImages())
			{
				for (std::size_t I = 0; I < C.GetActionCount(); ++I)
				{
					auto& A = C.GetAction(I);
					Actions.emplace_back(TComponentRef<TAction>(A), A.GetImageIndex());
				}
			}

			bool Current() const
			{
				auto* C = Self.Get();
				if (!C || C->GetImages().Get() != Images.Get() || C->GetActionCount() != Actions.size())
					return false;
				for (std::size_t I = 0; I < Actions.size(); ++I)
					if (&C->GetAction(I) != Actions[I].first.Get() || C->GetAction(I).GetImageIndex() != Actions[I].second)
						return false;
				return true;
			}
		};

		struct TButtonSource
		{
			std::shared_ptr<TWidgetState> State;
			TComponentRef<TButtonControl> Self;
			TComponentRef<TAction> Action;
			std::uint64_t Generation;
			std::optional<TDpi> Dpi;

			TButtonSource(std::shared_ptr<TWidgetState> S, TButtonControl& C)
				: State(std::move(S))
				, Self(C)
				, Action(C.GetAction())
				, Generation(State->Generation)
				, Dpi(C.GetWindowDpi())
			{
			}

			bool Current() const
			{
				return Self && State->Self.Get() == Self.Get() && State->Generation == Generation && Self.Get()->GetAction().Get() == Action.Get() &&
					Self.Get()->GetWindowDpi() == Dpi;
			}
		};
	};

	struct TImageAccess::TDataWrite : TViewSource
	{
		const std::uint64_t MembershipRevision;
		TMenuImages Menus;
		std::vector<std::shared_ptr<const TMenuImage>> MenuCandidates;
		std::vector<TComponentRef<TActionList>> ActionRegistry;
		std::vector<std::weak_ptr<TNativeControlOwner>> OwnerRegistry;
		std::vector<std::weak_ptr<TWidgetState>> ButtonRegistry;
		std::vector<std::weak_ptr<TButtonContent>> ContentRegistry;
		std::vector<std::weak_ptr<TTreeState>> TreeRegistry;
		std::vector<std::weak_ptr<TListViewState>> ListRegistry;
		std::vector<TComponentRef<TComponent>> ClientOwners;

		void AddClient(TComponent& C)
		{
			if (std::none_of(ClientOwners.begin(), ClientOwners.end(),
					[&](const auto& Ref)
					{
						return Ref.Get() == &C;
					}))
				ClientOwners.emplace_back(C);
		}

		static TEntries ValuesEntries(std::span<const TPropertyValue> V)
		{
			const auto& Data = std::get<TImageCollection>(V[5]);
			TEntries Result;
			Result.reserve(Data.GetCount());
			for (std::size_t I = 0; I < Data.GetCount(); ++I)
				Result.push_back(Data.GetAsset(I));
			return Result;
		}

		TDataWrite(TImageList& C, std::span<const TPropertyValue> V)
			: TDataWrite(C, ValuesEntries(V), ImageSourceValues(V), ImageDisplayValues(V), ImageDepth(std::get<std::int64_t>(V[4])))
		{
		}

		TDataWrite(TImageList& C, TEntries Values, TPixelSize Source, TLogicalSize Display, TImageColorDepth Color)
			: TViewSource(C, std::move(Values), Source, Display, Color, TViewSource::TMode::Candidate)
			, MembershipRevision(State->MembershipRevision)
			, ActionRegistry(State->GetActions())
			, OwnerRegistry(State->GetClients())
			, ButtonRegistry(State->GetButtons())
			, ContentRegistry(State->GetButtonContents())
			, TreeRegistry(State->GetTrees())
			, ListRegistry(State->GetLists())
		{
			if (Revision == UINT64_MAX)
				throw std::overflow_error("Image revision exhausted.");
			for (const auto& Ref : State->GetButtonLists())
				if (auto* Buttons = Ref.Get())
					AddClient(*Buttons);
			for (const auto& Ref : State->GetHeaders())
				if (auto* Header = Ref.Get())
					AddClient(*Header);
			for (const auto& Ref : State->GetCoolBars())
				if (auto* Bar = Ref.Get())
					AddClient(*Bar);
			for (const auto& Ref : State->GetCategoryGroups())
				if (auto* Group = Ref.Get())
					AddClient(*Group);
			for (const auto& Ref : State->GetTabControls())
				if (auto* Client = Ref.Get())
					AddClient(*Client);
			for (const auto& Ref : State->GetButtonedEdits())
				if (auto* Client = Ref.Get())
					AddClient(*Client);
			for (const auto& Ref : State->GetPageControls())
				if (auto* Client = Ref.Get())
					AddClient(*Client);
			for (const auto& Ref : State->GetContextMenus())
				if (auto* Client = Ref.Get())
					AddClient(*Client);
			for (const auto& Ref : State->GetMainMenus())
				if (auto* Client = Ref.Get())
					AddClient(*Client);
			for (const auto& Ref : State->GetImageCombos())
				if (auto* Client = Ref.Get())
					AddClient(*Client);
			for (const auto& Ref : State->GetTrays())
				if (Ref)
					AddClient(*Ref.Get());
			for (const auto& Ref : State->GetSubscribers())
				if (auto Client = Ref.lock(); Client && Client->Self)
					AddClient(*Client->Self.Get());
			for (const auto& Ref : ActionRegistry)
				if (auto* Client = Ref.Get())
					AddClient(*Client);
			const auto Collect = [&](const auto& Registry)
			{
				for (const auto& Weak : Registry)
					if (auto S = Weak.lock())
						if (auto* Client = S->Self.Get())
							AddClient(*Client);
			};
			Collect(ContentRegistry);
			Collect(OwnerRegistry);
			Collect(ButtonRegistry);
			Collect(TreeRegistry);
			Collect(ListRegistry);
			for (const auto& View : Previous)
				if (View.Revision == Revision && !View.Projection.expired())
					if (View.Slot < 0 || static_cast<std::size_t>(View.Slot) < Entries.size())
						(void)PrepareView(*this, View.Dpi, View.Slot);
			if (!IsCurrent())
				throw std::logic_error("Image preparation was superseded.");
		}

		template<class T>
		static bool SameRegistry(const std::vector<std::weak_ptr<T>>& A, const std::vector<std::weak_ptr<T>>& B)
		{
			if (A.size() != B.size())
				return false;
			for (std::size_t I = 0; I < A.size(); ++I)
				if (A[I].owner_before(B[I]) || B[I].owner_before(A[I]))
					return false;
			return true;
		}

		bool IsCurrent() const
		{
			if (!Current(Self, State, Revision) || State->MembershipRevision != MembershipRevision ||
				State->GetActions().size() != ActionRegistry.size() || !SameRegistry(State->GetClients(), OwnerRegistry) ||
				!SameRegistry(State->GetButtons(), ButtonRegistry) || !SameRegistry(State->GetButtonContents(), ContentRegistry) ||
				!SameRegistry(State->GetTrees(), TreeRegistry) || !SameRegistry(State->GetLists(), ListRegistry))
				return false;
			for (std::size_t I = 0; I < ActionRegistry.size(); ++I)
				if (State->GetActions()[I].Get() != ActionRegistry[I].Get())
					return false;
			return true;
		}

		void Publish() noexcept
		{
			PublishData(*Self.Get(), Entries, Views, Menus, Size, Display, Depth);
			Decoded.clear();
		}
	};
}
