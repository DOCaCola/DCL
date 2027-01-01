namespace Detail
{
	namespace ImageMembershipEntries
	{
		template<class T>
		bool Same(const std::weak_ptr<T>& A, const std::weak_ptr<T>& B) noexcept
		{
			return !A.owner_before(B) && !B.owner_before(A);
		}

		template<class T>
		bool Same(const TComponentRef<T>& A, const TComponentRef<T>& B) noexcept
		{
			return A.GetIdentity() == B.GetIdentity();
		}

		// Constructors can bind images before the receiver is ready for notifications.
		template<class T>
		bool Live(const TComponentRef<T>& Value)
		{
			return TPropertyReceiver<T>::HasModel(Value);
		}

		template<class T>
		bool Live(const std::weak_ptr<T>& Value)
		{
			const auto State = Value.lock();
			return State && Live(State->Self);
		}
	}

	template<>
	std::vector<std::weak_ptr<TNativeControlOwner>>& TImageMembershipWrite::Registry(TImageState& S)
	{
		return S.Clients_;
	}

	template<>
	std::vector<std::weak_ptr<TWidgetState>>& TImageMembershipWrite::Registry(TImageState& S)
	{
		return S.Buttons_;
	}

	template<>
	std::vector<std::weak_ptr<TTreeState>>& TImageMembershipWrite::Registry(TImageState& S)
	{
		return S.Trees_;
	}

	template<>
	std::vector<std::weak_ptr<TListViewState>>& TImageMembershipWrite::Registry(TImageState& S)
	{
		return S.Lists_;
	}

	template<>
	std::vector<std::weak_ptr<TButtonContent>>& TImageMembershipWrite::Registry(TImageState& S)
	{
		return S.Contents_;
	}

	template<>
	std::vector<TComponentRef<TCategoryPanelGroup>>& TImageMembershipWrite::Registry(TImageState& S)
	{
		return S.CategoryGroups_;
	}

	template<>
	std::vector<TComponentRef<TCustomButtonList>>& TImageMembershipWrite::Registry(TImageState& S)
	{
		return S.ButtonLists_;
	}

	template<>
	std::vector<TComponentRef<THeaderControl>>& TImageMembershipWrite::Registry(TImageState& S)
	{
		return S.Headers_;
	}

	template<>
	std::vector<TComponentRef<TCoolBar>>& TImageMembershipWrite::Registry(TImageState& S)
	{
		return S.CoolBars_;
	}

	template<>
	std::vector<TComponentRef<TTabControl>>& TImageMembershipWrite::Registry(TImageState& S)
	{
		return S.TabControls_;
	}

	template<>
	std::vector<TComponentRef<TButtonedEdit>>& TImageMembershipWrite::Registry(TImageState& S)
	{
		return S.ButtonedEdits_;
	}

	template<>
	std::vector<TComponentRef<TPageControl>>& TImageMembershipWrite::Registry(TImageState& S)
	{
		return S.PageControls_;
	}

	template<>
	std::vector<TComponentRef<TContextMenu>>& TImageMembershipWrite::Registry(TImageState& S)
	{
		return S.ContextMenus_;
	}

	template<>
	std::vector<TComponentRef<TMainMenu>>& TImageMembershipWrite::Registry(TImageState& S)
	{
		return S.MainMenus_;
	}

	template<>
	std::vector<TComponentRef<TComboBoxEx>>& TImageMembershipWrite::Registry(TImageState& S)
	{
		return S.ImageCombos_;
	}

	template<>
	std::vector<TComponentRef<TTrayIcon>>& TImageMembershipWrite::Registry(TImageState& S)
	{
		return S.Trays_;
	}

	template<>
	std::vector<std::weak_ptr<TImageSubscriber>>& TImageMembershipWrite::Registry(TImageState& S)
	{
		return S.Subscribers_;
	}

	template<>
	std::vector<TComponentRef<TActionList>>& TImageMembershipWrite::Registry(TImageState& S)
	{
		return S.Actions_;
	}

	void TImageMembershipWrite::Bind(
		const TClient& Client, std::span<const TComponentRef<TImageList>> Before, std::span<const TComponentRef<TImageList>> After)
	{
		using TImages = TComponentRef<TImageList>;
		const auto Difference = [&](std::span<const TImages> From, std::span<const TImages> Other, bool Add)
		{
			for (std::size_t I = 0; I < From.size(); ++I)
			{
				const auto& Ref = From[I];
				if (!Ref)
					continue;
				const auto Same = [&](const TImages& Value)
				{
					return Value.GetIdentity() == Ref.GetIdentity();
				};
				if (!std::ranges::any_of(From.first(I), Same) && !std::ranges::any_of(Other, Same))
					Stage(*Ref.Get(), Client, Add);
			}
		};
		Difference(Before, After, false);
		Difference(After, Before, true);
	}

	void TImageMembershipWrite::Stage(TImageList& Images, TClient Client, bool Add)
	{
		const auto& State = TImageAccess::State(Images);
		const auto SameRegistry = [&](const TChange& Change)
		{
			return Change.State == State && Change.Client.index() == Client.index();
		};
		const auto SameClient = [&](const TChange& Change)
		{
			return SameRegistry(Change) &&
				std::visit(
					[&](const auto& Value)
					{
						return ImageMembershipEntries::Same(Value, std::get<std::decay_t<decltype(Value)>>(Change.Client));
					},
					Client);
		};
		unsigned Registries = 1u << Client.index();
		for (std::size_t I = 0; I < Changes.Count; ++I)
			if (Changes[I].State == State)
				Registries |= 1u << Changes[I].Client.index();
		if (static_cast<std::uint64_t>(std::popcount(Registries)) > UINT64_MAX - State->MembershipRevision)
			throw std::overflow_error("Image membership revision exhausted.");
		std::size_t Additions = Add ? 1 : 0;
		for (std::size_t I = 0; I < Changes.Count; ++I)
			if (SameRegistry(Changes[I]) && Changes[I].Add && !SameClient(Changes[I]))
				++Additions;
		if (Add)
			std::visit(
				[&](const auto& Value)
				{
					auto& Registry = TImageMembershipWrite::Registry<std::decay_t<decltype(Value)>>(*State);
					Registry.reserve(Registry.size() + Additions);
				},
				Client);
		for (std::size_t I = 0; I < Changes.Count; ++I)
			if (SameClient(Changes[I]))
			{
				Changes[I].Add = Add;
				return;
			}
		Changes.Append(TChange{ TComponentRef<TImageList>(Images), State, State->MembershipRevision, std::move(Client), Add });
	}

	void TImageMembershipWrite::Register(const std::shared_ptr<TWidgetState>& State, TComponentRef<TImageList> Value)
	{
		for (std::size_t I = 0; I < Registrations.Count; ++I)
			if (Registrations[I].State == State)
			{
				Registrations[I].After = Value;
				return;
			}
		Registrations.Append(TRegistration{ State, State->RegisteredImages, Value });
	}

	bool TImageMembershipWrite::Current() const
	{
		for (std::size_t I = 0; I < Changes.Count; ++I)
		{
			const auto& Change = Changes[I];
			if (!Change.Images || TImageAccess::State(*Change.Images.Get()) != Change.State || Change.State->MembershipRevision != Change.Revision)
				return false;
		}
		for (std::size_t I = 0; I < Registrations.Count; ++I)
		{
			const auto& Registration = Registrations[I];
			if (!Registration.State->Self || Registration.State->RegisteredImages.GetIdentity() != Registration.Before.GetIdentity())
				return false;
		}
		return true;
	}

	void TImageMembershipWrite::Publish() noexcept
	{
		for (std::size_t I = 0; I < Changes.Count; ++I)
		{
			const auto& First = Changes[I];
			const auto SameRegistry = [&](const TChange& Change)
			{
				return Change.State == First.State && Change.Client.index() == First.Client.index();
			};
			bool Seen = false;
			for (std::size_t J = 0; J < I && !Seen; ++J)
				Seen = SameRegistry(Changes[J]);
			if (Seen)
				continue;
			std::visit(
				[&](const auto& Kind)
				{
					using T = std::decay_t<decltype(Kind)>;
					auto& Registry = TImageMembershipWrite::Registry<T>(*First.State);
					bool Modified = false;
					for (std::size_t J = I; J < Changes.Count; ++J)
						if (SameRegistry(Changes[J]))
						{
							const auto& Client = std::get<T>(Changes[J].Client);
							const auto Matches = [&](const T& Entry)
							{
								return ImageMembershipEntries::Same(Entry, Client);
							};
							if (!Changes[J].Add)
								Modified |= std::erase_if(Registry, Matches) > 0;
							else if (std::none_of(Registry.begin(), Registry.end(), Matches))
							{
								Registry.push_back(Client);
								Modified = true;
							}
						}
					std::size_t Kept = 0;
					for (std::size_t K = 0; K < Registry.size(); ++K)
					{
						if (!ImageMembershipEntries::Live(Registry[K]) ||
							std::any_of(Registry.begin(), Registry.begin() + Kept,
								[&](const T& Entry)
								{
									return ImageMembershipEntries::Same(Entry, Registry[K]);
								}))
							continue;
						if (Kept != K)
							Registry[Kept] = std::move(Registry[K]);
						++Kept;
					}
					if (Kept != Registry.size())
					{
						Registry.erase(Registry.begin() + Kept, Registry.end());
						Modified = true;
					}
					if (Modified)
						++First.State->MembershipRevision;
				},
				First.Client);
		}
		for (std::size_t I = 0; I < Registrations.Count; ++I)
			Registrations[I].State->RegisteredImages = Registrations[I].After;
	}
}
