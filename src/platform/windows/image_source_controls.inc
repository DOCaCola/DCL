std::shared_ptr<Detail::TPreparedImageClient> TToolBar::PrepareImageSourceChange(Detail::TImageSourceChange& Change)
{
	if (!Change.Data(GetImages()))
		return {};

	struct TWrite final : Detail::TPreparedImageClient
	{
		Detail::TImageSourceChange& Change;
		Detail::TBarImageStamp Stamp;
		Detail::TImageFormWrite* Form = nullptr;
		std::shared_ptr<Detail::TToolbarView> View;
		std::vector<Detail::TBarEntry> Issued;

		TWrite(TToolBar& C, Detail::TImageSourceChange& Value)
			: Change(Value)
			, Stamp(Detail::TBarAccess::State(C), C)
		{
			const auto Count = Change.Count(Stamp.Images);
			for (std::size_t I = 0; I < C.GetItemCount(); ++I)
			{
				auto& Item = C.GetItem(I);
				const auto Local = Change.Map(Stamp.Images, Item.GetLocalImageIndex());
				const auto Action = Item.GetAction();
				const auto Effective = Action ? Change.ActionIndex(*Action.Get()) : Local;
				for (const auto Index : { Local, Effective })
					if (Index >= 0 && static_cast<std::size_t>(Index) >= Count)
						throw std::out_of_range("Toolbar image index exceeds candidate count.");
			}
			Detail::TBarAccess::ReserveAdvance(Stamp.State, C.GetHandle() ? 2u : 1u, false);
			if (C.GetHandle())
			{
				if (auto* Root = Detail::ParentForm(C))
					Form = Change.Form(*Root);
				Change.Notify(C);
			}
		}

		Detail::TImageClientPhase Phase() const noexcept override
		{
			return Detail::TImageClientPhase::Toolbars;
		}

		bool IsCurrent() const override
		{
			return Stamp.Current();
		}

		void PrepareNative() override
		{
			auto& Bar = *Stamp.Self.Get();
			if (!Bar.GetHandle())
				return;
			Detail::TBarAccess::TProspectiveImages P{ Change.Count(Stamp.Images),
				[&](const TToolBarButton& Item)
				{
					const auto Action = Item.GetAction();
					if (Action.GetIdentity())
						return Action ? Change.ActionIndex(*Action.Get()) : -1;
					return Change.Map(Stamp.Images, Item.GetLocalImageIndex());
				},
				Stamp.State->Issued, Form ? Form->Ids : Detail::TNativeCommandReservation{} };
			View = Detail::TBarAccess::PrepareView(Bar, Form ? Form->State : nullptr, Detail::TNativePresentationMode::Strict, &P);
			View->Images = Detail::TImageAccess::ToolbarImages(*Stamp.Images.Get(), *Bar.GetWindowDpi(), Change.Data(Stamp.Images));
			Issued.swap(P.Issued);
			View->ExpectedGeneration = Stamp.Generation + 1;
			if (Form)
			{
				View->Commands = Form->State;
				View->CommandRevision = Form->Revision;
			}
		}

		void Publish() noexcept override
		{
			if (View)
			{
				Detail::TBarAccess::SwapIssued(*Stamp.Self.Get(), Issued);
				Detail::TBarAccess::SwapCarry(*Stamp.Self.Get(), View);
			}
		}

		void Complete() override
		{
			if (!Stamp.Self || Stamp.State->Generation != Stamp.Generation || !Change.PublishedCurrent(Stamp.Images))
				return;
			Detail::TProjectionFailureScope Projection(TDeferredFailureSource::ToolBars);
			try
			{
				auto& Bar = *Stamp.Self.Get();
				Detail::TDeferredAccess::ProjectCommandView(Bar, TDeferredFailureSource::ToolBars,
					[&]
					{
						Detail::TBarAccess::Retire(Stamp.State, false, false);
						Stamp.State->Dirty = true;
						Stamp.State->Failed = false;
						Detail::TBarAccess::ToolBar(Bar, Detail::TNativePublicationPurpose::SourceChange, Detail::TNativePresentationMode::Live);
					});
			}
			catch (...)
			{
				Detail::ReportCommandProjectionFailure(
					Change.Session, std::current_exception(), Detail::TProjectionContext::Reporting, TDeferredFailureSource::ToolBars);
			}
		}
	};

	return std::make_shared<TWrite>(*this, Change);
}

std::shared_ptr<Detail::TPreparedImageClient> TButtonControl::PrepareImageSourceChange(Detail::TImageSourceChange& Change)
{
	if (Detail::TCheckAccess::CheckedControl(*this))
		return {};
	const auto Action = GetAction();
	const auto List = Action ? Action.Get()->GetActionList() : TComponentRef<TActionList>{};
	const auto Images = List ? List.Get()->GetImages() : TComponentRef<TImageList>{};
	if (!Change.Data(Images))
		return {};

	struct TWrite final : Detail::TPreparedImageClient
	{
		Detail::TImageSourceChange& Change;
		Detail::TImageClientStamp::TButtonSource Stamp;
		TComponentRef<TImageList> Images;
		std::shared_ptr<Detail::TButtonView> View;

		TWrite(TButtonControl& C, TComponentRef<TImageList> Source, Detail::TImageSourceChange& Value)
			: Change(Value)
			, Stamp(Detail::TWidgetAccess::State(C), C)
			, Images(Source)
		{
			Detail::TWidgetAccess::Reserve(*Stamp.State, C.GetHandle() ? 2u : 1u, 0);
			if (C.GetHandle())
				Change.Notify(C);
		}

		Detail::TImageClientPhase Phase() const noexcept override
		{
			return Detail::TImageClientPhase::Buttons;
		}

		bool IsCurrent() const override
		{
			return Stamp.Current();
		}

		void PrepareNative() override
		{
			auto& Button = *Stamp.Self.Get();
			if (!Button.GetHandle() || !Stamp.Action)
				return;
			View = std::make_shared<Detail::TButtonView>(Detail::TButtonAccess::Prepare(Button, Stamp.Action));
			View->Index = Change.ActionIndex(*Stamp.Action.Get());
			View->ImageRevision = Change.Data(Images)->Revision + 1;
			View->Projection.reset();
			if (View->Index >= 0)
				View->Projection = Detail::TImageAccess::PrepareView(*Change.Data(Images), *Button.GetWindowDpi(), View->Index);
		}

		void Publish() noexcept override
		{
			if (View)
				Detail::TButtonAccess::SwapCarry(*Stamp.Self.Get(), View);
		}

		void Complete() override
		{
			if (!Stamp.Self || Stamp.State->Generation != Stamp.Generation || !Change.PublishedCurrent(Images))
				return;
			auto& Button = *Stamp.Self.Get();
			const auto Action = Button.GetAction();
			if (!Action)
				return;
			const auto List = Action.Get()->GetActionList();
			const auto CurrentImages = List ? List.Get()->GetImages() : TComponentRef<TImageList>{};
			if (!Change.Data(CurrentImages) || !Change.PublishedCurrent(CurrentImages))
				return;
			Detail::TProjectionFailureScope Projection(TDeferredFailureSource::Buttons);
			try
			{
				Detail::TDeferredAccess::ProjectCommandView(Button, TDeferredFailureSource::Buttons,
					[&]
					{
						Detail::TButtonAccess::Retire(Button, false);
						Detail::TButtonAccess::Project(
							Button, Detail::TNativePublicationPurpose::SourceChange, Detail::TNativePresentationMode::Live);
					});
			}
			catch (...)
			{
				Detail::ReportCommandProjectionFailure(
					Change.Session, std::current_exception(), Detail::TProjectionContext::Reporting, TDeferredFailureSource::Buttons);
			}
		}
	};

	return std::make_shared<TWrite>(*this, Images, Change);
}

std::shared_ptr<Detail::TPreparedImageClient> TTreeView::PrepareImageSourceChange(Detail::TImageSourceChange& Change)
{
	if (!Change.Data(GetImages()))
		return {};

	struct TWrite final : Detail::TPreparedImageClient
	{
		struct TNode
		{
			TComponentRef<TTreeNode> Self;
			std::optional<std::size_t> Image, Selected;
		};

		Detail::TImageSourceChange& Change;
		Detail::TCollectionAccess::TTreeProjectionStamp Stamp;
		std::shared_ptr<Detail::TImageProjection> Lease;
		std::vector<TNode> Nodes;
		std::uint64_t Writes = 1;

		TWrite(TTreeView& C, Detail::TImageSourceChange& Value)
			: Change(Value)
			, Stamp(C)
		{
			const auto Count = Change.Count(Stamp.Images);
			for (std::size_t I = 0; I < C.GetComponentCount(); ++I)
				if (auto* Node = Detail::OwnedTreeNode(C.GetComponent(I)))
				{
					const auto Image = Change.Map(Stamp.Images, Node->GetImageIndex());
					const auto Selected = Change.Map(Stamp.Images, Node->GetSelectedImageIndex());
					if ((Image && *Image >= Count) || (Selected && *Selected >= Count))
						throw std::out_of_range("Tree image index exceeds candidate count.");
					if (Change.Candidate.Remapping())
					{
						Nodes.push_back({ TComponentRef<TTreeNode>(*Node), Image, Selected });
						Writes += 2;
					}
				}
			if (Writes > UINT64_MAX - Stamp.Revision || Writes > UINT64_MAX - Stamp.Generation)
				throw std::overflow_error("Tree remap generation exhausted.");
			Detail::TWidgetAccess::Reserve(*Stamp.Widget, Writes, 0);
			if (C.GetHandle())
				Change.Notify(C);
		}

		Detail::TImageClientPhase Phase() const noexcept override
		{
			return Detail::TImageClientPhase::Trees;
		}

		bool IsCurrent() const override
		{
			return Stamp.Current();
		}

		void PrepareNative() override
		{
			if (Stamp.Window)
				Lease = Detail::TImageAccess::PrepareView(*Change.Data(Stamp.Images), *Stamp.Dpi);
		}

		void Publish() noexcept override
		{
			for (const auto& Node : Nodes)
			{
				Detail::TCollectionAccess::PublishTreeIndex(*Node.Self.Get(), Node.Image, false);
				Detail::TCollectionAccess::PublishTreeIndex(*Node.Self.Get(), Node.Selected, true);
			}
			Stamp.State->Lease.swap(Lease);
			++Stamp.State->Revision;
			Detail::TWidgetAccess::Commit(*Stamp.Widget, false);
		}

		bool PublishedCurrent() const
		{
			return Stamp.Self && Stamp.State->Revision == Stamp.Revision + Writes && Stamp.Widget->Generation == Stamp.Generation + Writes &&
				Change.PublishedCurrent(Stamp.Images);
		}

		void Complete() override
		{
			if (!PublishedCurrent())
				return;
			Detail::TCollectionAccess::ProjectTreeNoThrow(
				*Stamp.Self.Get(), Detail::TNativePublicationPurpose::SourceChange, Detail::TCollectionAccess::TTreeProjection::Images);
			for (const auto& Node : Nodes)
				if (Node.Self && PublishedCurrent())
					Detail::TCollectionAccess::ProjectTreeNoThrow(*Stamp.Self.Get(), Detail::TNativePublicationPurpose::Presentation,
						Detail::TCollectionAccess::TTreeProjection::Node, Node.Self);
		}
	};

	return std::make_shared<TWrite>(*this, Change);
}

std::shared_ptr<Detail::TPreparedImageClient> TListView::PrepareImageSourceChange(Detail::TImageSourceChange& Change)
{
	if (!Change.Data(GetSmallImages()) && !Change.Data(GetLargeImages()))
		return {};

	struct TWrite final : Detail::TPreparedImageClient
	{
		Detail::TImageSourceChange& Change;
		TComponentRef<TListView> Self;
		std::shared_ptr<Detail::TPreparedList> Plan;

		TWrite(TListView& C, Detail::TImageSourceChange& Value)
			: Change(Value)
			, Self(C)
			, Plan(Detail::TCollectionAccess::PrepareList(C))
		{
			if (C.GetHandle())
				Change.Notify(C);
		}

		Detail::TImageClientPhase Phase() const noexcept override
		{
			return Detail::TImageClientPhase::Lists;
		}

		bool IsCurrent() const override
		{
			return Self && Detail::TCollectionAccess::CurrentListPreparation(*Self.Get(), *Plan);
		}

		void PrepareNative() override
		{
			std::vector<TListViewItem> Rows(Plan->Items.GetValues().begin(), Plan->Items.GetValues().end());
			for (auto& Row : Rows)
				if (Row.ImageIndex)
				{
					const auto A = Change.Map(Plan->Images[0], Row.ImageIndex), B = Change.Map(Plan->Images[1], Row.ImageIndex);
					if (Plan->Images[0] && Plan->Images[1] && Plan->Images[0].Get() != Plan->Images[1].Get() &&
						(A != Row.ImageIndex || B != Row.ImageIndex))
						if (!Change.Candidate.SameMapping(Plan->Images[0], Plan->Images[1]))
							throw std::invalid_argument("SmallImages and LargeImages require the identical mapping in one remap.");
					Row.ImageIndex = Plan->Images[0] ? A : B;
				}
			Plan->Items = TListItemCollection(Rows);
			std::vector<Detail::TProspectiveListImages> Images;
			for (auto* Source : Change.Candidate.AllData())
				Images.push_back({ Source->Self, Source->Entries.size(), [Source](TDpi Dpi)
					{
						return Detail::TImageAccess::PrepareView(*Source, Dpi);
					} });
			Detail::TCollectionAccess::FinishList(*Self.Get(), *Plan, Images);
		}

		void Publish() noexcept override
		{
			Detail::TCollectionAccess::PublishList(*Self.Get(), *Plan);
		}

		void Complete() override
		{
			if (!Self || Detail::TWidgetAccess::State(*Self.Get())->Generation != Plan->Generation + 1)
				return;
			for (const auto Source : Plan->Images)
				if (!Change.PublishedCurrent(Source))
					return;
			Detail::TCollectionAccess::ProjectListNoThrow(
				*Self.Get(), Detail::TNativePublicationPurpose::SourceChange, Detail::TCollectionAccess::TListProjection::Images);
			if (Self && Detail::TWidgetAccess::State(*Self.Get())->Generation == Plan->Generation + 1)
				Detail::TCollectionAccess::ProjectListNoThrow(
					*Self.Get(), Detail::TNativePublicationPurpose::SourceChange, Detail::TCollectionAccess::TListProjection::Content, Plan->Rebuild);
		}
	};

	return std::make_shared<TWrite>(*this, Change);
}

std::shared_ptr<Detail::TPreparedImageClient> TTrayIcon::PrepareImageSourceChange(Detail::TImageSourceChange& Change)
{
	if (!Change.Data(State_->Icons))
		return {};

	struct TWriteFrames final : Detail::TPreparedImageClient
	{
		TComponentRef<TTrayIcon> Tray;
		TComponentRef<TImageList> Source;
		std::int64_t Before, After;

		TWriteFrames(TTrayIcon& T, Detail::TImageSourceChange& C)
			: Tray(T)
			, Source(T.GetIcons())
			, Before(T.GetIconIndex())
			, After(Before)
		{
			if (C.Candidate.Remapping() && Before < static_cast<std::int64_t>(Source.Get()->GetCount()))
				After = std::max(0, C.Map(Source, static_cast<int>(Before)));
		}

		bool IsCurrent() const override
		{
			return Tray && Tray.Get()->GetIcons().Get() == Source.Get() && Tray.Get()->GetIconIndex() == Before;
		}

		Detail::TImageClientPhase Phase() const noexcept override
		{
			return Detail::TImageClientPhase::Hints;
		}

		void PrepareNative() override
		{
		}

		void Publish() noexcept override
		{
			Tray.Get()->State_->Index = After;
		}

		void Complete() override
		{
			if (Tray && Tray.Get()->GetIcons().Get() == Source.Get())
			{
				auto& S = *Tray.Get()->State_;
				if (S.Session)
				{
					S.Session->TrayIcons->Schedule(S);
					S.Session->TrayIcons->Changed(*Tray.Get());
				}
			}
		}
	};

	return std::make_shared<TWriteFrames>(*this, Change);
}
