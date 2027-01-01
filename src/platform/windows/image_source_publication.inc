namespace Detail
{
	enum class TImageClientPhase
	{
		Actions,
		Buttons,
		Toolbars,
		Trees,
		Lists,
		Menus,
		Hints
	};

	struct TPreparedImageClient : TPreparedPropertyWrite
	{
		virtual TImageClientPhase Phase() const noexcept = 0;
		virtual void PrepareNative() = 0;

		virtual void FinalizeNative()
		{
		}
	};

	struct TImageAccess::TSourceCandidate
	{
		virtual ~TSourceCandidate() = default;
		virtual TDataWrite* Data(TComponentRef<TImageList>) = 0;
		virtual std::span<TDataWrite* const> AllData() const = 0;

		virtual int Map(TComponentRef<TImageList>, int Index) const
		{
			return Index;
		}

		virtual int ActionIndex(TAction& Action) const
		{
			return Action.GetImageIndex();
		}

		virtual bool SameMapping(TComponentRef<TImageList> A, TComponentRef<TImageList> B) const
		{
			return A.Get() == B.Get();
		}

		virtual bool Remapping() const noexcept
		{
			return false;
		}
	};
	struct TImageFormWrite;

	struct TImageSourceChange
	{
		TImageAccess::TSourceCandidate& Candidate;
		TUiContext& Context;
		std::vector<TComponentRef<TComponent>> Owners;
		std::vector<std::shared_ptr<TPreparedImageClient>> Clients;
		std::vector<std::pair<TComponentRef<TForm>, TImageFormWrite*>> Forms;
		std::vector<TComponentRef<TWinControl>> Consumers;
		std::shared_ptr<TImageAccess::TNotifications> Notifications;
		std::shared_ptr<TNativeSession> Session;
		std::vector<std::weak_ptr<TNativeControlOwner>> Bars;
		std::vector<std::weak_ptr<TWidgetState>> Widgets;

		explicit TImageSourceChange(TImageAccess::TSourceCandidate& Value)
			: Candidate(Value)
			, Context(Value.AllData().front()->Self.Get()->GetContext())
		{
			const auto Sources = Candidate.AllData();
			Session = ExistingSession(Sources.front()->Self.Get()->GetContext());
			if (Session && Candidate.Remapping())
			{
				Bars = Session->NativeOwners;
				Widgets = Session->Widgets;
			}
		}

		TImageAccess::TDataWrite* Data(TComponentRef<TImageList> Source)
		{
			return Candidate.Data(Source);
		}

		void AddClient(TComponent& C)
		{
			if (std::any_of(Owners.begin(), Owners.end(),
					[&](const auto& Ref)
					{
						return Ref.Get() == &C;
					}))
				return;
			Owners.emplace_back(C);
			if (auto Plan = TImageAccess::PrepareClient(C, *this))
				Clients.push_back(std::move(Plan));
		}

		void Notify(TWinControl& C)
		{
			if (C.GetHandle() &&
				std::none_of(Consumers.begin(), Consumers.end(),
					[&](const auto& Ref)
					{
						return Ref.Get() == &C;
					}))
				Consumers.emplace_back(C);
		}

		std::size_t Count(TComponentRef<TImageList> Source)
		{
			if (auto* Value = Data(Source))
				return Value->Entries.size();
			return Source.Get()->GetCount();
		}

		int Map(TComponentRef<TImageList> Source, int Index) const
		{
			return Candidate.Map(Source, Index);
		}

		std::optional<std::size_t> Map(TComponentRef<TImageList> Source, std::optional<std::size_t> Index) const
		{
			if (!Index)
				return {};
			const auto Next = Map(Source, static_cast<int>(*Index));
			return Next < 0 ? std::optional<std::size_t>{} : static_cast<std::size_t>(Next);
		}

		int ActionIndex(TAction& Action) const
		{
			return Candidate.ActionIndex(Action);
		}

		bool PublishedCurrent(TComponentRef<TImageList> Source)
		{
			const auto* Value = Data(Source);
			return !Value || TImageAccess::Current(Value->Self, Value->State, Value->Revision + 1);
		}

		bool SourcesCurrent() const
		{
			for (auto* Source : Candidate.AllData())
				if (!Source->IsCurrent())
					return false;
			return true;
		}

		bool IsCurrent() const
		{
			if (!SourcesCurrent() || !TImageAccess::NotificationsCurrent(Notifications))
				return false;
			const auto Sources = Candidate.AllData();
			if (Candidate.Remapping())
			{
				if (ExistingSession(Sources.front()->Self.Get()->GetContext()) != Session)
					return false;
				if (Session &&
					(!TImageAccess::TDataWrite::SameRegistry(Bars, Session->NativeOwners) ||
						!TImageAccess::TDataWrite::SameRegistry(Widgets, Session->Widgets)))
					return false;
			}
			for (const auto& Client : Clients)
				if (!Client->IsCurrent())
					return false;
			return true;
		}

		void RequireCurrent() const
		{
			if (!IsCurrent())
				throw std::logic_error("Image source publication was superseded.");
		}

		TImageFormWrite* Form(TForm&);

		std::shared_ptr<const TMenuImage> MenuImage(TMenuImageRequest Request, TDpi Dpi)
		{
			auto* Source = Data(Request.Images);
			if (!Source)
				return PrepareMenuImage(Request, Dpi);
			Request.Index = Request.Action ? ActionIndex(*Request.Action.Get()) : Map(Request.Images, Request.Index);
			if (Request.Index < 0 || static_cast<std::size_t>(Request.Index) >= Source->Entries.size())
				return {};
			for (const auto& Image : Source->MenuCandidates)
				if (Image->Matches(Request, Dpi))
					return Image;
			auto Image = TImageAccess::CreateMenuImage(*Source, Dpi, Request);
			Source->MenuCandidates.push_back(Image);
			return Image;
		}

		void Prepare()
		{
			for (auto* Source : Candidate.AllData())
				for (const auto& Ref : Source->ClientOwners)
					if (auto* Owner = Ref.Get())
						AddClient(*Owner);
			for (const auto Phase : { TImageClientPhase::Trees, TImageClientPhase::Lists, TImageClientPhase::Menus, TImageClientPhase::Toolbars,
					 TImageClientPhase::Buttons, TImageClientPhase::Actions, TImageClientPhase::Hints })
				for (const auto& Client : Clients)
					if (Client->Phase() == Phase)
					{
						RequireCurrent();
						Client->PrepareNative();
					}
			for (const auto& Client : Clients)
				Client->FinalizeNative();
			for (auto* Source : Candidate.AllData())
				if (!Source->MenuCandidates.empty())
					Source->Menus = std::make_shared<const std::vector<std::shared_ptr<const TMenuImage>>>(Source->MenuCandidates);
			Notifications = TImageAccess::PrepareNotifications(Consumers);
			RequireCurrent();
		}

		void Publish() noexcept
		{
			for (const auto& Client : Clients)
				Client->Publish();
		}

		void Complete()
		{
			TCommandAccess::Publication(Context,
				[&]
				{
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
					for (const auto Phase : { TImageClientPhase::Actions, TImageClientPhase::Buttons, TImageClientPhase::Toolbars,
							 TImageClientPhase::Trees, TImageClientPhase::Lists, TImageClientPhase::Menus, TImageClientPhase::Hints })
						for (const auto& Client : Clients)
							if (Client->Phase() == Phase)
								Attempt(
									[&]
									{
										Client->Complete();
									});
					for (auto* Source : Candidate.AllData())
						Source->Menus.reset();
					for (const auto& Entry : Forms)
						if (Entry.first)
							Attempt(
								[&]
								{
									TPreparedCommandInvalidation Plan;
									Plan.State = TCommandAccess::State(*static_cast<TForm*>(Entry.first.Get()));
									TCommandAccess::Complete(Plan);
								});
					if (Failure)
						std::rethrow_exception(Failure);
				});
		}
	};

	struct TImageFormWrite final : TPreparedImageClient
	{
		TImageSourceChange& Change;
		std::shared_ptr<TFormCommands> State;
		TComponentRef<TForm> Self;
		std::uint64_t Revision, Epoch;
		HWND Window;
		TNativeCommandReservation Ids;
		std::optional<TDpi> Dpi;
		std::vector<TCommandAccess::TMenuPublication> Menus;

		TImageFormWrite(TForm& C, TImageSourceChange& Value)
			: Change(Value)
			, State(TCommandAccess::State(C))
			, Self(C)
			, Revision(State->Revision)
			, Epoch(State->Epoch)
			, Window(State->Window)
			, Ids(TCommandAccess::ReserveIds(State))
			, Dpi(C.GetWindowDpi())
		{
		}

		TImageClientPhase Phase() const noexcept override
		{
			return TImageClientPhase::Menus;
		}

		bool IsCurrent() const override
		{
			if (!Self || State->Form.Get() != Self.Get() || State->Revision != Revision || State->Epoch != Epoch || State->Window != Window ||
				!Ids->Current() || Self.Get()->GetWindowDpi() != Dpi)
				return false;
			for (const auto& Menu : Menus)
				for (const auto& Image : Menu.Value.Native->Images)
					if (Image)
					{
						if (const auto* Source = Change.Data(Image->Source))
						{
							if (Image->Revision != Source->Revision + 1)
								return false;
						}
						else if (!Image->Current())
							return false;
					}
			return true;
		}

		void PrepareNative() override
		{
			const TMenuImageResolver Resolve = [&](const TMenuImageRequest& Request, TDpi Target)
			{
				return Change.MenuImage(Request, Target);
			};
			Menus = TCommandAccess::PrepareMenuCohort(*Self.Get(), *Dpi, &Resolve, Ids);
			if (!Menus.empty())
				Change.Notify(*Self.Get());
		}

		void FinalizeNative() override
		{
		}

		void Publish() noexcept override
		{
			Ids->Publish();
		}

		void Complete() override
		{
			for (auto& Menu : Menus)
				TCommandAccess::InstallMenu(std::move(Menu.Value), Menu.Main, Epoch, TProjectionContext::Throwing);
			Menus.clear();
		}
	};

	TImageFormWrite* TImageSourceChange::Form(TForm& C)
	{
		if (C.GetMode() == TCreationMode::Design)
			return nullptr;
		AddClient(C);
		for (const auto& Entry : Forms)
			if (Entry.first.Get() == &C)
				return Entry.second;
		throw std::logic_error("Image form publication was not registered.");
	}
}

namespace Detail
{
	template<class C>
	struct TItemImagesChange final : TPreparedImageClient
	{
		struct TSlot
		{
			TComponentRef<TComponent> Item;
			int& Value;
			int Before;
			int After;
		};

		TComponentRef<C> Owner;
		TComponentRef<TImageList> Source;
		const std::uint64_t& Revision;
		std::uint64_t Before;
		std::vector<TSlot> Slots;

		TItemImagesChange(C& Control, const std::uint64_t& Version)
			: Owner(Control)
			, Source(Control.GetImages())
			, Revision(Version)
			, Before(Version)
		{
		}

		void Add(TComponent& Item, int& Index, TImageSourceChange& Change)
		{
			Slots.push_back({ TComponentRef<TComponent>(Item), Index, Index, Change.Map(Source, Index) });
		}

		TImageClientPhase Phase() const noexcept override
		{
			return std::is_same_v<C, TPageControl> ? TImageClientPhase::Lists : TImageClientPhase::Menus;
		}

		bool IsCurrent() const override
		{
			return Owner && Owner.Get()->GetImages().Get() == Source.Get() && Before == Revision &&
				std::ranges::all_of(Slots,
					[](const auto& Slot)
					{
						return Slot.Item && Slot.Value == Slot.Before;
					});
		}

		void PrepareNative() override
		{
		}

		void Publish() noexcept override
		{
			for (auto& Slot : Slots)
				Slot.Value = Slot.After;
		}

		void Complete() override
		{
			if constexpr (std::is_same_v<C, TPageControl>)
			{
				if (Owner)
					RefreshPageImages(*Owner.Get());
			}
		}
	};

	template<class C>
	std::shared_ptr<TPreparedImageClient> MenuImagesChange(C& Menu, TImageSourceChange& Change)
	{
		if (!Change.Data(Menu.GetImages()))
			return {};
		auto State = TCommandAccess::MenuState(Menu);
		auto Plan = std::make_shared<TItemImagesChange<C>>(Menu, State->Meaning);
		const auto Visit = [&](auto&& Self, auto& Parent) -> void
		{
			for (std::size_t I = 0; I < Parent.GetItemCount(); ++I)
			{
				auto& Item = Parent.GetItem(I);
				Plan->Add(Item, TCommandAccess::LocalImageSlot(Item), Change);
				Self(Self, Item);
			}
		};
		Visit(Visit, Menu);
		if (State->Form && State->Native)
			Change.Form(*State->Form.Get());
		return Plan;
	}
}

std::shared_ptr<Detail::TPreparedImageClient> TMainMenu::PrepareImageSourceChange(Detail::TImageSourceChange& Change)
{
	return Detail::MenuImagesChange(*this, Change);
}

std::shared_ptr<Detail::TPreparedImageClient> TContextMenu::PrepareImageSourceChange(Detail::TImageSourceChange& Change)
{
	return Detail::MenuImagesChange(*this, Change);
}

std::shared_ptr<Detail::TPreparedImageClient> TPageControl::PrepareImageSourceChange(Detail::TImageSourceChange& Change)
{
	if (!Change.Data(GetImages()))
		return {};
	auto Plan = std::make_shared<Detail::TItemImagesChange<TPageControl>>(*this, Pages_->Revision);
	for (const auto& Ref : Pages_->Pages)
		Plan->Add(*Ref.Get(), Ref.Get()->Sheet_->ImageIndex, Change);
	return Plan;
}

std::shared_ptr<Detail::TPreparedImageClient> TForm::PrepareImageSourceChange(Detail::TImageSourceChange& Change)
{
	if (!GetHandle() || GetMode() == TCreationMode::Design)
		return {};
	auto Result = std::make_shared<Detail::TImageFormWrite>(*this, Change);
	Change.Forms.emplace_back(TComponentRef<TForm>(*this), Result.get());
	return Result;
}

std::shared_ptr<Detail::TPreparedImageClient> TActionList::PrepareImageSourceChange(Detail::TImageSourceChange& Change)
{
	if (!Change.Data(GetImages()))
		return {};

	struct TWrite final : Detail::TPreparedImageClient
	{
		Detail::TImageSourceChange& Change;
		Detail::TImageClientStamp::TActionSource Stamp;
		std::unique_ptr<TPreparedPropertyWrite> Clients;

		TWrite(TActionList& C, Detail::TImageSourceChange& Value)
			: Change(Value)
			, Stamp(C)
		{
			const auto Count = Change.Count(C.GetImages());
			Clients = C.PrepareClientImageIndices(C.GetImages(), &Change);
			for (const auto& [Ref, Index] : Stamp.Actions)
			{
				(void)Index;
				const auto Next = Change.ActionIndex(*Ref.Get());
				if (Next >= 0 && static_cast<std::size_t>(Next) >= Count)
					throw std::out_of_range("Action image index exceeds candidate count.");
			}
			if (Detail::ModuleCommand(C))
			{
				for (const auto& Root : Detail::TCommandAccess::ListRoots(C))
					if (Root->Window)
						(void)Change.Form(*Root->Form.Get());
			}
			else if (const auto Root = C.GetForm(); Root && Root.Get()->GetHandle())
				(void)Change.Form(*Root.Get());
		}

		Detail::TImageClientPhase Phase() const noexcept override
		{
			return Detail::TImageClientPhase::Actions;
		}

		bool IsCurrent() const override
		{
			return Stamp.Current() && (!Clients || Clients->IsCurrent());
		}

		void PrepareNative() override
		{
		}

		void Publish() noexcept override
		{
			if (Clients)
				Clients->Publish();
		}

		void Complete() override
		{
			if (Stamp.Self)
				Detail::RefreshCommandViews(*Stamp.Self.Get());
			if (Stamp.Self && Stamp.Self.Get()->GetImages().Get() == Stamp.Images.Get() && Change.PublishedCurrent(Stamp.Images))
				Detail::TCommandAccess::ImageSourceChanged(*Stamp.Self.Get());
		}
	};

	return std::make_shared<TWrite>(*this, Change);
}
