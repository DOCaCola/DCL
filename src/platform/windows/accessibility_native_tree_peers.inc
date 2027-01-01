struct TNativeTreeRead
{
	TComponentRef<TTreeView> Owner;
	HWND Window;
	std::uint64_t Native, Revision;
	std::optional<TDpi> Dpi;

	explicit TNativeTreeRead(TTreeView& Tree)
		: Owner(Tree)
		, Window(Tree.GetHandle())
		, Native(TNativeAccessibilityAccess::Generation(Tree))
		, Revision(TTreeAccessibilityAccess::Revision(Tree))
		, Dpi(Tree.GetWindowDpi())
	{
	}

	void Check() const
	{
		const auto* Tree = Owner.Get();
		if (!Tree || Tree->GetHandle() != Window || TNativeAccessibilityAccess::Generation(*Tree) != Native)
			throw std::out_of_range("The accessible Tree realization is unavailable.");
		if (TTreeAccessibilityAccess::Revision(*Tree) != Revision || Tree->GetWindowDpi() != Dpi)
			throw std::logic_error("The accessible Tree read was superseded.");
	}

	LRESULT Send(UINT Message, WPARAM W = 0, LPARAM L = 0) const
	{
		const auto Result = SendMessageW(Window, Message, W, L);
		Check();
		return Result;
	}

	SCROLLINFO Scroll(int Axis) const
	{
		SCROLLINFO Info{ sizeof(Info), SIF_RANGE | SIF_PAGE | SIF_POS };
		const auto Read = GetScrollInfo(Window, Axis, &Info);
		Check();
		RequireGeometry(Read, "GetScrollInfo accessible Tree");
		return Info;
	}

	bool HasScrollBar(int Axis) const
	{
		const auto Style = GetWindowLongPtrW(Window, GWL_STYLE);
		Check();
		return (Style & (Axis == SB_HORZ ? WS_HSCROLL : WS_VSCROLL)) != 0;
	}
};

TTreeView& NativeTreeOwner(TComponentRef<TTreeView> Owner)
{
	auto* Tree = Owner.Get();
	if (!Tree)
		throw std::out_of_range("The accessible Tree is unavailable.");
	return *Tree;
}

TTreeView& NativeNodeTree(TComponentRef<TTreeNode> Owner)
{
	auto* Node = Owner.Get();
	if (!Node)
		throw std::out_of_range("The accessible Tree node is unavailable.");
	const auto Tree = Node->GetTreeView();
	if (!Tree || Node->GetOwner() != Tree.Get())
		throw std::out_of_range("The accessible Tree node is detached.");
	return *Tree.Get();
}

bool NativeTreeWithin(const TTreeNode& Node, const TTreeNode& Root)
{
	for (const auto* Current = &Node; Current; Current = Current->GetParentNode().Get())
		if (Current == &Root)
			return true;
	return false;
}

std::int64_t NativeTreeScrollLast(const SCROLLINFO& Info)
{
	return static_cast<std::int64_t>(Info.nMax) - (Info.nPage ? Info.nPage - 1 : 0);
}

TAccessibleScroll NativeTreeScroll(const TNativeTreeRead& Read)
{
	TAccessibleScroll Result;
	const auto Set = [&](int Axis, bool& Scrollable, double& Percent, double& Page)
	{
		if (!Read.HasScrollBar(Axis))
			return;
		const auto Info = Read.Scroll(Axis);
		const auto Last = NativeTreeScrollLast(Info);
		const auto Count = static_cast<std::int64_t>(Info.nMax) - Info.nMin + 1;
		if (Count <= 0 || Info.nPage > static_cast<std::uint64_t>(Count))
			throw std::logic_error("The native Tree scroll range is invalid.");
		if (Last > Info.nMin)
		{
			Scrollable = true;
			Percent = 100.0 * (Info.nPos - static_cast<double>(Info.nMin)) / static_cast<double>(Last - Info.nMin);
			Page = 100.0 * Info.nPage / static_cast<double>(Count);
		}
	};
	Set(SB_HORZ, Result.HorizontalScrollable, Result.HorizontalPercent, Result.HorizontalViewSize);
	Set(SB_VERT, Result.VerticalScrollable, Result.VerticalPercent, Result.VerticalViewSize);
	return Result;
}

struct TNativeTreeScrollCommand
{
	std::optional<WPARAM> Horizontal, Vertical;

	struct TTop
	{
		HTREEITEM Item;
		int Position;
	};

	std::optional<TTop> Top;
};

TNativeTreeScrollCommand PlanNativeTreeScroll(TTreeView& Tree, const TAccessibleRequest& Request)
{
	const TNativeTreeRead Read(Tree);
	TNativeTreeScrollCommand Plan;
	const auto Amount = [](TAccessibleScrollAmount Value) -> std::optional<unsigned>
	{
		switch (Value)
		{
			case TAccessibleScrollAmount::None:
				return {};
			case TAccessibleScrollAmount::SmallDecrement:
				return SB_LINEUP;
			case TAccessibleScrollAmount::SmallIncrement:
				return SB_LINEDOWN;
			case TAccessibleScrollAmount::LargeDecrement:
				return SB_PAGEUP;
			case TAccessibleScrollAmount::LargeIncrement:
				return SB_PAGEDOWN;
			default:
				throw std::invalid_argument("Invalid Tree scroll amount.");
		}
	};
	const auto RequireAxis = [&](int Axis)
	{
		if (!Read.HasScrollBar(Axis))
			throw std::logic_error("The Tree axis cannot scroll.");
		const auto Info = Read.Scroll(Axis);
		if (NativeTreeScrollLast(Info) <= Info.nMin)
			throw std::logic_error("The Tree axis cannot scroll.");
		return Info;
	};
	if (Request.Operation == TAccessibleOperation::Scroll)
	{
		const auto* Value = std::get_if<TAccessibleScrollRequest>(&Request.Argument);
		if (!Value)
			throw std::invalid_argument("Tree scrolling requires scroll amounts.");
		const auto H = Amount(Value->Horizontal), V = Amount(Value->Vertical);
		if (H)
		{
			(void)RequireAxis(SB_HORZ);
			Plan.Horizontal = *H;
		}
		if (V)
		{
			(void)RequireAxis(SB_VERT);
			Plan.Vertical = *V;
		}
	}
	else
	{
		const auto* Value = std::get_if<TAccessibleScrollPercent>(&Request.Argument);
		if (!Value)
			throw std::invalid_argument("Tree scrolling requires percentages.");
		const auto Percent = [&](int Axis, double P) -> std::optional<int>
		{
			if (!std::isfinite(P) || (P != -1 && (P < 0 || P > 100)))
				throw std::invalid_argument("Invalid Tree scroll percentage.");
			if (P == -1)
				return {};
			const auto Info = RequireAxis(Axis);
			const auto Target = TreeScrollPosition(Info.nMin, Info.nMax, Info.nPage, P, Axis == SB_HORZ);
			return Target == Info.nPos ? std::optional<int>{} : std::optional<int>{ Target };
		};
		const auto H = Percent(SB_HORZ, Value->Horizontal), V = Percent(SB_VERT, Value->Vertical);
		if (H)
			Plan.Horizontal = MAKEWPARAM(SB_THUMBPOSITION, *H);
		if (V)
		{
			auto Item = reinterpret_cast<HTREEITEM>(Read.Send(TVM_GETNEXTITEM, TVGN_ROOT));
			for (int Index = 0; Index < *V && Item; ++Index)
				Item = reinterpret_cast<HTREEITEM>(Read.Send(TVM_GETNEXTITEM, TVGN_NEXTVISIBLE, reinterpret_cast<LPARAM>(Item)));
			if (!Item)
				throw std::runtime_error("The native Tree vertical scroll target is unavailable.");
			Plan.Top = TNativeTreeScrollCommand::TTop{ Item, *V };
			if (Read.HasScrollBar(SB_HORZ))
			{
				const auto Horizontal = Read.Scroll(SB_HORZ);
				(void)TreeScrollPosition(Horizontal.nMin, Horizontal.nMax, Horizontal.nPage, 0, true);
				Plan.Horizontal = MAKEWPARAM(SB_THUMBPOSITION, H.value_or(Horizontal.nPos));
			}
		}
	}
	return Plan;
}

class TNativeTreeSourceAdapter final : public TNativeAccessibleSourceAdapter
{
	static TTreeNode* NodeOf(TComponent* Owner)
	{
		return Owner && Owner->GetClassIdentity().IsA(TTreeNode::StaticIdentity()) ? static_cast<TTreeNode*>(Owner) : nullptr;
	}

public:
	explicit TNativeTreeSourceAdapter(TTreeView& Tree)
		: TNativeAccessibleSourceAdapter(true)
		, Tree_(Tree)
	{
	}

	bool Current(const TNativeAccessiblePresentationSource& Source) const override
	{
		if (!Tree_ || Source.Input.Get() != Tree_.Get() || !TNativeAccessibleSourceAdapter::Current(Source))
			return false;
		if (Source.Owner.Get() == Tree_.Get())
			return true;
		const auto* Node = NodeOf(Source.Owner.Get());
		return Node && Node->GetTreeView().Get() == Tree_.Get() && Node->GetOwner() == Tree_.Get();
	}

	TNativeAccessiblePresentationReference Resolve(
		const TNativeAccessiblePresentationSource& Source, const TAccessibleReference& Reference) const override
	{
		const auto Root = Source.Kind == TNativeAccessibleSourceKind::WindowRoot ? Source.shared_from_this() : Source.FragmentRoot.lock();
		if (!Root || !Root->Current())
			throw std::out_of_range("The accessible Tree source is unavailable.");
		if (Reference.Owner.Get() == Tree_.Get())
			return { Root, Reference.Part };
		if (auto* Node = NodeOf(Reference.Owner.Get()); Node && Node->GetTreeView().Get() == Tree_.Get())
		{
			if (Reference.Part)
				throw std::out_of_range("The accessible Tree node part is unavailable.");
			return { TNativeAccessibilityAccess::ChildSource(*Root, Reference, TTreeAccessibilityAccess::Part(*Node), Root->Adapter), 0 };
		}
		return TNativeAccessibleSourceAdapter::Resolve(Source, Reference);
	}

	void ValidateRequest(const TNativeAccessiblePresentationSource& Source, const TAccessibleRequest& Request) const override
	{
		if (Source.Owner.Get() == Tree_.Get() &&
			(Request.Operation == TAccessibleOperation::Scroll || Request.Operation == TAccessibleOperation::SetScrollPercent))
			(void)PlanNativeTreeScroll(NativeTreeOwner(Tree_), Request);
	}

	std::optional<TNativeAccessiblePresentationReference> FocusTarget(
		const TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part) const override;
	std::optional<TNativeAccessiblePresentationReference> HitTarget(
		const TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part, double X, double Y) const override;

private:
	TComponentRef<TTreeView> Tree_;
};

std::optional<TNativeAccessiblePresentationReference> TNativeTreeSourceAdapter::FocusTarget(
	const TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part) const
{
	if (Part)
		throw std::out_of_range("The accessible Tree part is unavailable.");
	auto& Tree = NativeTreeOwner(Tree_);
	if (::GetFocus() != Tree.GetHandle())
		return {};
	const TNativeTreeRead Read(Tree);
	const auto Item = reinterpret_cast<HTREEITEM>(Read.Send(TVM_GETNEXTITEM, TVGN_CARET));
	if (!Item)
		return {};
	const auto Node = TTreeAccessibilityAccess::Node(Tree, Item);
	if (!Node)
		throw std::out_of_range("The native Tree caret is unavailable.");
	if (const auto* Scope = NodeOf(Source.Owner.Get()); Scope && !NativeTreeWithin(*Node.Get(), *Scope))
		return {};
	Read.Check();
	return Resolve(Source, { TComponentRef<TComponent>(*Node.Get()), 0 });
}

std::optional<TNativeAccessiblePresentationReference> TNativeTreeSourceAdapter::HitTarget(
	const TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part, double X, double Y) const
{
	if (Part)
		throw std::out_of_range("The accessible Tree part is unavailable.");
	auto& Tree = NativeTreeOwner(Tree_);
	const TNativeTreeRead Read(Tree);
	if (X < LONG_MIN || X > LONG_MAX || Y < LONG_MIN || Y > LONG_MAX)
		return {};
	TVHITTESTINFO Hit{};
	Hit.pt = { static_cast<LONG>(X), static_cast<LONG>(Y) };
	RequireGeometry(ScreenToClient(Read.Window, &Hit.pt), "ScreenToClient accessible Tree hit");
	Read.Check();
	const auto Item = reinterpret_cast<HTREEITEM>(Read.Send(TVM_HITTEST, 0, reinterpret_cast<LPARAM>(&Hit)));
	if (!Item || !(Hit.flags & (TVHT_ONITEM | TVHT_ONITEMINDENT | TVHT_ONITEMBUTTON | TVHT_ONITEMRIGHT)))
		return {};
	const auto Node = TTreeAccessibilityAccess::Node(Tree, Item);
	if (!Node)
		throw std::out_of_range("The native Tree hit item is unavailable.");
	if (const auto* Scope = NodeOf(Source.Owner.Get()); Scope && !NativeTreeWithin(*Node.Get(), *Scope))
		return {};
	Read.Check();
	return Resolve(Source, { TComponentRef<TComponent>(*Node.Get()), 0 });
}

class TNativeTreeNodePeer final : public TAccessiblePeer
{
public:
	explicit TNativeTreeNodePeer(TTreeNode& Node)
		: TAccessiblePeer(Node)
		, Node_(Node)
	{
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		RequirePart(Id);
		const auto& Tree = NativeNodeTree(Node_);
		if (Tree.GetMode() != TCreationMode::Runtime)
			return { TAccessiblePattern::Legacy };
		TAccessiblePatternSet Patterns{ TAccessiblePattern::Legacy, TAccessiblePattern::SelectionItem, TAccessiblePattern::ScrollItem,
			TAccessiblePattern::ExpandCollapse, TAccessiblePattern::Invoke };
		if (!Tree.GetReadOnly())
			Patterns.Add(TAccessiblePattern::Value);
		return Patterns;
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
	{
		RequirePart(Part);
		auto& Tree = NativeNodeTree(Node_);
		auto& Node = *Node_.Get();
		auto Result = ReadNativeAccessibleControl(Tree, TAccessibleRole::TreeItem, false, true);
		Result.Name = Node.GetText();
		Result.Selected = Tree.GetSelectedNode().Get() == &Node;
		Result.Expand = Node.GetHasChildren() ? (Node.GetExpanded() ? TAccessibleExpandState::Expanded : TAccessibleExpandState::Collapsed)
											  : TAccessibleExpandState::Leaf;
		if (Tree.GetMode() == TCreationMode::Runtime && !Tree.GetReadOnly())
		{
			Result.ReadOnly = false;
			Result.Value = Node.GetText();
		}
		bool ExpandedAncestors = true;
		for (auto Parent = Node.GetParentNode(); Parent; Parent = Parent.Get()->GetParentNode())
			if (!Parent.Get()->GetExpanded())
			{
				ExpandedAncestors = false;
				break;
			}
		Result.Focused = false;
		RECT Visible{};
		if (Tree.HandleAllocated())
		{
			const TNativeTreeRead Native(Tree);
			const auto Item = TTreeAccessibilityAccess::Item(Node);
			const auto Caret = reinterpret_cast<HTREEITEM>(Native.Send(TVM_GETNEXTITEM, TVGN_CARET));
			Result.Focused = ::GetFocus() == Native.Window && Item && Caret == Item;
			if (ExpandedAncestors && Item)
			{
				RECT Row{};
				*reinterpret_cast<HTREEITEM*>(&Row) = Item;
				if (Native.Send(TVM_GETITEMRECT, FALSE, reinterpret_cast<LPARAM>(&Row)))
				{
					RECT Client{};
					POINT Origin{};
					RequireGeometry(GetClientRect(Native.Window, &Client), "GetClientRect accessible Tree node");
					RequireGeometry(ClientToScreen(Native.Window, &Origin), "ClientToScreen accessible Tree node");
					Native.Check();
					OffsetRect(&Row, Origin.x, Origin.y);
					OffsetRect(&Client, Origin.x, Origin.y);
					const RECT Clip{ static_cast<LONG>(Result.Bounds.X), static_cast<LONG>(Result.Bounds.Y),
						static_cast<LONG>(Result.Bounds.X + Result.Bounds.Width), static_cast<LONG>(Result.Bounds.Y + Result.Bounds.Height) };
					RECT Within{};
					IntersectRect(&Within, &Row, &Client);
					IntersectRect(&Visible, &Within, &Clip);
				}
			}
		}
		Result.Offscreen = Result.Offscreen || IsRectEmpty(&Visible);
		Result.Bounds = Result.Offscreen ? TAccessibleBounds{}
										 : TAccessibleBounds{ static_cast<double>(Visible.left), static_cast<double>(Visible.top),
											   static_cast<double>(Visible.right - Visible.left), static_cast<double>(Visible.bottom - Visible.top) };
		return Result;
	}

	std::vector<TAccessibleReference> Children(TAccessiblePartId Part) const override
	{
		RequirePart(Part);
		(void)NativeNodeTree(Node_);
		auto& Node = *Node_.Get();
		std::vector<TAccessibleReference> Result;
		if (Node.GetExpanded())
			for (std::size_t I = 0; I < Node.GetChildCount(); ++I)
				Result.push_back({ TComponentRef<TComponent>(Node.GetChild(I)), 0 });
		return Result;
	}

	std::optional<TAccessibleReference> Parent(TAccessiblePartId Part) const override
	{
		RequirePart(Part);
		auto& Tree = NativeNodeTree(Node_);
		const auto Parent = Node_.Get()->GetParentNode();
		return TAccessibleReference{ Parent ? TComponentRef<TComponent>(*Parent.Get()) : TComponentRef<TComponent>(Tree), 0 };
	}

	std::vector<TAccessibleReference> Selection(TAccessiblePartId Part) const override
	{
		RequirePart(Part);
		return {};
	}

	void Execute(const TAccessibleRequest& Request) override
	{
		RequirePart(Request.Part);
		auto& Tree = NativeNodeTree(Node_);
		auto& Node = *Node_.Get();
		if (Tree.GetMode() != TCreationMode::Runtime || !Tree.HandleAllocated() || !TNativeAccessibilityAccess::InputAllowed(Tree))
			throw std::logic_error("The accessible Tree node cannot accept input.");
		const auto Item = TTreeAccessibilityAccess::Item(Node);
		if (!Item)
			throw std::out_of_range("The native Tree node is unavailable.");
		if (Request.Operation == TAccessibleOperation::SetValue)
		{
			const auto* Text = std::get_if<std::wstring>(&Request.Argument);
			if (!Text)
				throw std::invalid_argument("Tree label editing requires text.");
			if (Tree.GetReadOnly())
				throw std::logic_error("The tree is read-only.");
			TTreeAccessibilityAccess::EditLabel(Tree, Node_, *Text);
			return;
		}
		if (!std::holds_alternative<std::monostate>(Request.Argument))
			throw std::invalid_argument("The Tree node operation requires no argument.");
		if (Request.Operation == TAccessibleOperation::Invoke)
		{
			TTreeAccessibilityAccess::Activate(Tree, Node_);
			return;
		}
		if (Request.Operation == TAccessibleOperation::ScrollIntoView)
		{
			SendMessageW(Tree.GetHandle(), TVM_ENSUREVISIBLE, 0, reinterpret_cast<LPARAM>(Item));
			return;
		}
		if (Request.Operation == TAccessibleOperation::Expand || Request.Operation == TAccessibleOperation::Collapse)
		{
			if (!Node.GetHasChildren())
				throw std::logic_error("A leaf Tree node cannot expand or collapse.");
			const bool Expanded = Request.Operation == TAccessibleOperation::Expand;
			if (Node.GetExpanded() != Expanded)
				SendMessageW(Tree.GetHandle(), TVM_EXPAND, Expanded ? TVE_EXPAND : TVE_COLLAPSE, reinterpret_cast<LPARAM>(Item));
			return;
		}
		const auto Selected = Tree.GetSelectedNode();
		auto Target = Item;
		switch (Request.Operation)
		{
			case TAccessibleOperation::Select:
			case TAccessibleOperation::FocusInternal:
				if (Selected.Get() == &Node)
					return;
				break;
			case TAccessibleOperation::AddToSelection:
				if (Selected.Get() == &Node)
					return;
				if (Selected)
					throw std::logic_error("The Tree cannot add a second selected node.");
				break;
			case TAccessibleOperation::RemoveFromSelection:
				if (Selected.Get() != &Node)
					return;
				Target = nullptr;
				break;
			default:
				throw std::invalid_argument("The accessible Tree node operation is unsupported.");
		}
		const auto Source = TNativeAccessibilityAccess::CaptureSource(Tree);
		const auto Owner = TNativeAccessibilityAccess::CaptureOwner(Node, Tree);
		const auto Accepted = SendMessageW(Tree.GetHandle(), TVM_SELECTITEM, TVGN_CARET, reinterpret_cast<LPARAM>(Target));
		if (!TNativeAccessibilityAccess::SourceCurrent(Source) || !TNativeAccessibilityAccess::OwnerCurrent(Owner))
			return;
		if (!Accepted)
			throw std::runtime_error("The native Tree selection was refused.");
	}

private:
	void RequirePart(TAccessiblePartId Part) const
	{
		if (Part || !Node_)
			throw std::out_of_range("The accessible Tree node part is unavailable.");
	}

	TComponentRef<TTreeNode> Node_;
};

class TNativeTreePeer final : public TNativePassivePeer
{
public:
	explicit TNativeTreePeer(TTreeView& Tree)
		: TNativePassivePeer(Tree, TAccessibleRole::Tree, true)
		, Tree_(Tree)
	{
		TNativeAccessibilityAccess::SourceConfiguration(Tree) =
			TNativeAccessibleSourceConfiguration{ TComponentRef<TComponent>(Tree), 0, std::make_shared<const TNativeTreeSourceAdapter>(Tree), {} };
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		auto Patterns = TWinControlAccessiblePeer::GetPatterns(Id);
		if (GetControl(Id).GetMode() == TCreationMode::Runtime)
		{
			Patterns.Add(TAccessiblePattern::Selection);
			Patterns.Add(TAccessiblePattern::Scroll);
		}
		return Patterns;
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
	{
		auto Result = TNativePassivePeer::ReadState(Part);
		auto& Tree = NativeTreeOwner(Tree_);
		Result.Focused = Result.Focused && !Tree.GetSelectedNode();
		if (Tree.GetMode() == TCreationMode::Runtime)
		{
			Result.SelectionPolicy = { false, false };
			Result.Scroll = TAccessibleScroll{};
			if (Tree.HandleAllocated())
				Result.Scroll = NativeTreeScroll(TNativeTreeRead(Tree));
		}
		return Result;
	}

	std::vector<TAccessibleReference> Children(TAccessiblePartId Part) const override
	{
		auto& Tree = NativeTreeOwner(Tree_);
		if (Part)
			throw std::out_of_range("The accessible Tree part is unavailable.");
		std::vector<TAccessibleReference> Result;
		Result.reserve(Tree.GetRootCount());
		for (std::size_t I = 0; I < Tree.GetRootCount(); ++I)
			Result.push_back({ TComponentRef<TComponent>(Tree.GetRoot(I)), 0 });
		return Result;
	}

	std::vector<TAccessibleReference> Selection(TAccessiblePartId Part) const override
	{
		auto& Tree = NativeTreeOwner(Tree_);
		if (Part)
			throw std::out_of_range("The accessible Tree part is unavailable.");
		const auto Node = Tree.GetSelectedNode();
		return Node ? std::vector<TAccessibleReference>{ { TComponentRef<TComponent>(*Node.Get()), 0 } } : std::vector<TAccessibleReference>{};
	}

	void Execute(const TAccessibleRequest& Request) override
	{
		auto& Tree = NativeTreeOwner(Tree_);
		if (Request.Part || (Request.Operation != TAccessibleOperation::Scroll && Request.Operation != TAccessibleOperation::SetScrollPercent))
			throw std::invalid_argument("The accessible Tree operation is unsupported.");
		if (Tree.GetMode() != TCreationMode::Runtime || !Tree.HandleAllocated() || !TNativeAccessibilityAccess::InputAllowed(Tree))
			throw std::logic_error("The accessible Tree cannot accept input.");
		const auto Source = TNativeAccessibilityAccess::CaptureSource(Tree);
		const auto Owner = TNativeAccessibilityAccess::CaptureOwner(Tree, Tree);
		const auto Current = [&]
		{
			return TNativeAccessibilityAccess::SourceCurrent(Source) && TNativeAccessibilityAccess::OwnerCurrent(Owner);
		};
		const TNativeTreeRead Before(Tree);
		TNativeTreeScrollCommand Plan;
		try
		{
			Plan = PlanNativeTreeScroll(Tree, Request);
		}
		catch (...)
		{
			if (!Current())
				return;
			throw;
		}
		if (!Current())
			return;
		if (Plan.Vertical)
		{
			SendMessageW(Before.Window, WM_VSCROLL, *Plan.Vertical, 0);
			if (!Current())
				return;
			Before.Check();
		}
		if (Plan.Top)
		{
			SendMessageW(Before.Window, TVM_SELECTITEM, TVGN_FIRSTVISIBLE, reinterpret_cast<LPARAM>(Plan.Top->Item));
			if (!Current())
				return;
			Before.Check();
			const auto Actual = Before.Scroll(SB_VERT);
			if (Actual.nPos != Plan.Top->Position)
				throw std::runtime_error("The native Tree vertical scroll position differs from the requested visible item.");
		}
		if (Plan.Horizontal)
		{
			SendMessageW(Before.Window, WM_HSCROLL, *Plan.Horizontal, 0);
			if (!Current())
				return;
			Before.Check();
		}
	}

private:
	TComponentRef<TTreeView> Tree_;
};
