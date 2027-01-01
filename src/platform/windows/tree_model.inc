namespace
{
	TTreeNode* OwnedTreeNode(TComponent& C)
	{
		return C.GetClassIdentity().IsA(TTreeNode::StaticIdentity()) ? static_cast<TTreeNode*>(&C) : nullptr;
	}

	const TTreeNode* OwnedTreeNode(const TComponent& C)
	{
		return C.GetClassIdentity().IsA(TTreeNode::StaticIdentity()) ? static_cast<const TTreeNode*>(&C) : nullptr;
	}

	TPreparedTree::TNode& TreeCandidate(TPreparedTree& P, TComponentId Id)
	{
		const auto At = P.Index.find(Id);
		if (At == P.Index.end())
			throw std::invalid_argument("Tree candidate node is outside this collection.");
		return P.Nodes[At->second];
	}

	bool TreeCandidateDescendant(TPreparedTree& P, TComponentId Node, TComponentId Ancestor)
	{
		for (std::size_t Depth = 0; Node; ++Depth)
		{
			if (Depth > P.Nodes.size())
				throw std::invalid_argument("Tree hierarchy would create a cycle.");
			if (Node == Ancestor)
				return true;
			Node = TreeCandidate(P, Node).Parent.GetIdentity();
		}
		return false;
	}

	void TreeGeneration(TTreeView& C, std::uint64_t Revision, bool Meaning = true)
	{
		const auto W = TWidgetAccess::State(C);
		if (Revision == UINT64_MAX)
			throw std::overflow_error("Tree generation exhausted.");
		TWidgetAccess::Reserve(*W, 1, Meaning ? 1u : 0u);
	}
}

std::shared_ptr<TPreparedTree> TCollectionAccess::PrepareTree(TTreeView& C)
{
	const auto S = C.Tree_;
	TreeGeneration(C, S->Revision);
	auto P = std::make_shared<TPreparedTree>();
	P->Revision = S->Revision;
	P->Selected = S->Selected;
	P->Configured = S->Configured;
	P->Activated = S->Activated;
	P->Activation = S->Activation;
	P->Entries = S->Entries;
	P->Nodes.reserve(S->Entries.size());
	P->Index.reserve(S->Entries.size());
	const auto Append = [&](TTreeNode& N)
	{
		P->Index.emplace(N.GetIdentity(), P->Nodes.size());
		P->Nodes.push_back({ TComponentRef<TTreeNode>(N), N.ParentNode_, N.NodeOrder_, N.Expanded_, N.ConfiguredExpanded_, {} });
	};
	for (std::size_t I = 0; I < C.GetComponentCount(); ++I)
		if (auto* N = OwnedTreeNode(C.GetComponent(I)); N && N->Tree_.lock() == S)
			Append(*N);
	return P;
}

void TCollectionAccess::FinishTree(TTreeView& C, TPreparedTree& P)
{
	P.Navigation.Before = C.Tree_->Selected;
	P.Index.clear();
	P.Index.reserve(P.Nodes.size());
	for (std::size_t I = 0; I < P.Nodes.size(); ++I)
		P.Index.emplace(P.Nodes[I].Node.GetIdentity(), I);
	P.Roots.clear();
	for (auto& N : P.Nodes)
		N.Children.clear();
	for (auto& N : P.Nodes)
	{
		if (N.Parent.GetIdentity() && !N.Parent)
			throw std::invalid_argument("Tree parent expired.");
		if (N.Parent.GetIdentity() != N.Node.Get()->ParentNode_.GetIdentity() &&
			TreeCandidateDescendant(P, N.Parent.GetIdentity(), N.Node.GetIdentity()))
			throw std::invalid_argument("Tree hierarchy would create a cycle.");
		auto& Siblings = N.Parent ? TreeCandidate(P, N.Parent.GetIdentity()).Children : P.Roots;
		Siblings.push_back(N.Node);
	}
	const auto Sort = [&](auto& Siblings)
	{
		std::stable_sort(Siblings.begin(), Siblings.end(),
			[&](const auto& A, const auto& B)
			{
				return TreeCandidate(P, A.GetIdentity()).Order < TreeCandidate(P, B.GetIdentity()).Order;
			});
	};
	Sort(P.Roots);
	for (auto& N : P.Nodes)
		Sort(N.Children);
	if (P.Selected)
	{
		auto Parent = TreeCandidate(P, P.Selected.GetIdentity()).Parent;
		while (Parent)
		{
			auto& N = TreeCandidate(P, Parent.GetIdentity());
			N.Expanded = true;
			Parent = N.Parent;
		}
	}
	if (P.Configured)
		TreeCandidate(P, P.Configured.GetIdentity());
	P.Navigation.After = P.Selected;
	P.ExpandedChanges.clear();
	for (const auto& Candidate : P.Nodes)
		if (Candidate.Node.Get()->Expanded_ != Candidate.Expanded)
			P.ExpandedChanges.emplace_back(Candidate.Node, Candidate.Expanded);
	P.Navigation.Expanded = P.ExpandedChanges;
	if (TNativeAccessibilityAccess::Ready(C) && UiaClientsAreListening())
	{
		const TTreeProjectionStamp Before(C);
		const auto Prepare = [&](TComponentRef<TTreeNode> Node)
		{
			if (Node && Node.Get()->Tree_.lock() == C.Tree_)
				TNativeAccessibilityAccess::PrepareObservedReference(C, { TComponentRef<TComponent>(*Node.Get()), 0 }, true);
			if (!Before.Current())
				throw std::logic_error("Tree accessibility preparation was superseded.");
		};
		bool RootChanged = false;
		if (P.Selected.GetIdentity() != C.Tree_->Selected.GetIdentity())
		{
			Prepare(C.Tree_->Selected);
			Prepare(P.Selected);
			RootChanged = true;
		}
		for (const auto& Candidate : P.Nodes)
		{
			auto& Node = *Candidate.Node.Get();
			if (Node.Tree_.lock() == C.Tree_)
			{
				if (Node.Expanded_ != Candidate.Expanded)
					Prepare(Candidate.Node);
				if (Node.ParentNode_.GetIdentity() != Candidate.Parent.GetIdentity() || Node.NodeOrder_ != Candidate.Order)
				{
					Prepare(Node.ParentNode_);
					Prepare(Candidate.Parent);
					RootChanged = RootChanged || !Node.ParentNode_ || !Candidate.Parent;
				}
			}
			else
			{
				Prepare(Candidate.Parent);
				RootChanged = RootChanged || !Candidate.Parent;
			}
		}
		if (RootChanged)
		{
			TNativeAccessibilityAccess::PrepareObservedReference(C, { TComponentRef<TComponent>(C), 0 }, true);
			if (!Before.Current())
				throw std::logic_error("Tree accessibility preparation was superseded.");
		}
	}
	if (C.Tree_->Revision != P.Revision)
		throw std::logic_error("Tree preparation was superseded.");
}

void TCollectionAccess::PublishTree(TTreeView& C, TPreparedTree& P) noexcept
{
	const auto S = C.Tree_;
	if (S->Revision != P.Revision)
		std::terminate();
	for (auto& N : P.Nodes)
	{
		auto* Node = N.Node.Get();
		Node->Tree_ = S;
		Node->ParentNode_ = N.Parent;
		Node->NodeOrder_ = N.Order;
		Node->Expanded_ = N.Expanded;
		Node->ConfiguredExpanded_ = N.ConfiguredExpanded;
		Node->Children_.swap(N.Children);
	}
	S->Roots.swap(P.Roots);
	S->Entries.swap(P.Entries);
	S->Selected = P.Selected;
	S->Configured = P.Configured;
	S->Activated = P.Activated;
	S->Activation = P.Activation;
	++S->Revision;
	TWidgetAccess::Commit(*C.Widget_);
}

std::shared_ptr<TPreparedTreeMembership> TCollectionAccess::PrepareTreeAppend(TTreeView& C, TTreeNode& Node)
{
	const auto S = C.Tree_;
	TreeGeneration(C, S->Revision);
	if (C.CheckBoxes_)
		(void)TreeStateIndex(Node.CheckState_, C.CheckStyles_);
	TTreeAppendDelta Delta(C, Node);
	auto& Siblings = Delta.Parent ? Delta.Parent.Get()->Children_ : S->Roots;
	const auto Last = Siblings.empty() ? -1 : (std::max)(-1, Siblings.back().Get()->NodeOrder_);
	if (Last == INT_MAX)
	{
		if (Siblings.size() > static_cast<std::size_t>(INT_MAX))
			throw std::overflow_error("Tree sibling order exhausted.");
		Delta.Renumber.reserve(Siblings.size());
		int Position = 0;
		for (const auto& Ref : Siblings)
			Delta.Renumber.emplace_back(Ref, Position++);
		Delta.Order = Position;
	}
	else
		Delta.Order = Last + 1;
	ReserveAppendCapacity(S->Entries);
	ReserveAppendCapacity(Siblings);
	TTreeEntries Prepared;
	Prepared.emplace(Node.GetIdentity(), TTreeEntry{ Delta.Node, nullptr });
	Delta.Entry = Prepared.extract(Node.GetIdentity());
	if (TNativeAccessibilityAccess::Ready(C) && UiaClientsAreListening())
	{
		if (Delta.Parent)
			TNativeAccessibilityAccess::PrepareObservedReference(C, { TComponentRef<TComponent>(*Delta.Parent.Get()), 0 }, true);
		if (!Delta.Basis.Current())
			throw std::logic_error("Tree append preparation was superseded.");
		if (!Delta.Parent || !Delta.Parent.Get()->ParentNode_)
			TNativeAccessibilityAccess::PrepareObservedReference(C, { TComponentRef<TComponent>(C), 0 }, true);
	}
	if (!Delta.Basis.Current())
		throw std::logic_error("Tree append preparation was superseded.");
	return std::make_shared<TPreparedTreeMembership>(std::move(Delta));
}

std::shared_ptr<TPreparedTreeMembership> TCollectionAccess::PrepareTreeRemoval(TTreeView& C, std::span<const TComponentRef<TComponent>> Targets)
{
	const auto S = C.Tree_;
	TreeGeneration(C, S->Revision);
	TTreeRemovalDelta Delta(C);
	const auto Detach = [&](auto&& Self, TTreeNode& Node) -> void
	{
		if (Delta.Identities.contains(Node.GetIdentity()))
			return;
		ReserveAppendCapacity(Delta.Identities);
		Delta.Identities.insert(Node.GetIdentity());
		ReserveAppendCapacity(Delta.Detached);
		Delta.Detached.emplace_back(Node);
		for (const auto& Child : Node.Children_)
			Self(Self, *Child.Get());
	};
	for (const auto& Ref : Targets)
		if (auto* Node = Ref ? OwnedTreeNode(*Ref.Get()) : nullptr; Node && Node->Tree_.lock() == S)
			Detach(Detach, *Node);
	Delta.ClearCaret = Delta.Identities.contains(S->Selected.GetIdentity());
	const bool All = !Delta.Detached.empty() && Delta.Identities.size() == S->Entries.size();
	if (All)
		Delta.Handles.push_back(TVI_ROOT);
	std::unordered_set<TComponentId> Parents;
	for (const auto& Ref : Delta.Detached)
	{
		const auto Parent = Ref.Get()->ParentNode_;
		if (Delta.Identities.contains(Parent.GetIdentity()))
			continue;
		if (!All)
		{
			ReserveAppendCapacity(Delta.Handles);
			Delta.Handles.push_back(TreeHandle(*S, Ref.GetIdentity()));
		}
		ReserveAppendCapacity(Parents);
		if (!Parents.insert(Parent.GetIdentity()).second)
			continue;
		TTreeRemovalDelta::TSiblings Boundary{ Parent, {} };
		const auto& Before = Parent ? Parent.Get()->Children_ : S->Roots;
		Boundary.Children.reserve(Before.size());
		for (const auto& Child : Before)
			if (!Delta.Identities.contains(Child.GetIdentity()))
				Boundary.Children.push_back(Child);
		ReserveAppendCapacity(Delta.Siblings);
		Delta.Siblings.push_back(std::move(Boundary));
	}
	if (TNativeAccessibilityAccess::Ready(C) && UiaClientsAreListening())
	{
		const auto Prepare = [&](TComponent& Target)
		{
			TNativeAccessibilityAccess::PrepareObservedReference(C, { TComponentRef<TComponent>(Target), 0 }, true);
			if (!Delta.Basis.Current())
				throw std::logic_error("Tree removal preparation was superseded.");
		};
		for (const auto& Boundary : Delta.Siblings)
			Prepare(Boundary.Parent ? static_cast<TComponent&>(*Boundary.Parent.Get()) : static_cast<TComponent&>(C));
		if (Delta.ClearCaret)
		{
			Prepare(*S->Selected.Get());
			Prepare(C);
		}
	}
	if (!Delta.Basis.Current())
		throw std::logic_error("Tree removal preparation was superseded.");
	return std::make_shared<TPreparedTreeMembership>(std::move(Delta));
}

void TCollectionAccess::PublishTreeMembership(TTreeView& C, TPreparedTreeMembership& Prepared) noexcept
{
	const auto S = C.Tree_;
	std::visit(
		[&](auto& Delta)
		{
			if (S != Delta.Basis.State || S->Revision != Delta.Basis.Revision)
				std::terminate();
			using TDelta = std::remove_cvref_t<decltype(Delta)>;
			if constexpr (std::is_same_v<TDelta, TTreeAppendDelta>)
			{
				auto& Node = *Delta.Node.Get();
				for (const auto& [Ref, Order] : Delta.Renumber)
					Ref.Get()->NodeOrder_ = Order;
				S->Entries.insert(std::move(Delta.Entry));
				auto& Siblings = Delta.Parent ? Delta.Parent.Get()->Children_ : S->Roots;
				Siblings.push_back(Delta.Node);
				if (!std::holds_alternative<TParentColor>(Node.TextColor_))
					++S->ColoredNodes;
				Node.Tree_ = S;
				Node.NodeOrder_ = Delta.Order;
				Node.FirstAdoption_ = false;
			}
			else
			{
				for (auto& Boundary : Delta.Siblings)
				{
					auto& Siblings = Boundary.Parent ? Boundary.Parent.Get()->Children_ : S->Roots;
					Siblings.swap(Boundary.Children);
				}
				const auto Clear = [&](auto& Ref)
				{
					if (Delta.Identities.contains(Ref.GetIdentity()))
						Ref = {};
				};
				Clear(S->Selected);
				Clear(S->Configured);
				Clear(S->Activated);
				Clear(S->Activation);
				for (const auto& Ref : Delta.Detached)
				{
					auto& Node = *Ref.Get();
					if (!std::holds_alternative<TParentColor>(Node.TextColor_))
						--S->ColoredNodes;
					S->Entries.erase(Ref.GetIdentity());
					Node.ParentNode_ = {};
					Node.Children_.clear();
					Node.Tree_.reset();
				}
			}
		},
		Prepared.Change);
	++S->Revision;
	TWidgetAccess::Commit(*C.Widget_);
}

void TCollectionAccess::ConfigureTreeParent(TTreeNode& N, TComponentRef<TTreeNode> Parent, std::optional<int> Order)
{
	const auto S = N.Tree_.lock();
	if (Parent.GetIdentity() && !Parent)
		throw std::invalid_argument("Tree parent expired.");
	if (Parent.Get() == &N)
		throw std::invalid_argument("Tree hierarchy would create a cycle.");
	if (!S)
	{
		if (!N.FirstAdoption_)
			throw std::invalid_argument("Detached tree node cannot configure collection hierarchy.");
		if (Parent)
		{
			N.CheckRelationship(*Parent.Get());
			if (N.GetMode() != Parent.Get()->GetMode())
				throw std::invalid_argument("Tree parent creation modes differ.");
		}
		N.ParentNode_ = Parent;
		if (Order)
			N.NodeOrder_ = *Order;
		return;
	}
	auto& C = *S->Self.Get();
	if (Parent)
		ValidateNode(C, *Parent.Get());
	if (N.ParentNode_.GetIdentity() == Parent.GetIdentity() && (!Order || N.NodeOrder_ == *Order))
		return;
	auto P = PrepareTree(C);
	auto& Node = TreeCandidate(*P, N.GetIdentity());
	Node.Parent = Parent;
	if (Order)
		Node.Order = *Order;
	FinishTree(C, *P);
	PublishTree(C, *P);
	ProjectTreeNoThrow(C, Detail::TNativePublicationPurpose::SourceChange, TTreeProjection::Whole);
}

void TCollectionAccess::ConfigureTreeExpansion(TTreeNode& N, bool Value)
{
	const auto S = N.Tree_.lock();
	if (N.ConfiguredExpanded_ == Value && N.Expanded_ == Value)
		return;
	if (!S)
	{
		N.ConfiguredExpanded_ = Value;
		N.Expanded_ = Value;
		return;
	}
	auto& C = *S->Self.Get();
	auto P = PrepareTree(C);
	auto& Node = TreeCandidate(*P, N.GetIdentity());
	Node.ConfiguredExpanded = Value;
	Node.Expanded = Value;
	if (!Value && P->Selected && P->Selected.Get() != &N && TreeCandidateDescendant(*P, P->Selected.GetIdentity(), N.GetIdentity()))
		P->Selected = TComponentRef<TTreeNode>(N);
	FinishTree(C, *P);
	PublishTree(C, *P);
	ProjectTreeNoThrow(C, Detail::TNativePublicationPurpose::SourceChange, TTreeProjection::Navigation, {}, nullptr, &P->Navigation);
}

void TCollectionAccess::ConfigureTreeSelection(TTreeView& C, TComponentRef<TTreeNode> Node)
{
	if (Node.GetIdentity() && !Node)
		throw std::invalid_argument("Tree selection expired.");
	if (Node)
		ValidateNode(C, *Node.Get());
	if (C.Tree_->Selected.GetIdentity() == Node.GetIdentity() && C.Tree_->Configured.GetIdentity() == Node.GetIdentity())
		return;
	auto P = PrepareTree(C);
	P->Selected = Node;
	P->Configured = Node;
	FinishTree(C, *P);
	PublishTree(C, *P);
	ProjectTreeNoThrow(C, Detail::TNativePublicationPurpose::SourceChange, TTreeProjection::Navigation, {}, nullptr, &P->Navigation);
}

void TCollectionAccess::ConfigureTreeIndex(TTreeNode& N, std::optional<std::size_t> Value, bool Selected)
{
	const auto S = N.Tree_.lock();
	if (S)
		ValidateImage(*S, Value);
	if (Value && *Value > INT_MAX)
		throw std::out_of_range("Tree image index exceeds native range.");
	auto& Slot = Selected ? N.SelectedImage_ : N.Image_;
	if (Slot == Value)
		return;
	if (S)
		TreeGeneration(*S->Self.Get(), S->Revision, false);
	PublishTreeIndex(N, Value, Selected);
	if (S)
		ProjectTreeNoThrow(*S->Self.Get(), Detail::TNativePublicationPurpose::Presentation, TTreeProjection::Node, TComponentRef<TTreeNode>(N));
}

void TCollectionAccess::PublishTreeHasChildren(TTreeNode& N, bool Value) noexcept
{
	N.HasChildren_ = Value;
	if (const auto S = N.Tree_.lock())
	{
		++S->Revision;
		TWidgetAccess::Commit(*S->Self.Get()->Widget_);
	}
}

void TCollectionAccess::PublishTreeText(TTreeNode& N, std::wstring& Value) noexcept
{
	N.Text_.swap(Value);
	if (const auto S = N.Tree_.lock())
	{
		++S->Revision;
		TWidgetAccess::Commit(*S->Self.Get()->Widget_);
	}
}

void TCollectionAccess::PublishTreeIndex(TTreeNode& N, std::optional<std::size_t> Value, bool Selected) noexcept
{
	(Selected ? N.SelectedImage_ : N.Image_) = Value;
	if (const auto S = N.Tree_.lock())
	{
		++S->Revision;
		TWidgetAccess::Commit(*S->Self.Get()->Widget_, false);
	}
}

bool TCollectionAccess::TreeRawMutation(UINT M)
{
	switch (M)
	{
		case WM_SETTEXT:
		case WM_SETREDRAW:
		case TVM_INSERTITEMA:
		case TVM_INSERTITEMW:
		case TVM_DELETEITEM:
		case TVM_SETITEMA:
		case TVM_SETITEMW:
		case TVM_EXPAND:
		case TVM_SELECTITEM:
		case TVM_SETIMAGELIST:
		case TVM_SORTCHILDREN:
		case TVM_SORTCHILDRENCB:
		case TVM_EDITLABELA:
		case TVM_EDITLABELW:
		case TVM_ENDEDITLABELNOW:
		case TVM_SETINDENT:
		case TVM_SETITEMHEIGHT:
		case TVM_SETSCROLLTIME:
		case TVM_SETTOOLTIPS:
		case TVM_SETBKCOLOR:
		case TVM_SETTEXTCOLOR:
		case TVM_SETLINECOLOR:
		case TVM_SETBORDER:
		case TVM_SETEXTENDEDSTYLE:
			return true;
		default:
			return false;
	}
}

bool TCollectionAccess::ProjectTreeImages(const TTreeProjectionStamp& Stamp)
{
	if (!Stamp.Current())
		return false;
	const auto Images = Stamp.Lease ? Stamp.Lease->Handle : nullptr;
	if (!Stamp.Send(TVM_SETIMAGELIST, TVSIL_NORMAL, reinterpret_cast<LPARAM>(Images)))
		return false;
	// Installing smaller images retains the previous indent. Ask the tree for
	// the current image minimum, keeping the window's original indent as a floor.
	if (!Stamp.Send(TVM_SETINDENT, 0))
		return false;
	const auto Minimum = Stamp.Send(TVM_GETINDENT);
	if (!Minimum || (*Minimum < Stamp.State->DefaultIndent && !Stamp.Send(TVM_SETINDENT, Stamp.State->DefaultIndent)))
		return false;
	if (!InvalidateRect(Stamp.Window, nullptr, FALSE))
		NativeError("Tree image redraw");
	return Stamp.Current();
}

void TCollectionAccess::ProjectTreeNoThrow(TTreeView& C, TNativePublicationPurpose Purpose, TTreeProjection Kind, TComponentRef<TTreeNode> Node,
	const TTreeRemovalDelta* Removal, const TTreeNavigationChange* Navigation) noexcept
{
	TAccessiblePublicationBatch Publication(C.GetContext());
	TProjectionFailureScope Projection(TDeferredFailureSource::ControlViews);
	TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
	if (!C.HandleAllocated())
	{
		try
		{
			TDeferredAccess::PrepareRetry(C);
		}
		catch (...)
		{
			C.Session_->ReportDeferred(std::current_exception(),
				C.GetMode() == TCreationMode::Design ? TDeferredFailureSource::EditorPreview : TDeferredFailureSource::ControlViews);
		}
		return;
	}
	const TTreeProjectionStamp Stamp(C);
	const auto Session = C.Session_;
	const auto Root = C.Design_ ? C.Design_->Root : TComponentRef<TForm>{};
	const auto Retirement = TDeferredAccess::Capture(Root ? static_cast<TWinControl&>(*Root.Get()) : static_cast<TWinControl&>(C),
		C.GetMode() == TCreationMode::Design ? TDeferredFailureSource::EditorPreview : TDeferredFailureSource::ControlViews);
	const auto& S = Stamp.State;
	try
	{
		if (!Stamp.Window)
			return;
		const auto Viewport = CaptureTreeViewport(C);
		TWidgetSuppression Suppress(Stamp.Widget);
		if (Purpose == TNativePublicationPurpose::SourceChange && Kind != TTreeProjection::Images)
			TWidgetAccess::Purge(Stamp.Widget, Stamp.Window, Stamp.Generation);
		if (!Stamp.Current())
			return;
		switch (Kind)
		{
			case TTreeProjection::Whole:
				ProjectTree(C);
				break;
			case TTreeProjection::Insert:
				InsertNode(C, *Node.Get());
				if (!Stamp.Current())
					return;
				if (!Stamp.Send(TVM_SELECTITEM, TVGN_CARET, reinterpret_cast<LPARAM>(TreeHandle(*S, S->Selected.GetIdentity()))))
					return;
				break;
			case TTreeProjection::Node:
				UpdateNode(*Node.Get());
				break;
			case TTreeProjection::Remove:
				// Publish only after every removed branch has left the native tree.
				// Clearing the caret first prevents automatic selection of a sibling.
				if (Removal->ClearCaret && !Stamp.Send(TVM_SELECTITEM, TVGN_CARET, 0))
					return;
				for (const auto Removed : Removal->Handles)
				{
					const auto Result = Stamp.Send(TVM_DELETEITEM, 0, reinterpret_cast<LPARAM>(Removed));
					if (!Result)
						return;
					TreeResult(*Result != FALSE, "Native tree removal failed.");
				}
				break;
			case TTreeProjection::Images:
			{
				if (!ProjectTreeImages(Stamp))
					return;
				break;
			}
			case TTreeProjection::Navigation:
				for (const auto& E : TreeEntriesInOrder(*S))
				{
					auto* N = E.Node.Get();
					if (!Stamp.Send(TVM_EXPAND, N->Expanded_ ? TVE_EXPAND : TVE_COLLAPSE, reinterpret_cast<LPARAM>(E.Handle)))
						return;
					if (!RequireTreeExpansion(Stamp, *N, E.Handle))
						return;
				}
				WidgetFail(TWidgetFault::SelectRow);
				{
					const auto Selected = TreeHandle(*S, S->Selected.GetIdentity());
					if (!Stamp.Send(TVM_SELECTITEM, TVGN_CARET, reinterpret_cast<LPARAM>(Selected)))
						return;
					const auto Actual = Stamp.Send(TVM_GETNEXTITEM, TVGN_CARET);
					if (!Actual)
						return;
					TreeResult(reinterpret_cast<HTREEITEM>(*Actual) == Selected, "Native tree selection differs.");
				}
				break;
		}
		if (Stamp.Current())
		{
			if (Kind == TTreeProjection::Navigation)
				PublishTreeNavigation(C, *Navigation, &Viewport);
			else if (Kind == TTreeProjection::Node && CaptureTreeViewport(C) == Viewport)
			{
				TNativeAccessibilityAccess::SourceChanged(C, TAccessibleChangeKind::State);
				TAccessibilityAccess::Changed(*Node.Get(), std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
			}
			else
				TNativeAccessibilityAccess::PhysicalChanged(C, TAccessibleChangeKind::State);
		}
	}
	catch (...)
	{
		const auto Error = std::current_exception();
		if (auto ApplicationError = TApplicationFailureScope::CurrentError())
		{
			Session->Report(ApplicationError);
			return;
		}
		if (!Stamp.Current())
			return;
		if (S->Batch)
		{
			if (!S->ProjectionFailure)
				S->ProjectionFailure = Error;
		}
		const auto Source = C.GetMode() == TCreationMode::Design ? TDeferredFailureSource::EditorPreview : TDeferredFailureSource::ControlViews;
		TDeferredAccess::Retire(Retirement);
		if (!S->Batch)
			ReportCommandProjectionFailure(Session, Error, TProjectionContext::Reporting, Source);
	}
}
