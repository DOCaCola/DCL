// A level stores its direct siblings and an offset for each open branch. A
// local change shares the sibling arrays and all unrelated branches.
struct TDataGrid::TTree
{
	using TParent = std::optional<std::uint64_t>;
	struct TLevel;
	using TLink = std::shared_ptr<const TLevel>;

	struct TBranch
	{
		int Index, First;
		TLink Children;
	};

	struct TNode
	{
		int Source, Parent, Level, Index, Size;
		bool Branch;
		TLink Children;
		TParent ParentId;
	};

	struct TSiblings
	{
		std::vector<int> Rows;
		std::vector<bool> Branches;
	};

	struct TLevel
	{
		TParent ParentId;
		std::shared_ptr<const TSiblings> Siblings;
		std::vector<TBranch> Open;
		int Count = 0;

		void Measure()
		{
			Count = static_cast<int>(Siblings->Rows.size());
			int Extra = 0;
			for (auto& B : Open)
			{
				if (B.Children->Count >= INT_MAX - Count)
					throw std::length_error("Tree exceeds the grid row limit.");
				B.First = B.Index + Extra;
				Extra += B.Children->Count;
				Count += B.Children->Count;
			}
		}

		const TBranch* Preceding(int Offset) const
		{
			auto I = std::ranges::upper_bound(Open, Offset, {}, &TBranch::First);
			return I == Open.begin() ? nullptr : &*std::prev(I);
		}
	};

	TLink Root;

	// Keep only nodes with expansion, filter or height state and their paths.
	// A missing child is deleted only when its siblings have been enumerated.
	enum class TVisit
	{
		Unknown,
		Closed,
		Checked,
		Hidden,
		Deleted
	};

	struct TMemory
	{
		TParent Parent;
		bool Expanded = false, FilterToggle = false;
		TVisit Visit = TVisit::Unknown;
		bool Keep = false;
	};

	std::unordered_map<std::uint64_t, TMemory> Nodes;
	bool FilterOpen = true;
	int Removed = 0, Added = 0, Prefix = 0;

	void Remember(const TTree& View, int Row, std::uint64_t Id)
	{
		while (!Nodes.contains(Id))
		{
			const auto Node = View.At(Row);
			Nodes.emplace(Id, TMemory{ Node.ParentId });
			if (!Node.ParentId)
				break;
			Row = Node.Parent;
			Id = *Node.ParentId;
		}
	}

	void SetOpen(std::uint64_t Id, TParent Parent, bool Show, bool Filtered)
	{
		auto& Node = Nodes[Id];
		Node.Parent = Parent;
		if (Node.Visit == TVisit::Unknown)
			Node.Visit = TVisit::Closed;
		if (Filtered)
			Node.FilterToggle = Show != FilterOpen;
		else
			Node.Expanded = Show;
	}

	TVisit Locate(TMemory& Node, bool RootsChecked)
	{
		if (Node.Visit == TVisit::Unknown)
		{
			const auto Roots = RootsChecked ? TVisit::Checked : TVisit::Closed;
			const auto Visit = Node.Parent ? Locate(Nodes.at(*Node.Parent), RootsChecked) : Roots;
			Node.Visit = Visit == TVisit::Checked || Visit == TVisit::Deleted ? TVisit::Deleted : TVisit::Hidden;
		}
		return Node.Visit;
	}

	void Prune(const TState& S, bool RootsChecked)
	{
		for (auto& [Id, Node] : Nodes)
		{
			if (!(Node.Expanded || Node.FilterToggle || S.Heights.contains(Id)) || Locate(Node, RootsChecked) == TVisit::Deleted)
				continue;
			auto* P = &Node;
			while (!P->Keep)
			{
				P->Keep = true;
				if (!P->Parent)
					break;
				P = &Nodes.at(*P->Parent);
			}
		}
		std::erase_if(Nodes,
			[](const auto& Entry)
			{
				return !Entry.second.Keep;
			});
	}

	struct TTransitions
	{
		TEvent<TDataGridTreeChange&>& Before;
		TEvent<const TDataGridTreeRow&>& After;
		std::vector<TDataGridTreeRow> Completed;

		bool Allow(TDataGridTreeRow Node, const auto& Check)
		{
			if (Before.GetBindingKind() == TEventBindingKind::Empty)
				return true;
			TDataGridTreeChange Change{ Node };
			Before.Invoke(Change);
			Check();
			return Change.Allow;
		}

		void Record(TDataGridTreeRow Node)
		{
			if (After.GetBindingKind() != TEventBindingKind::Empty)
				Completed.push_back(Node);
		}
	};

	bool SameGlyphs(int Row, const TTree& Other, int OtherRow, bool Lines) const
	{
		auto A = At(Row), B = Other.At(OtherRow);
		if (A.Level != B.Level || A.Branch != B.Branch || bool(A.Children) != bool(B.Children))
			return false;
		if (Lines && ((Row == 0) != (OtherRow == 0)))
			return false;
		if (Lines && A.Children && (A.Children->Count == 0) != (B.Children->Count == 0))
			return false;
		if (Lines)
			for (;;)
			{
				if ((A.Index + 1 < A.Size) != (B.Index + 1 < B.Size))
					return false;
				if (A.Parent < 0)
					break;
				A = At(A.Parent);
				B = Other.At(B.Parent);
			}
		return true;
	}

	TNode At(int Row) const
	{
		const TLevel* L = Root.get();
		int ParentRow = -1, Depth = 0, Start = 0;
		for (;;)
		{
			const int Relative = Row - Start;
			const auto* B = L->Preceding(Relative);
			const bool Open = B && B->First == Relative;
			if (B && !Open && Relative <= B->First + B->Children->Count)
			{
				ParentRow = Start + B->First;
				Start = ParentRow + 1;
				L = B->Children.get();
				++Depth;
				continue;
			}
			const int I = B ? B->Index + Relative - B->First - (Open ? 0 : B->Children->Count) : Relative;
			return { L->Siblings->Rows[I], ParentRow, Depth, I, static_cast<int>(L->Siblings->Rows.size()), L->Siblings->Branches[I],
				Open ? B->Children : nullptr, L->ParentId };
		}
	}

	static TLink Replace(const TLevel& L, int Offset, TLink Insert)
	{
		auto Result = std::make_shared<TLevel>(L);
		const auto* B = L.Preceding(Offset);
		if (B && Offset > B->First && Offset <= B->First + B->Children->Count)
		{
			Result->Open[B - L.Open.data()].Children = Replace(*B->Children, Offset - B->First - 1, std::move(Insert));
		}
		else if (B && B->First == Offset)
		{
			auto I = Result->Open.begin() + (B - L.Open.data());
			if (Insert)
				I->Children = std::move(Insert);
			else
				Result->Open.erase(I);
		}
		else
		{
			const int Index = B ? B->Index + Offset - B->First - B->Children->Count : Offset;
			if (Insert)
			{
				const auto I = std::ranges::lower_bound(Result->Open, Offset, {}, &TBranch::First);
				Result->Open.insert(I, { Index, Offset, std::move(Insert) });
			}
			else
			{
				// An unloaded branch can turn out to be empty on its first expansion.
				auto Siblings = std::make_shared<TSiblings>(*L.Siblings);
				Siblings->Branches[Index] = false;
				Result->Siblings = std::move(Siblings);
			}
		}
		Result->Measure();
		return Result;
	}

	// A filter traverses the hierarchy to retain paths to matching descendants.
	// This expansion is independent of the user's unfiltered expansion state.
	struct TBuilder
	{
		TTree& Tree;
		const TDataGridSource& Source;
		const TDataGridHierarchy& Hierarchy;
		const TFilters& Filters;
		std::span<const TDataGridSortKey> Keys;
		std::span<const TDataGridSortField> Fields;
		TEvent<TDataGridSortCompare&>& Compare;
		bool Heights;
		TDataGridValue Value;
		std::unordered_set<int> Path;
		// A filtered traversal can find a tracked node under a new parent.
		// Keep the new path only if that subtree contains a remembered ID.
		size_t Found = 0;

		TLink Build(int Parent, TParent ParentId, int Count, const TGridOrder::TMap& Base, const auto& Check)
		{
			if (Parent >= 0)
			{
				if (!Path.insert(Parent).second)
					throw std::invalid_argument("Cyclic grid hierarchy.");
				Count = Hierarchy.GetChildCount(Parent);
				Check();
			}
			if (Count < 0 || Count == INT_MAX)
				throw std::invalid_argument("Invalid tree child count.");
			auto Level = std::make_shared<TLevel>();
			Level->ParentId = ParentId;
			if (ParentId)
			{
				if (auto It = Tree.Nodes.find(*ParentId); It != Tree.Nodes.end())
					It->second.Visit = TVisit::Checked;
			}
			auto Siblings = std::make_shared<TSiblings>();
			Level->Siblings = Siblings;
			const int N = Base ? static_cast<int>(Base->size()) : Count;
			if (!Filters.Active())
			{
				Siblings->Rows.reserve(N);
				Siblings->Branches.reserve(N);
			}
			std::unordered_map<int, TLink> Open;
			for (int I = 0; I < N; ++I)
			{
				const int Row = Parent >= 0 ? Hierarchy.GetChildRow(Parent, I) : Base ? (*Base)[I] : I;
				Check();
				if (Row < 0)
					throw std::invalid_argument("Invalid tree source index.");
				bool Branch = Hierarchy.HasChildren(Row);
				Check();
				const bool Match = Filters.Accept(Source, Row, Value, Check);
				if (Branch || Heights)
				{
					const auto Id = Source.GetRowId(Row);
					Check();
					auto It = Tree.Nodes.find(Id);
					const bool Tracked = It != Tree.Nodes.end();
					if (Tracked)
					{
						auto& Node = It->second;
						Node.Parent = ParentId;
						Node.Visit = Branch ? TVisit::Closed : TVisit::Checked;
						if (!Branch)
							Node.Expanded = Node.FilterToggle = false;
						++Found;
					}
					if (Branch && (Filters.Active() || (Tracked && It->second.Expanded)))
					{
						const bool Show = !Filters.Active() || Tree.FilterOpen != (Tracked && It->second.FilterToggle);
						const auto Start = Found;
						auto Children = Build(Row, Id, 0, {}, Check);
						if (Found != Start && !Tracked)
							Tree.Nodes.emplace(Id, TMemory{ ParentId, false, false, TVisit::Checked });
						Branch = Children->Count != 0;
						if (Branch && Show)
							Open.emplace(Row, std::move(Children));
					}
				}
				if (!Match && !Branch)
					continue;
				Siblings->Rows.push_back(Row);
				Siblings->Branches.push_back(Branch);
			}
			if (Parent >= 0)
				Path.erase(Parent);
			if (!Keys.empty() && Siblings->Rows.size() > 1)
			{
				const TGridOrder::TMap Input = std::make_shared<const std::vector<int>>(std::move(Siblings->Rows));
				const auto Sorted = TGridOrder(Source, Count, Input, Compare).Build(Keys, Fields, Check);
				Siblings->Rows = *Sorted;
				std::unordered_set<int> Branches;
				for (size_t I = 0; I < Input->size(); ++I)
					if (Siblings->Branches[I])
						Branches.insert((*Input)[I]);
				for (size_t I = 0; I < Sorted->size(); ++I)
					Siblings->Branches[I] = Branches.contains((*Sorted)[I]);
			}
			if (!Open.empty())
				for (int I = 0; I < static_cast<int>(Siblings->Rows.size()); ++I)
				{
					const auto F = Open.find(Siblings->Rows[I]);
					if (F != Open.end())
						Level->Open.push_back({ I, 0, std::move(F->second) });
				}
			Level->Measure();
			return Level;
		}

		// Use the already sorted siblings. A veto stops descent before a lazy
		// branch is read. No intermediate row map is published to the control.
		TLink ExpandLevel(TLink Level, int OldFirst, int First, TTransitions& Events, const auto& Check)
		{
			if (std::ranges::find(Level->Siblings->Branches, true) == Level->Siblings->Branches.end())
				return Level;
			auto Result = std::make_shared<TLevel>();
			Result->Siblings = Level->Siblings;
			Result->ParentId = Level->ParentId;
			std::shared_ptr<TSiblings> Resolved;
			const auto& Items = *Level->Siblings;
			auto Open = Level->Open.begin();
			int Previous = OldFirst, Next = First;
			for (int I = 0; I < static_cast<int>(Items.Rows.size()); ++I, ++Previous, ++Next)
			{
				if (!Items.Branches[I])
					continue;
				const int Row = Items.Rows[I];
				TLink Children;
				const bool WasOpen = Open != Level->Open.end() && Open->Index == I;
				if (WasOpen)
					Children = (Open++)->Children;
				else
				{
					const auto Id = Source.GetRowId(Row);
					Check();
					if (!Events.Allow({ OldFirst < 0 ? -1 : Previous, Row, Id }, Check))
						continue;
					Children = Build(Row, Id, 0, {}, Check);
					if (!Children->Count)
					{
						if (!Resolved)
							Result->Siblings = Resolved = std::make_shared<TSiblings>(Items);
						Resolved->Branches[I] = false;
						continue;
					}
					Tree.SetOpen(Id, Level->ParentId, true, Filters.Active());
					Events.Record({ Next, Row, Id });
				}
				if (!Path.insert(Row).second)
					throw std::invalid_argument("Cyclic grid hierarchy.");
				const int Start = WasOpen && OldFirst >= 0 ? Previous + 1 : -1;
				if (WasOpen)
					Previous += Children->Count;
				const auto Entries = Tree.Nodes.size();
				Children = ExpandLevel(Children, Start, Next + 1, Events, Check);
				if (Tree.Nodes.size() != Entries)
					Tree.Nodes.try_emplace(*Children->ParentId, TMemory{ Level->ParentId });
				Path.erase(Row);
				if (Children->Count >= INT_MAX - Next)
					throw std::length_error("Tree exceeds the grid row limit.");
				Next += Children->Count;
				Result->Open.push_back({ I, 0, std::move(Children) });
			}
			Result->Measure();
			return Result;
		}

		TLink CollapseLevel(const TLevel& Level, int First, TTransitions& Events, const auto& Check)
		{
			auto Result = std::make_shared<TLevel>();
			Result->Siblings = Level.Siblings;
			Result->ParentId = Level.ParentId;
			if (Events.Before.GetBindingKind() != TEventBindingKind::Empty || Events.After.GetBindingKind() != TEventBindingKind::Empty)
			{
				for (const auto& Branch : Level.Open)
				{
					const int Display = First + Branch.First;
					const int Row = Level.Siblings->Rows[Branch.Index];
					const auto Entries = Tree.Nodes.size();
					auto Children = CollapseLevel(*Branch.Children, Display + 1, Events, Check);
					if (Tree.Nodes.size() != Entries)
						Tree.Nodes.try_emplace(*Children->ParentId, TMemory{ Level.ParentId });
					const auto Id = Source.GetRowId(Row);
					Check();
					const TDataGridTreeRow Node{ Display, Row, Id };
					if (Events.Allow(Node, Check))
						Events.Record(Node);
					else
					{
						Tree.SetOpen(Id, Level.ParentId, true, Filters.Active());
						Result->Open.push_back({ Branch.Index, 0, std::move(Children) });
					}
				}
			}
			Result->Measure();
			return Result;
		}
	};

	bool Build(TState& S, const TDataGridSource& Source, int Count, const TGridOrder::TMap& Base, const TFilters& Filters,
		std::span<const TDataGridSortKey> Keys, std::span<const TDataGridSortField> Fields, bool Reset, TTreeAction Action, int Row,
		TTransitions& Events, const auto& Check)
	{
		const auto Before = S.Tree;
		TBuilder Builder{ *this, Source, *Source.GetHierarchy(), Filters, Keys, Fields, S.SortCompare, !Reset && !S.Heights.empty() };
		if (!Reset && Before)
		{
			const bool CollapseAll = Action == TTreeAction::CollapseAll;
			const bool KeepFilter = !CollapseAll && Filters.Active() && S.Filters.Active();
			if (KeepFilter)
				FilterOpen = Before->FilterOpen;
			Nodes.reserve(Before->Nodes.size());
			for (const auto& [Id, Old] : Before->Nodes)
				Nodes.emplace(Id, TMemory{ Old.Parent, Old.Expanded && (!CollapseAll || Filters.Active()), Old.FilterToggle && KeepFilter });
			// Source indices may already refer to different records. Use the
			// previous view's stored parent IDs for newly set heights.
			for (const auto& [Id, H] : S.Heights)
			{
				if (H.Row >= 0)
					Remember(*Before, H.Row, Id);
			}
			if (CollapseAll)
			{
				FilterOpen = false;
				Root = Builder.CollapseLevel(*Before->Root, 0, Events, Check);
				return true;
			}
		}
		if (Action == TTreeAction::Rebuild || Action == TTreeAction::Refresh)
		{
			Root = Builder.Build(-1, {}, Count, Base, Check);
			return true;
		}
		if (Action == TTreeAction::ExpandAll)
		{
			Root = Builder.ExpandLevel(Before->Root, 0, 0, Events, Check);
			return true;
		}
		Prefix = Row + 1;
		const auto Node = Before->At(Row);
		const auto Id = Source.GetRowId(Node.Source);
		Check();
		const bool Show = Action != TTreeAction::Collapse;
		const TDataGridTreeRow Target{ Row, Node.Source, Id };
		const bool Changing = Show != bool(Node.Children);
		if (Changing && !Events.Allow(Target, Check))
			return false;
		Remember(*Before, Row, Id);
		TLink Children;
		if (Show)
			Children = Node.Children ? Node.Children : Builder.Build(Node.Source, Id, 0, {}, Check);
		if (Changing && (!Show || Children->Count))
		{
			SetOpen(Id, Node.ParentId, Show, Filters.Active());
			Events.Record(Target);
		}
		if (Action == TTreeAction::ExpandBranch)
		{
			Builder.Path.insert(Node.Source);
			Children = Builder.ExpandLevel(Children, Node.Children ? Prefix : -1, Prefix, Events, Check);
		}
		Removed = Node.Children ? Node.Children->Count : 0;
		Added = Children ? Children->Count : 0;
		Root = Replace(*Before->Root, Row, Added ? Children : nullptr);
		return true;
	}
};

int TDataGrid::GetTreeColumn() const
{
	GetContext().CheckThread();
	return Data_->TreeColumn;
}

void TDataGrid::SetTreeColumn(int Col)
{
	CheckMutable();
	if (Col < 0)
		throw std::invalid_argument("Invalid tree column.");
	if (std::exchange(Data_->TreeColumn, Col) != Col)
	{
		RefreshRowHeights();
		if (IsApplicationReady())
			PublishAccessibilityChanges(std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
	}
}

bool TDataGrid::GetTreeLines() const
{
	GetContext().CheckThread();
	return Data_->TreeLines;
}

void TDataGrid::SetTreeLines(bool V)
{
	CheckMutable();
	if (std::exchange(Data_->TreeLines, V) != V)
		Invalidate();
}

bool TDataGrid::HasChildren(int Row) const
{
	GetSourceRow(Row);
	return Data_->Tree && Data_->Tree->At(Row).Branch;
}

bool TDataGrid::GetExpanded(int Row) const
{
	GetSourceRow(Row);
	return Data_->Tree && Data_->Tree->At(Row).Children;
}

int TDataGrid::GetLevel(int Row) const
{
	GetSourceRow(Row);
	return Data_->Tree ? Data_->Tree->At(Row).Level : 0;
}

int TDataGrid::GetParentRow(int Row) const
{
	GetSourceRow(Row);
	return Data_->Tree ? Data_->Tree->At(Row).Parent : -1;
}

TEvent<TDataGridTreeChange&>& TDataGrid::GetOnExpanding()
{
	return Data_->Expanding;
}

TEvent<const TDataGridTreeRow&>& TDataGrid::GetOnExpanded()
{
	return Data_->Expanded;
}

TEvent<TDataGridTreeChange&>& TDataGrid::GetOnCollapsing()
{
	return Data_->Collapsing;
}

TEvent<const TDataGridTreeRow&>& TDataGrid::GetOnCollapsed()
{
	return Data_->Collapsed;
}

void TDataGrid::SetExpanded(int Row, bool Expanded)
{
	CheckMutable();
	if (HasChildren(Row) && GetExpanded(Row) != Expanded)
		ChangeTree(Expanded ? TTreeAction::Expand : TTreeAction::Collapse, Row);
}

void TDataGrid::ExpandAll()
{
	ChangeTree(TTreeAction::ExpandAll);
}

void TDataGrid::CollapseAll()
{
	ChangeTree(TTreeAction::CollapseAll);
}

void TDataGrid::ChangeTree(TTreeAction Action, int Row)
{
	CheckMutable();
	auto& S = *Data_;
	if (S.Tree)
		ApplyRows(S.Source, S.SourceCount, S.Base, S.Keys, S.Filters, false, Action, Row);
}

bool TDataGrid::TreeKey(const TCustomInput& V)
{
	auto& S = *Data_;
	const auto P = S.Current;
	if (!S.Tree || P.Row < 0 || V.Shift || V.Control || V.Alt)
		return false;
	const auto N = S.Tree->At(P.Row);
	switch (V.Key)
	{
		case VK_RIGHT:
		case VK_LEFT:
			if (!S.RowSelect && P.Col != S.TreeColumn)
				return false;
			if (V.Key == VK_RIGHT)
			{
				if (N.Children)
					Choose({ P.Col, P.Row + 1 }, false, false, false, true);
				else
					SetExpanded(P.Row, true);
			}
			else if (N.Children)
				SetExpanded(P.Row, false);
			else if (N.Parent >= 0)
				Choose({ P.Col, N.Parent }, false, false, false, true);
			return true;
		case VK_MULTIPLY:
			if (N.Branch)
				ChangeTree(TTreeAction::ExpandBranch, P.Row);
			return true;
		case VK_ADD:
		case VK_SUBTRACT:
			SetExpanded(P.Row, V.Key == VK_ADD);
			return true;
		default:
			return false;
	}
}
