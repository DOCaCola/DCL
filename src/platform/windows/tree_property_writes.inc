namespace Detail
{
	struct TCollectionAccess::TTreeNodeWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TTreeNode> Target, Parent;
		TComponentRef<TTreeView> Tree;
		std::shared_ptr<TTreeState> State;
		std::optional<TTreeProjectionStamp> Stamp;
		std::shared_ptr<TPreparedTree> Plan;
		TTreeNodeWriteKind Kind;
		const TPropertyValue& Candidate;
		std::wstring Text;
		std::optional<std::size_t> Index;
		bool Expanded = false, PreviousExpanded = false, FirstAdoption = false;
		int Order = 0;
		std::uint64_t NativeGeneration = 0, Published = 0;
		HWND Window = nullptr;
		TTreeProjection Projection = TTreeProjection::Node;

		TTreeNodeWrite(TTreeNode& N, TTreeNodeWriteKind K, const TPropertyValue& V)
			: Target(N)
			, State(N.Tree_.lock())
			, Kind(K)
			, Candidate(V)
			, PreviousExpanded(N.Expanded_)
			, FirstAdoption(N.FirstAdoption_)
		{
			if (State)
			{
				Tree = State->Self;
				auto& C = *Tree.Get();
				TreeGeneration(C, State->Revision, Kind != TTreeNodeWriteKind::Image && Kind != TTreeNodeWriteKind::SelectedImage);
				Window = C.Handle_;
				NativeGeneration = C.NativeGeneration_;
				Stamp.emplace(C);
			}
			switch (Kind)
			{
				case TTreeNodeWriteKind::Text:
					Text = std::get<std::wstring>(V);
					TControl::ValidateCaption(Text);
					break;
				case TTreeNodeWriteKind::Image:
				case TTreeNodeWriteKind::SelectedImage:
				{
					const auto I = std::get<std::int64_t>(V);
					if (I < -1 || I > INT_MAX)
						throw std::out_of_range("Tree image index exceeds native range.");
					if (I >= 0)
						Index = static_cast<std::size_t>(I);
					if (State)
						ValidateImage(*State, Index);
					break;
				}
				case TTreeNodeWriteKind::HasChildren:
					break;
				case TTreeNodeWriteKind::Expanded:
					Expanded = std::get<bool>(V);
					Projection = TTreeProjection::Navigation;
					break;
				case TTreeNodeWriteKind::Parent:
				case TTreeNodeWriteKind::Order:
				{
					Parent = N.ParentNode_;
					Order = N.NodeOrder_;
					Projection = TTreeProjection::Whole;
					if (Kind == TTreeNodeWriteKind::Order)
						Order = CheckedIntegerCast<int>(std::get<std::int64_t>(V));
					else
					{
						const auto& Ref = std::get<TComponentRef<TComponent>>(V);
						auto* P = Ref.Get();
						if (Ref.GetIdentity() && !P)
							throw std::invalid_argument("Tree parent expired.");
						Parent = P ? TComponentRef<TTreeNode>(DescriptorReceiver<TTreeNode>(*P)) : TComponentRef<TTreeNode>{};
					}
					if (Parent.GetIdentity() && !Parent)
						throw std::invalid_argument("Tree parent expired.");
					if (Parent.Get() == &N)
						throw std::invalid_argument("Tree hierarchy would create a cycle.");
					if (Parent)
					{
						N.CheckRelationship(*Parent.Get());
						if (N.GetMode() != Parent.Get()->GetMode())
							throw std::invalid_argument("Tree parent creation modes differ.");
					}
					if (State)
					{
						if (Parent)
							ValidateNode(*Tree.Get(), *Parent.Get());
					}
					else if (!N.FirstAdoption_)
						throw std::invalid_argument("Detached tree node cannot configure collection hierarchy.");
					break;
				}
			}
			if (State && (Kind == TTreeNodeWriteKind::Expanded || Kind == TTreeNodeWriteKind::Parent || Kind == TTreeNodeWriteKind::Order))
			{
				Plan = PrepareTree(*Tree.Get());
				auto& Node = TreeCandidate(*Plan, N.GetIdentity());
				if (Kind == TTreeNodeWriteKind::Expanded)
				{
					Node.ConfiguredExpanded = Expanded;
					Node.Expanded = Expanded;
					if (!Expanded && Plan->Selected && Plan->Selected.Get() != &N &&
						TreeCandidateDescendant(*Plan, Plan->Selected.GetIdentity(), N.GetIdentity()))
						Plan->Selected = Target;
				}
				else
				{
					Node.Parent = Parent;
					Node.Order = Order;
				}
				FinishTree(*Tree.Get(), *Plan);
			}
			if (State && Kind == TTreeNodeWriteKind::Text && Text != N.Text_ && TNativeAccessibilityAccess::Ready(*Tree.Get()) &&
				UiaClientsAreListening())
			{
				TNativeAccessibilityAccess::PrepareObservedReference(*Tree.Get(), { TComponentRef<TComponent>(N), 0 }, true);
				if (!Stamp->Current())
					throw std::logic_error("Tree text accessibility preparation was superseded.");
			}
		}

		bool IsCurrent() const override
		{
			auto* N = Target.Get();
			if (!N || N->Tree_.lock() != State)
				return false;
			if ((Kind == TTreeNodeWriteKind::Parent || Kind == TTreeNodeWriteKind::Order) && Parent.GetIdentity() && !Parent)
				return false;
			if (!State)
				return Kind != TTreeNodeWriteKind::Expanded ? N->FirstAdoption_ == FirstAdoption : N->Expanded_ == PreviousExpanded;
			auto* C = Tree.Get();
			if (!C || N->GetOwner() != C || C->Handle_ != Window || C->NativeGeneration_ != NativeGeneration || State->Revision == UINT64_MAX ||
				C->Widget_->Generation == UINT64_MAX)
				return false;
			if (Plan || Kind == TTreeNodeWriteKind::Image || Kind == TTreeNodeWriteKind::SelectedImage)
				return Stamp->Current();
			return true;
		}

		void Publish() noexcept override
		{
			auto& N = *Target.Get();
			switch (Kind)
			{
				case TTreeNodeWriteKind::Text:
					PublishTreeText(N, Text);
					break;
				case TTreeNodeWriteKind::Image:
				case TTreeNodeWriteKind::SelectedImage:
					PublishTreeIndex(N, Index, Kind == TTreeNodeWriteKind::SelectedImage);
					break;
				case TTreeNodeWriteKind::HasChildren:
					PublishTreeHasChildren(N, std::get<bool>(Candidate));
					break;
				case TTreeNodeWriteKind::Expanded:
					if (Plan)
						PublishTree(*Tree.Get(), *Plan);
					else
					{
						N.Expanded_ = Expanded;
						N.ConfiguredExpanded_ = Expanded;
					}
					break;
				case TTreeNodeWriteKind::Parent:
				case TTreeNodeWriteKind::Order:
					if (Plan)
						PublishTree(*Tree.Get(), *Plan);
					else if (Kind == TTreeNodeWriteKind::Parent)
						N.ParentNode_ = Parent;
					else
						N.NodeOrder_ = Order;
					break;
			}
			if (State)
				Published = State->Revision;
		}

		void Complete() override
		{
			if (Tree)
				ProjectTreeNoThrow(*Tree.Get(),
					Kind == TTreeNodeWriteKind::Image || Kind == TTreeNodeWriteKind::SelectedImage ? Detail::TNativePublicationPurpose::Presentation
																								   : Detail::TNativePublicationPurpose::SourceChange,
					Projection, Target, nullptr, Plan ? &Plan->Navigation : nullptr);
			if (!Target || (State && (!Tree || State->Revision != Published)))
				throw std::logic_error("Prepared tree node publication was superseded.");
			if (Kind == TTreeNodeWriteKind::Text && Target.Get()->Text_ != std::get<std::wstring>(Candidate))
				throw std::logic_error("Prepared tree text publication was superseded.");
		}
	};

	template<TCollectionAccess::TTreeNodeWriteKind Kind>
	std::unique_ptr<TPreparedPropertyWrite> TCollectionAccess::PrepareTreeNodeWrite(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TTreeNodeWrite>(DescriptorReceiver<TTreeNode>(C), Kind, V[0]);
	}

	struct TCollectionAccess::TTreeSelectionWrite final : TPreparedPropertyWrite
	{
		TTreeProjectionStamp Stamp;
		std::shared_ptr<TPreparedTree> Plan;

		TTreeSelectionWrite(TTreeView& C, TComponentRef<TTreeNode> Node)
			: Stamp(C)
		{
			if (Node.GetIdentity() && !Node)
				throw std::invalid_argument("Tree selection expired.");
			if (Node)
				ValidateNode(C, *Node.Get());
			Plan = PrepareTree(C);
			Plan->Selected = Node;
			Plan->Configured = Node;
			FinishTree(C, *Plan);
		}

		bool IsCurrent() const override
		{
			return Stamp.Current();
		}

		void Publish() noexcept override
		{
			PublishTree(*Stamp.Self.Get(), *Plan);
		}

		void Complete() override
		{
			ProjectTreeNoThrow(
				*Stamp.Self.Get(), Detail::TNativePublicationPurpose::SourceChange, TTreeProjection::Navigation, {}, nullptr, &Plan->Navigation);
			if (!Stamp.Self || Stamp.State->Revision != Plan->Revision + 1)
				throw std::logic_error("Prepared tree selection publication was superseded.");
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TCollectionAccess::PrepareTreeSelectionWrite(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		const auto& Ref = std::get<TComponentRef<TComponent>>(V[0]);
		auto* Node = Ref.Get();
		if (Ref.GetIdentity() && !Node)
			throw std::invalid_argument("Tree selection expired.");
		return std::make_unique<TTreeSelectionWrite>(
			DescriptorReceiver<TTreeView>(C), Node ? TComponentRef<TTreeNode>(DescriptorReceiver<TTreeNode>(*Node)) : TComponentRef<TTreeNode>{});
	}

	struct TCollectionAccess::TTreeImagesWrite final : TPreparedPropertyWrite
	{
		TTreeProjectionStamp Stamp;
		TComponentRef<TImageList> Images;
		std::shared_ptr<TImageState> Source;
		std::shared_ptr<TImageProjection> Lease;
		TImageMembershipWrite Membership;
		std::uint64_t Revision = 0;

		TTreeImagesWrite(TTreeView& C, TComponentRef<TImageList> Value)
			: Stamp(C)
			, Images(Value)
		{
			TreeGeneration(C, Stamp.Revision, false);
			if (Value.GetIdentity() && !Value)
				throw std::invalid_argument("Tree image list expired.");
			if (auto* I = Value.Get())
			{
				C.CheckRelationship(*I);
				if (C.GetMode() != I->GetMode())
					throw std::invalid_argument("Tree image list creation modes differ.");
				for (const auto& Entry : Stamp.State->Entries)
					if (auto* N = Entry.second.Node.Get())
						if ((N->Image_ && *N->Image_ >= I->GetCount()) || (N->SelectedImage_ && *N->SelectedImage_ >= I->GetCount()))
							throw std::out_of_range("Tree image index is outside replacement image list.");
				Source = I->State_;
				Revision = Source->Revision;
				if (const auto Dpi = C.GetWindowDpi())
					Lease = TImageAccess::Acquire(*I, *Dpi);
			}
			Membership.Bind(std::weak_ptr<TTreeState>(Stamp.State), std::array{ Stamp.State->Images }, std::array{ Images });
		}

		bool IsCurrent() const override
		{
			return Stamp.Current() && Membership.Current() && (!Source || TImageAccess::Current(Images, Source, Revision));
		}

		void Publish() noexcept override
		{
			Membership.Publish();
			Stamp.State->Images = Images;
			Stamp.State->Lease = Lease;
			++Stamp.State->Revision;
			TWidgetAccess::Commit(*Stamp.Widget, false);
		}

		void Project()
		{
			const auto Current = [&]
			{
				return Stamp.Self && Stamp.State->Revision == Stamp.Revision + 1 && Stamp.Widget->Generation == Stamp.Generation + 1;
			};
			if (!Current())
				return;
			ProjectTreeNoThrow(*Stamp.Self.Get(), Detail::TNativePublicationPurpose::Presentation, TTreeProjection::Images);
			if (!Current())
				return;
			for (const auto& Entry : Stamp.State->Entries)
			{
				const auto Node = Entry.second.Node;
				if (Node)
					ProjectTreeNoThrow(*Stamp.Self.Get(), Detail::TNativePublicationPurpose::Presentation, TTreeProjection::Node, Node);
				if (!Current())
					return;
			}
		}

		void Complete() override
		{
			Project();
			if (!Stamp.Self || Stamp.State->Revision != Stamp.Revision + 1)
				throw std::logic_error("Prepared tree image publication was superseded.");
		}
	};

	void TCollectionAccess::ConfigureTreeImages(TTreeView& C, TComponentRef<TImageList> Value)
	{
		if (Value.GetIdentity() && !Value)
			throw std::invalid_argument("Tree image list expired.");
		if (C.Tree_->Images.GetIdentity() == Value.GetIdentity())
			return;
		TTreeImagesWrite Plan(C, Value);
		if (!Plan.IsCurrent())
			throw std::logic_error("Tree image preparation was superseded.");
		Plan.Publish();
		Plan.Project();
	}

	std::unique_ptr<TPreparedPropertyWrite> TCollectionAccess::PrepareTreeImagesWrite(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		const auto& Ref = std::get<TComponentRef<TComponent>>(V[0]);
		auto* Images = Ref.Get();
		if (Ref.GetIdentity() && !Images)
			throw std::invalid_argument("Tree image list expired.");
		return std::make_unique<TTreeImagesWrite>(DescriptorReceiver<TTreeView>(C),
			Images ? TComponentRef<TImageList>(DescriptorReceiver<TImageList>(*Images)) : TComponentRef<TImageList>{});
	}
}
