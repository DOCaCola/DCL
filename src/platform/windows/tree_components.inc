struct TTreeNode::TCheckWrite final : TPreparedPropertyWrite
{
	TComponentRef<TTreeNode> Node;
	TComponentRef<TTreeView> Owner;
	TTreeCheckStyles Styles;
	bool CheckBoxes;
	TNodeCheckState Before, After;

	TCheckWrite(TTreeNode& N, TNodeCheckState Value)
		: Node(N)
		, Owner(N.GetTreeView())
		, Styles(Owner ? Owner.Get()->GetCheckStyles() : TTreeCheckStyles::None)
		, CheckBoxes(Owner && Owner.Get()->GetCheckBoxes())
		, Before(N.CheckState_)
		, After(Value)
	{
		if (Value < TNodeCheckState::None || Value > TNodeCheckState::Exclusion)
			throw std::invalid_argument("Invalid tree node check state.");
		if (CheckBoxes)
			(void)Detail::TreeStateIndex(Value, Styles);
	}

	bool IsCurrent() const override
	{
		return Node && Node.Get()->CheckState_ == Before && Node.Get()->GetTreeView().GetIdentity() == Owner.GetIdentity() &&
			(!Owner || (Owner.Get()->GetCheckBoxes() == CheckBoxes && Owner.Get()->GetCheckStyles() == Styles));
	}

	void Publish() noexcept override
	{
		Node.Get()->CheckState_ = After;
		if (auto State = Node.Get()->Tree_.lock())
			++State->Revision;
	}

	void Complete() override
	{
		if (auto Tree = Node.Get()->GetTreeView())
			Detail::TCollectionAccess::ProjectTreeNoThrow(
				*Tree.Get(), Detail::TNativePublicationPurpose::Presentation, Detail::TCollectionAccess::TTreeProjection::Node, Node);
	}
};

struct TTreeNode::TColorWrite final : TPreparedPropertyWrite
{
	TComponentRef<TTreeNode> Node;
	TColorValue Before, After;

	TColorWrite(TTreeNode& N, const TColorValue& Value)
		: Node(N)
		, Before(N.TextColor_)
		, After(Value)
	{
		Detail::ValidateColorValue(Value);
	}

	bool IsCurrent() const override
	{
		return Node && Node.Get()->TextColor_ == Before;
	}

	void Publish() noexcept override
	{
		auto& N = *Node.Get();
		if (auto S = N.Tree_.lock())
		{
			if (!std::holds_alternative<TParentColor>(N.TextColor_))
				--S->ColoredNodes;
			if (!std::holds_alternative<TParentColor>(After))
				++S->ColoredNodes;
		}
		N.TextColor_ = After;
	}

	void Complete() override
	{
		if (auto Tree = Node.Get()->GetTreeView(); Tree && Tree.Get()->HandleAllocated())
		{
			RECT Row{};
			const auto Handle = Detail::TreeHandle(*Node.Get()->Tree_.lock(), Node.GetIdentity());
			if (TreeView_GetItemRect(Tree.Get()->GetHandle(), Handle, &Row, FALSE))
				InvalidateRect(Tree.Get()->GetHandle(), &Row, FALSE);
		}
	}
};

bool TTreeNode::GetChecked() const
{
	return GetCheckState() == TNodeCheckState::Checked;
}

void TTreeNode::SetChecked(bool Value)
{
	SetCheckState(Value ? TNodeCheckState::Checked : TNodeCheckState::Unchecked);
}

TNodeCheckState TTreeNode::GetCheckState() const
{
	GetContext().CheckThread();
	return CheckState_;
}

void TTreeNode::SetCheckState(TNodeCheckState Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (CheckState_ == Value)
		return;
	TCheckWrite Write(*this, Value);
	Write.Publish();
	Write.Complete();
}

TColorValue TTreeNode::GetTextColor() const
{
	GetContext().CheckThread();
	return TextColor_;
}

void TTreeNode::SetTextColor(const TColorValue& Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (TextColor_ == Value)
		return;
	TColorWrite Write(*this, Value);
	Write.Publish();
	Write.Complete();
}

void TTreeNode::MakeVisible()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (auto S = Tree_.lock(); S && S->Self.Get()->HandleAllocated())
		Detail::CallbackSendMessage(
			S->Self.Get()->GetHandle(), TVM_ENSUREVISIBLE, 0, reinterpret_cast<LPARAM>(Detail::TreeHandle(*S, GetIdentity())));
}

TTreeNode::TTreeNode(TConstructionKey Key)
	: TComponent(
		  Key,
		  +[](const TComponent& Owner)
		  {
			  return Owner.GetClassIdentity().IsA(TTreeView::StaticIdentity());
		  })
	, OnExpandedChange_(*this)
{
	AccessiblePart_ = Detail::TAccessibilityAccess::NewPartId(*this);
}

TTreeNode::~TTreeNode() noexcept = default;

void TTreeNode::PrepareDisposal() noexcept
{
}

std::wstring_view TTreeNode::GetText() const
{
	GetContext().CheckThread();
	return Text_;
}

void TTreeNode::SetText(std::wstring_view Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	TControl::ValidateCaption(Value);
	if (Text_ == Value)
		return;
	std::wstring Prepared(Value);
	const auto S = Tree_.lock();
	if (S)
		Detail::TreeGeneration(*S->Self.Get(), S->Revision);
	if (S && Detail::TNativeAccessibilityAccess::Ready(*S->Self.Get()) && UiaClientsAreListening())
	{
		const Detail::TCollectionAccess::TTreeProjectionStamp Before(*S->Self.Get());
		Detail::TNativeAccessibilityAccess::PrepareObservedReference(*S->Self.Get(), { TComponentRef<TComponent>(*this), 0 }, true);
		if (!Before.Current())
			throw std::logic_error("Tree text accessibility preparation was superseded.");
	}
	Detail::TCollectionAccess::PublishTreeText(*this, Prepared);
	if (S)
	{
		Detail::TCollectionAccess::ProjectTreeNoThrow(*S->Self.Get(), Detail::TNativePublicationPurpose::SourceChange,
			Detail::TCollectionAccess::TTreeProjection::Node, TComponentRef<TTreeNode>(*this));
	}
}

TComponentRef<TTreeNode> TTreeNode::GetParentNode() const
{
	GetContext().CheckThread();
	return ParentNode_;
}

TComponentRef<TTreeView> TTreeNode::GetTreeView() const
{
	GetContext().CheckThread();
	const auto S = Tree_.lock();
	return S ? S->Self : TComponentRef<TTreeView>{};
}

void TTreeNode::SetParentNode(TComponentRef<TTreeNode> Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TCollectionAccess::ConfigureTreeParent(*this, Value);
}

int TTreeNode::GetNodeOrder() const
{
	GetContext().CheckThread();
	return NodeOrder_;
}

void TTreeNode::SetNodeOrder(int Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TCollectionAccess::ConfigureTreeParent(*this, ParentNode_, Value);
}

bool TTreeNode::GetHasChildren() const
{
	GetContext().CheckThread();
	return HasChildren_ || !Children_.empty();
}

bool TTreeNode::GetConfiguredHasChildren() const
{
	GetContext().CheckThread();
	return HasChildren_;
}

void TTreeNode::SetHasChildren(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Value == HasChildren_)
		return;
	const auto S = Tree_.lock();
	if (S)
		Detail::TreeGeneration(*S->Self.Get(), S->Revision);
	Detail::TCollectionAccess::PublishTreeHasChildren(*this, Value);
	if (S)
	{
		Detail::TCollectionAccess::ProjectTreeNoThrow(*S->Self.Get(), Detail::TNativePublicationPurpose::SourceChange,
			Detail::TCollectionAccess::TTreeProjection::Node, TComponentRef<TTreeNode>(*this));
	}
}

std::size_t TTreeNode::GetChildCount() const
{
	GetContext().CheckThread();
	return Children_.size();
}

TTreeNode& TTreeNode::GetChild(std::size_t Index) const
{
	GetContext().CheckThread();
	return *Children_.at(Index).Get();
}

bool TTreeNode::GetExpanded() const
{
	GetContext().CheckThread();
	return Expanded_;
}

bool TTreeNode::GetConfiguredExpanded() const
{
	GetContext().CheckThread();
	return ConfiguredExpanded_;
}

void TTreeNode::SetExpanded(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TCollectionAccess::ConfigureTreeExpansion(*this, Value);
}

void TTreeNode::SetConfiguredExpanded(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TCollectionAccess::ConfigureTreeExpansion(*this, Value);
}

std::optional<std::size_t> TTreeNode::GetImageIndex() const
{
	GetContext().CheckThread();
	return Image_;
}

std::optional<std::size_t> TTreeNode::GetSelectedImageIndex() const
{
	GetContext().CheckThread();
	return SelectedImage_;
}

void TTreeNode::SetImageIndex(std::optional<std::size_t> Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TCollectionAccess::ConfigureTreeIndex(*this, Value, false);
}

void TTreeNode::SetSelectedImageIndex(std::optional<std::size_t> Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TCollectionAccess::ConfigureTreeIndex(*this, Value, true);
}

TEvent<>& TTreeNode::GetOnExpandedChange() noexcept
{
	return OnExpandedChange_;
}

TTreeView::TTreeView(TConstructionKey Key)
	: TWinControl(Key, TNativeKind::TreeView, TConstructionModes::RuntimeAndDesign)
	, Tree_(std::make_shared<Detail::TTreeState>(*this))
	, OnCheckStateChanging_(*this)
	, OnCheckStateChanged_(*this)
	, OnExpanding_(*this)
	, OnEditing_(*this)
	, OnEdited_(*this)
	, OnSelectionChange_(*this)
	, OnActivate_(*this)
{
	Detail::TControlInputAccess::Route(*this, Detail::TControlClickRoute::Notification);
}

void TTreeView::ApplyTreeTheme(bool HighContrast)
{
	ClassicTheme_ = HighContrast;
	const auto Result = SetWindowTheme(GetHandle(), HighContrast ? L"" : Detail::ExplorerWindowTheme(), HighContrast ? L"" : nullptr);
	if (FAILED(Result))
		throw std::system_error(Result, std::system_category(), "Tree window theme");
}

void TTreeView::PresentationChanged(const TPresentationChange& Change)
{
	TWinControl::PresentationChanged(Change);
	if (HandleAllocated() && (Change.Flags & TPresentationChangeFlags::Colors) != TPresentationChangeFlags::None)
	{
		const auto Contrast = ExistingSession(GetContext())->Colors.GetEnvironment().HighContrast;
		if (Contrast != ClassicTheme_)
			ApplyTreeTheme(Contrast);
	}
}

void TTreeView::ApplyBranchStyle()
{
	if (!HandleAllocated())
		return;
	const auto Style = GetWindowLongPtrW(GetHandle(), GWL_STYLE);
	SetWindowLongPtrW(GetHandle(), GWL_STYLE, (Style & ~(TVS_HASBUTTONS | TVS_HASLINES | TVS_LINESATROOT)) | Detail::TreeBranchStyle(*this));
	InvalidateRect(GetHandle(), nullptr, FALSE);
}

struct TTreeView::TChecksWrite final : TPreparedPropertyWrite
{
	TComponentRef<TTreeView> Tree;
	bool Before, After;
	TTreeCheckStyles OldStyles, Styles;
	std::uint64_t Revision;

	TChecksWrite(TTreeView& C, bool Enable, TTreeCheckStyles Options)
		: Tree(C)
		, Before(C.CheckBoxes_)
		, After(Enable)
		, OldStyles(C.CheckStyles_)
		, Styles(Options)
		, Revision(C.Tree_->Revision)
	{
		if (static_cast<unsigned>(Styles) > 7)
			throw std::invalid_argument("Invalid tree check styles.");
		if (Enable)
			for (const auto& [Id, Entry] : C.Tree_->Entries)
				(void)Detail::TreeStateIndex(Entry.Node.Get()->CheckState_, Styles);
	}

	bool IsCurrent() const override
	{
		return Tree && Tree.Get()->CheckBoxes_ == Before && Tree.Get()->CheckStyles_ == OldStyles && Tree.Get()->Tree_->Revision == Revision;
	}

	void Publish() noexcept override
	{
		Tree.Get()->CheckBoxes_ = After;
		Tree.Get()->CheckStyles_ = Styles;
	}

	void Complete() override
	{
		if (Tree.Get()->HandleAllocated() && (Before != After || (After && Styles != OldStyles)))
			Tree.Get()->RecreateHandle();
	}
};

bool TTreeView::GetShowButtons() const
{
	GetContext().CheckThread();
	return ShowButtons_;
}

void TTreeView::SetShowButtons(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (ShowButtons_ == Value)
		return;
	ShowButtons_ = Value;
	ApplyBranchStyle();
}

bool TTreeView::GetShowLines() const
{
	GetContext().CheckThread();
	return ShowLines_;
}

void TTreeView::SetShowLines(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (ShowLines_ == Value)
		return;
	ShowLines_ = Value;
	ApplyBranchStyle();
}

bool TTreeView::GetShowRoot() const
{
	GetContext().CheckThread();
	return ShowRoot_;
}

void TTreeView::SetShowRoot(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (ShowRoot_ == Value)
		return;
	ShowRoot_ = Value;
	ApplyBranchStyle();
}

bool TTreeView::GetCheckBoxes() const
{
	GetContext().CheckThread();
	return CheckBoxes_;
}

void TTreeView::SetCheckBoxes(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (CheckBoxes_ == Value)
		return;
	TChecksWrite Write(*this, Value, CheckStyles_);
	Write.Publish();
	Write.Complete();
}

TTreeCheckStyles TTreeView::GetCheckStyles() const
{
	GetContext().CheckThread();
	return CheckStyles_;
}

void TTreeView::SetCheckStyles(TTreeCheckStyles Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (CheckStyles_ == Value)
		return;
	TChecksWrite Write(*this, CheckBoxes_, Value);
	Write.Publish();
	Write.Complete();
}

bool TTreeView::GetReadOnly() const
{
	GetContext().CheckThread();
	return ReadOnly_;
}

void TTreeView::ApplyLabelEditStyle()
{
	const HWND Window = GetHandle();
	if (!Window)
		return;
	const bool Editable = !ReadOnly_ && GetMode() == TCreationMode::Runtime;
	const auto Style = GetWindowLongPtrW(Window, GWL_STYLE);
	SetWindowLongPtrW(Window, GWL_STYLE, Editable ? Style | TVS_EDITLABELS : Style & ~TVS_EDITLABELS);
	if (!Editable && TreeView_GetEditControl(Window))
		EndLabelEdit(true);
}

void TTreeView::SetReadOnly(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Value == ReadOnly_)
		return;
	ReadOnly_ = Value;
	ApplyLabelEditStyle();
}

bool TTreeView::EditLabelEvent(TComponentRef<TTreeNode> Node, bool Starting, std::wstring_view Text)
{
	const Detail::TCollectionAccess::TTreeProjectionStamp Before(*this);
	TTreeLabelEdit Edit{ Node, std::wstring(Text) };
	Detail::ApplicationCallback(
		[&]
		{
			(Starting ? OnEditing_ : OnEdited_).Invoke(Edit);
		});
	if (!Before.Current() || !Node || ReadOnly_ || !Edit.Allow)
		return false;
	if (!Starting)
		Node.Get()->SetText(Edit.Text);
	return true;
}

void Detail::TTreeAccessibilityAccess::EditLabel(TTreeView& Tree, TComponentRef<TTreeNode> Node, std::wstring_view Text)
{
	if (Tree.EditLabelEvent(Node, true, Node.Get()->GetText()))
		Tree.EditLabelEvent(Node, false, Text);
}

bool TTreeView::BeginLabelEdit(TTreeNode& Node)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Node.GetTreeView().Get() != this)
		throw std::invalid_argument("Label editing requires a node in this tree.");
	if (ReadOnly_ || GetMode() != TCreationMode::Runtime || !HandleAllocated())
		return false;
	const auto Item = Tree_->Entries.at(Node.GetIdentity()).Handle;
	return Detail::CallbackSendMessage(GetHandle(), TVM_EDITLABELW, 0, reinterpret_cast<LPARAM>(Item)) != 0;
}

void TTreeView::EndLabelEdit(bool Cancel)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (HandleAllocated())
		Detail::CallbackSendMessage(GetHandle(), TVM_ENDEDITLABELNOW, Cancel, 0);
}

TTreeView::~TTreeView() noexcept
{
	Detail::TCollectionAccess::Destroy(*this);
	if (auto Error = std::exchange(Tree_->ProjectionFailure, {}))
		Detail::TCollectionAccess::ReportDeferred(*this, Error);
}

const wchar_t* TTreeView::NativeCreationText() const
{
	return L"";
}

void TTreeView::ApplyCaption(const std::wstring&)
{
}

std::optional<TContentColorDefaults> TTreeView::GetContentColorDefaults() const
{
	return ColorDefaults_;
}

void TTreeView::ApplyNativeContentColors(const Detail::TNativeContentColors& View)
{
	const TComponentRef<TTreeView> Self(*this);
	const auto Mode = Detail::TNativeContentAccess::DeliveryMode(*this, View);
	Detail::TNativeContentAccess::SendColor(*this, View, TVM_SETBKCOLOR, View.Background->GetProjection().Color);
	if (!Detail::TNativeContentAccess::DeliveryCurrent(
			Self && Detail::TNativeContentAccess::Current(*Self.Get(), View), Mode, "Tree color delivery was superseded."))
		return;
	Detail::TNativeContentAccess::SendColor(*this, View, TVM_SETTEXTCOLOR, View.Text->GetProjection().Color);
	if (!Detail::TNativeContentAccess::DeliveryCurrent(
			Self && Detail::TNativeContentAccess::Current(*Self.Get(), View), Mode, "Tree color delivery was superseded."))
		return;
}

TTreeNode& TTreeView::AddNode(TComponentRef<TTreeNode> Parent, std::wstring_view Text)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	TControl::ValidateCaption(Text);
	if (Parent.GetIdentity() && !Parent)
		throw std::invalid_argument("Tree parent expired.");
	if (Parent)
		Detail::TCollectionAccess::ValidateNode(*this, *Parent.Get());
	auto Pending = MakeComponent<TTreeNode>(GetConstructionContext());
	Pending->Text_ = Text;
	Pending->ParentNode_ = Parent;
	return Adopt(std::move(Pending));
}

void TTreeView::PrepareOwnedComponentAdoption(TComponent& C)
{
	auto* N = Detail::OwnedTreeNode(C);
	if (!N || !N->FirstAdoption_)
		return;
	if (N->ParentNode_)
		Detail::TCollectionAccess::ValidateNode(*this, *N->ParentNode_.Get());
	if (N->ParentNode_.GetIdentity() && !N->ParentNode_)
		throw std::invalid_argument("Tree parent expired.");
	Detail::TCollectionAccess::ValidateImage(*Tree_, N->Image_);
	Detail::TCollectionAccess::ValidateImage(*Tree_, N->SelectedImage_);
	PreparedMembership_ = Detail::TCollectionAccess::PrepareTreeAppend(*this, *N);
}

void TTreeView::ValidatePreparedOwnedComponentAdoption(const TComponent& C) const
{
	const auto* N = Detail::OwnedTreeNode(C);
	if (!N || !N->FirstAdoption_)
		return;
	const auto& P = std::get<Detail::TTreeAppendDelta>(PreparedMembership_->Change);
	if (!P.Basis.Current() || P.Node.Get() != N || P.Parent.GetIdentity() != N->ParentNode_.GetIdentity() || P.PreviousOrder != N->NodeOrder_ ||
		P.Expanded != N->Expanded_ || P.ConfiguredExpanded != N->ConfiguredExpanded_)
		throw std::logic_error("Tree adoption preparation was superseded.");
	Detail::TCollectionAccess::ValidateImage(*Tree_, N->Image_);
	Detail::TCollectionAccess::ValidateImage(*Tree_, N->SelectedImage_);
}

void TTreeView::OwnedComponentAdded(TComponent& C) noexcept
{
	auto* N = Detail::OwnedTreeNode(C);
	if (!N || !N->FirstAdoption_)
		return;
	auto P = std::exchange(PreparedMembership_, {});
	Detail::TCollectionAccess::PublishTreeMembership(*this, *P);
	Detail::TCollectionAccess::ProjectTreeNoThrow(
		*this, Detail::TNativePublicationPurpose::SourceChange, Detail::TCollectionAccess::TTreeProjection::Insert, TComponentRef<TTreeNode>(*N));
}

void TTreeView::PrepareOwnedComponentRemoval(TComponent& C)
{
	auto* N = Detail::OwnedTreeNode(C);
	if (!N || N->Tree_.lock() != Tree_)
		return;
	const std::array Targets{ TComponentRef<TComponent>(C) };
	PreparedMembership_ = Detail::TCollectionAccess::PrepareTreeRemoval(*this, Targets);
}

void TTreeView::ValidatePreparedOwnedComponentRemoval(const TComponent& C) const
{
	const auto* N = Detail::OwnedTreeNode(C);
	if (!N || N->Tree_.lock() != Tree_)
		return;
	if (!std::get<Detail::TTreeRemovalDelta>(PreparedMembership_->Change).Basis.Current())
		throw std::logic_error("Tree removal preparation was superseded.");
}

void TTreeView::OwnedComponentRemoved(TComponent& C) noexcept
{
	auto* N = Detail::OwnedTreeNode(C);
	if (!N || N->Tree_.lock() != Tree_)
		return;
	auto P = std::exchange(PreparedMembership_, {});
	Detail::TCollectionAccess::PublishTreeMembership(*this, *P);
	Detail::TCollectionAccess::ProjectTreeNoThrow(*this, Detail::TNativePublicationPurpose::SourceChange,
		Detail::TCollectionAccess::TTreeProjection::Remove, {}, &std::get<Detail::TTreeRemovalDelta>(P->Change));
}

void TTreeView::PrepareOwnedComponentsRemoval(std::span<const TComponentRef<TComponent>> Components)
{
	PreparedMembership_ = Detail::TCollectionAccess::PrepareTreeRemoval(*this, Components);
}

void TTreeView::ValidatePreparedOwnedComponentsRemoval(std::span<const TComponentRef<TComponent>>) const
{
	if (!std::get<Detail::TTreeRemovalDelta>(PreparedMembership_->Change).Basis.Current())
		throw std::logic_error("Tree batch removal preparation was superseded.");
}

void TTreeView::OwnedComponentsRemoved(std::span<const TComponentRef<TComponent>>) noexcept
{
	auto P = std::exchange(PreparedMembership_, {});
	Detail::TCollectionAccess::PublishTreeMembership(*this, *P);
	Detail::TCollectionAccess::ProjectTreeNoThrow(*this, Detail::TNativePublicationPurpose::SourceChange,
		Detail::TCollectionAccess::TTreeProjection::Remove, {}, &std::get<Detail::TTreeRemovalDelta>(P->Change));
}

void TTreeView::ClearNodes()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	std::vector<TComponentRef<TComponent>> Targets;
	Targets.reserve(Tree_->Entries.size());
	for (std::size_t I = 0; I < GetComponentCount(); ++I)
	{
		auto& Child = GetComponent(I);
		if (Tree_->Entries.contains(Child.GetIdentity()))
			Targets.emplace_back(Child);
	}
	if (!Targets.empty())
		EraseOwnedComponents(Targets);
}

void TTreeView::EraseNode(TTreeNode& Node)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TCollectionAccess::ValidateNode(*this, Node);
	std::vector<TComponentRef<TComponent>> Targets;
	const auto Append = [&](auto&& Self, TTreeNode& Current) -> void
	{
		Detail::ReserveAppendCapacity(Targets);
		Targets.emplace_back(Current);
		for (const auto& Child : Current.Children_)
			Self(Self, *Child.Get());
	};
	Append(Append, Node);
	EraseOwnedComponents(Targets);
}

void TTreeView::MoveNode(TTreeNode& Node, TComponentRef<TTreeNode> Parent, std::size_t Position)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TCollectionAccess::ValidateNode(*this, Node);
	if (Parent.GetIdentity() && !Parent)
		throw std::invalid_argument("Tree parent expired.");
	if (Parent)
	{
		Detail::TCollectionAccess::ValidateNode(*this, *Parent.Get());
		if (Detail::TreeDescendant(*Parent.Get(), Node))
			throw std::invalid_argument("Tree reparenting would create a cycle.");
	}
	const auto& Old = Node.ParentNode_ ? Node.ParentNode_.Get()->Children_ : Tree_->Roots;
	const auto& Next = Parent ? Parent.Get()->Children_ : Tree_->Roots;
	const bool Same = &Old == &Next;
	if (Position > Next.size() - (Same ? 1 : 0))
		throw std::out_of_range("Tree position exceeds sibling count.");
	if (Same &&
		static_cast<std::size_t>(std::find_if(Old.begin(), Old.end(),
									 [&](const auto& Ref)
									 {
										 return Ref.Get() == &Node;
									 }) -
			Old.begin()) == Position)
		return;
	auto P = Detail::TCollectionAccess::PrepareTree(*this);
	auto Target = Next;
	std::erase_if(Target,
		[&](const auto& Ref)
		{
			return Ref.Get() == &Node;
		});
	Target.insert(Target.begin() + Position, TComponentRef<TTreeNode>(Node));
	if (!Same)
	{
		int Order = 0;
		for (const auto& Ref : Old)
			if (Ref.Get() != &Node)
				Detail::TreeCandidate(*P, Ref.GetIdentity()).Order = Order++;
	}
	int Order = 0;
	for (const auto& Ref : Target)
	{
		auto& N = Detail::TreeCandidate(*P, Ref.GetIdentity());
		N.Order = Order++;
		N.Parent = Parent;
	}
	Detail::TCollectionAccess::FinishTree(*this, *P);
	Detail::TCollectionAccess::PublishTree(*this, *P);
	Detail::TCollectionAccess::ProjectTreeNoThrow(
		*this, Detail::TNativePublicationPurpose::SourceChange, Detail::TCollectionAccess::TTreeProjection::Whole);
}

std::size_t TTreeView::GetRootCount() const
{
	GetContext().CheckThread();
	return Tree_->Roots.size();
}

TTreeNode& TTreeView::GetRoot(std::size_t Index) const
{
	GetContext().CheckThread();
	return *Tree_->Roots.at(Index).Get();
}

TComponentRef<TTreeNode> TTreeView::GetActivatedNode() const
{
	GetContext().CheckThread();
	return Tree_->Activated;
}

TComponentRef<TTreeNode> TTreeView::GetSelectedNode() const
{
	GetContext().CheckThread();
	return Tree_->Selected;
}

TComponentRef<TTreeNode> TTreeView::GetConfiguredSelectedNode() const
{
	GetContext().CheckThread();
	return Tree_->Configured;
}

void TTreeView::SetSelectedNode(TComponentRef<TTreeNode> Node)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TCollectionAccess::ConfigureTreeSelection(*this, Node);
}

void TTreeView::SetConfiguredSelectedNode(TComponentRef<TTreeNode> Node)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TCollectionAccess::ConfigureTreeSelection(*this, Node);
}

std::vector<TTreeViewMark> TTreeView::GetViewMarks() const
{
	GetContext().CheckThread();
	std::vector<TTreeViewMark> Result;
	if (const auto Marks = Tree_->Marks)
		for (const auto& Mark : *Marks)
			if (const auto* Node = Mark.Node.Get(); Node && Node->GetOwner() == this && Node->Tree_.lock() == Tree_)
				Result.push_back(Mark);
	return Result;
}

void TTreeView::SetViewMarks(std::span<const TTreeViewMark> Marks)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Marks.empty())
	{
		Tree_->Marks.reset();
		if (HandleAllocated() && !InvalidateRect(GetHandle(), nullptr, FALSE))
			NativeError("Tree mark invalidation");
		return;
	}
	auto Prepared = std::make_shared<std::vector<TTreeViewMark>>();
	Prepared->reserve(Marks.size());
	std::unordered_set<TComponentId> Nodes;
	Nodes.reserve(Marks.size());
	for (const auto& Mark : Marks)
	{
		if (!Mark.Node)
			throw std::invalid_argument("Tree mark node expired.");
		Detail::TCollectionAccess::ValidateNode(*this, *Mark.Node.Get());
		if (!Nodes.insert(Mark.Node.GetIdentity()).second)
			throw std::invalid_argument("Duplicate tree mark.");
		Prepared->push_back(Mark);
	}
	Tree_->Marks = std::move(Prepared);
	if (HandleAllocated() && !InvalidateRect(GetHandle(), nullptr, FALSE))
		NativeError("Tree mark invalidation");
}

TComponentRef<TImageList> TTreeView::GetImages() const
{
	GetContext().CheckThread();
	return Tree_->Images;
}

void TTreeView::SetImages(TComponentRef<TImageList> Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TCollectionAccess::ConfigureTreeImages(*this, Value);
}

void TTreeView::BeginUpdate()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TCollectionAccess::BeginTree(*this);
}

void TTreeView::EndUpdate()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TCollectionAccess::EndTree(*this);
}

TEvent<>& TTreeView::GetOnActivate() noexcept
{
	return OnActivate_;
}

TEvent<>& TTreeView::GetOnSelectionChange() noexcept
{
	return OnSelectionChange_;
}

DCL_BEGIN_COLD_CODE
#include "tree_metadata.inc"
DCL_END_COLD_CODE
