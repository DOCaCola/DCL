namespace Detail
{
	// A branch edit leaves the prefix up to and including the toggled node
	// intact. Allocate fresh ids only for the suffix whose row numbers changed.
	struct TVirtualGridParts
	{
		explicit TVirtualGridParts(TDataGrid& G)
			: Owner(G)
		{
		}

		TComponentRef<TDataGrid> Owner;
		// Each block starts with a row or header container (column -1),
		// followed by its cells. No per-record allocation is needed.
		TAccessiblePartId Headers = 0, Buttons = 0, Columns = 0;
		std::uint64_t FilterRevision = 0;

		struct TBlock
		{
			TAccessiblePartId Start, First, Count;
		};

		std::vector<TBlock> Blocks;

		const TBlock* Block(TAccessiblePartId Id) const
		{
			auto End = std::ranges::upper_bound(Blocks, Id, {}, &TBlock::First);
			if (End == Blocks.begin())
				return nullptr;
			const auto& B = *std::prev(End);
			return Id - B.First < B.Count ? &B : nullptr;
		}

		std::uint64_t Revision = 0, ColumnRevision = 0;

		void Sync()
		{
			auto& G = *Owner.Get();
			if (FilterRevision != G.Data_->FilterRevision || ColumnRevision != G.Data_->ColumnRevision)
			{
				FilterRevision = G.Data_->FilterRevision;
				Buttons = G.Data_->AllowFiltering && G.GetColCount() ? TAccessibilityAccess::NewPartId(G, G.GetColCount()) : 0;
			}
			if (Revision == G.Data_->Revision)
				return;
			const bool SameColumns = ColumnRevision == G.Data_->ColumnRevision;
			Columns = G.GetColCount();
			if (ColumnRevision != G.Data_->ColumnRevision)
			{
				Headers = Columns ? TAccessibilityAccess::NewPartId(G, Columns + 1) : 0;
				ColumnRevision = G.Data_->ColumnRevision;
			}
			const auto Count = G.GetRowCount() * (Columns + 1);
			const auto Keep =
				SameColumns && Revision && Revision + 1 == G.Data_->Revision && G.Data_->Tree ? G.Data_->Tree->Prefix * (Columns + 1) : 0;
			while (!Blocks.empty() && Blocks.back().Start >= Keep)
				Blocks.pop_back();
			if (!Blocks.empty())
				Blocks.back().Count = Keep - Blocks.back().Start;
			if (Count > Keep)
				Blocks.push_back({ Keep, TAccessibilityAccess::NewPartId(G, Count - Keep), Count - Keep });
			Revision = G.Data_->Revision;
		}

		TAccessibleReference Ref(int Row, int Col)
		{
			Sync();
			if (Row < -1 || Row > Owner.Get()->GetRowCount() || Col < (Row < 0 ? 0 : -1) || Col >= static_cast<int>(Columns))
				throw std::out_of_range("Grid cell unavailable.");
			if (Row <= 0)
				return { Owner, (Row == -1 ? Buttons : Headers + 1) + Col };
			const auto Origin = Col < 0 ? TGridCoord{ Col, Row - 1 } : Owner.Get()->Origin({ Col, Row - 1 });
			const auto Index = Origin.Row * (Columns + 1) + (Origin.Col + 1);
			const auto& B = *std::prev(std::ranges::upper_bound(Blocks, Index, {}, &TBlock::Start));
			return { Owner, B.First + Index - B.Start };
		}

		bool RowSelected(int Row) const
		{
			return std::ranges::any_of(Owner.Get()->GetSelection(),
				[Row](const TGridSelection& R)
				{
					return R.First.Row <= Row && Row <= R.Last.Row;
				});
		}

		bool Current(TAccessiblePartId Id)
		{
			Sync();
			return !Id || (Headers && Id - Headers <= Columns) ||
				(Buttons && Id - Buttons < Columns && Owner.Get()->Data_->CanFilter(static_cast<int>(Id - Buttons))) || Block(Id);
		}

		TGridCoord Cell(TAccessiblePartId Id)
		{
			if (!Id || !Current(Id))
				throw std::out_of_range("Grid cell unavailable.");
			if (Headers && Id - Headers <= Columns)
				return { static_cast<int>(Id - Headers) - 1, 0 };
			if (Buttons && Id - Buttons < Columns)
				return { static_cast<int>(Id - Buttons), -1 };
			const auto& B = *Block(Id);
			const auto Index = B.Start + Id - B.First;
			return { static_cast<int>(Index % (Columns + 1)) - 1, static_cast<int>(Index / (Columns + 1)) + 1 };
		}

		std::optional<TGridCoord> Hit(TPixelPoint P) const
		{
			auto Result = Owner.Get()->CellAt(P);
			if (Result)
			{
				++Result->Row;
				if (Result->Row == 0 && Owner.Get()->Data_->CanFilter(Result->Col))
				{
					const auto R = Owner.Get()->FilterRect(Result->Col);
					if (P.X >= R.left && P.X < R.right)
						Result->Row = -1;
				}
			}
			return Result;
		}
	};

	class TVirtualGridAdapter final : public TGridPartAdapter<TVirtualGridParts>
	{
	public:
		using TGridPartAdapter::TGridPartAdapter;

		void ValidateRequest(const TNativeAccessiblePresentationSource& S, const TAccessibleRequest& Request) const override
		{
			if (Request.Operation == TAccessibleOperation::SetRangeValue)
			{
				const auto* V = std::get_if<double>(&Request.Argument);
				if (!V || !std::isfinite(*V) || std::trunc(*V) != *V)
					throw std::invalid_argument("Range input requires an integer.");
			}
			if (Request.Part && Request.Operation == TAccessibleOperation::AddToSelection)
			{
				auto& G = *Parts->Owner.Get();
				auto P = Parts->Cell(Request.Part);
				--P.Row;
				if (!G.GetMultiSelect() && !G.GetSelection().empty() && !(P.Col < 0 ? Parts->RowSelected(P.Row) : G.IsSelected(P)))
					throw std::logic_error("Multiple selection is disabled.");
			}
			TGridPartAdapter::ValidateRequest(S, Request);
		}
	};

	class TVirtualGridPeer final : public TWinControlAccessiblePeer
	{
		std::shared_ptr<TVirtualGridParts> Parts;
		mutable std::optional<std::wstring> HeaderName;

		std::wstring RowName(int Row) const
		{
			auto& G = *Parts->Owner.Get();
			const int Col = G.Data_->SearchFieldColumn();
			return G.GetDisplayText({ Col < G.GetColCount() ? Col : 0, Row });
		}

		TGridCoord Cell(TAccessiblePartId Id) const
		{
			auto P = Parts->Cell(Id);
			--P.Row;
			return P;
		}

	public:
		explicit TVirtualGridPeer(TDataGrid& C)
			: TWinControlAccessiblePeer(C, TAccessibleRole::DataGrid, true, false)
			, Parts(std::make_shared<TVirtualGridParts>(C))
		{
			TNativeAccessibleSourceConfiguration Config;
			Config.Owner = Parts->Owner;
			Config.Adapter = std::make_shared<TVirtualGridAdapter>(Parts);
			TNativeAccessibilityAccess::SourceConfiguration(C) = std::move(Config);
		}

		TAccessibleLookup FocusedPart(TAccessiblePartId Id) const override
		{
			auto& G = *Parts->Owner.Get();
			auto P = G.Data_->KeyboardCell();
			if (Id || P.Col < 0 || !G.GetHandle() || GetFocus() != G.GetHandle())
				return { true, {} };
			return { true, Parts->Ref(P.Row + 1, P.Row >= 0 && G.GetRowSelect() ? -1 : P.Col) };
		}

		TAccessibleLookup FindItem(
			TAccessiblePartId Container, std::optional<TAccessiblePartId> After, const TAccessibleItemQuery& Query) const override
		{
			if (Container)
				return {};
			auto& G = *Parts->Owner.Get();
			int First = 0;
			if (After)
			{
				const auto P = Cell(*After);
				if (P.Col != -1 || P.Row < 0)
					return {};
				First = P.Row + 1;
			}
			const int Count = G.GetColCount() ? G.GetRowCount() : 0;
			const auto Result = [&](int Row) -> TAccessibleLookup
			{
				if (Row >= First && Row < Count)
					return { true, Parts->Ref(Row + 1, -1) };
				return { true, {} };
			};
			using Q = TAccessibleItemProperty;
			if (Query.Property == Q::AutomationId)
				return Result(AccessibleRowIndex(Query.Text));
			const auto& S = *G.Data_;
			const int Focus = S.RowSelect && G.GetHandle() && GetFocus() == G.GetHandle() ? S.KeyboardCell().Row : -1;
			if (Query.Property == Q::HasKeyboardFocus)
				return Result(Query.Flag ? Focus : First + int(First == Focus));
			if (Query.Property == Q::Next)
				return Result(First);
			const auto Revision = S.Revision;
			for (int Row = First; Row < Count; ++Row)
			{
				if (Query.Property == Q::IsSelected)
				{
					if (Query.Flag == (S.RowSelect && Parts->RowSelected(Row)))
						return Result(Row);
					continue;
				}
				const auto Name = RowName(Row);
				if (!Parts->Owner || S.Revision != Revision)
					throw std::out_of_range("The accessible grid search was superseded.");
				if (Name == Query.Text)
					return Result(Row);
			}
			return { true, {} };
		}

		TAccessibleLookup GridCell(TAccessiblePartId Id, int Row, int Column) const override
		{
			if (Id)
				return {};
			if (Row < 0 || Row >= Parts->Owner.Get()->GetRowCount() || Column < 0 || Column >= Parts->Owner.Get()->GetColCount())
				return { true, {} };
			return { true, Parts->Ref(Row + 1, Column) };
		}

		TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
		{
			if (!Id)
			{
				auto P = TWinControlAccessiblePeer::GetPatterns(0);
				if (Parts->Owner.Get()->GetSmoothScroll() != TDataGridScrollMode::None)
					P.Add(TAccessiblePattern::Scroll);
				P.Add(TAccessiblePattern::ItemContainer);
				P.Add(TAccessiblePattern::Grid);
				P.Add(TAccessiblePattern::Table);
				P.Add(TAccessiblePattern::Selection);
				return P;
			}
			const auto P = Cell(Id);
			auto& G = *Parts->Owner.Get();
			const auto& State = *G.Data_;
			if (P.Col == -1)
			{
				TAccessiblePatternSet Patterns{ TAccessiblePattern::Legacy };
				if (P.Row >= 0)
				{
					Patterns.Add(TAccessiblePattern::VirtualizedItem);
					Patterns.Add(TAccessiblePattern::ScrollItem);
					Patterns.Add(TAccessiblePattern::Invoke);
					if (State.RowSelect)
						Patterns.Add(TAccessiblePattern::SelectionItem);
					if (State.Tree)
						Patterns.Add(TAccessiblePattern::ExpandCollapse);
				}
				return Patterns;
			}
			if (P.Row == -2)
				return { TAccessiblePattern::Legacy, TAccessiblePattern::ExpandCollapse };
			if (P.Row < 0)
				return { TAccessiblePattern::Legacy, TAccessiblePattern::Invoke };
			TAccessiblePatternSet Patterns{ TAccessiblePattern::Legacy, TAccessiblePattern::GridItem, TAccessiblePattern::TableItem };
			const auto Status = G.Data_->StateOf(G.Address(P));
			if (!State.RowSelect && Status.CanSelect())
				Patterns.Add(TAccessiblePattern::SelectionItem);
			if (Status.Empty)
				return Patterns;
			const auto Face = State.Column(P.Col).Presentation;
			if (Face == TFace::CheckBox)
				Patterns.Add(TAccessiblePattern::Toggle);
			else if (Face == TFace::Progress || Face == TFace::Rating || Face == TFace::Slider)
				Patterns.Add(TAccessiblePattern::RangeValue);
			else if (CommandFace(Face))
				Patterns.Add(TAccessiblePattern::Invoke);
			else
				Patterns.Add(TAccessiblePattern::Value);
			if (State.Tree && P.Col == State.TreeColumn)
				Patterns.Add(TAccessiblePattern::ExpandCollapse);
			return Patterns;
		}

		TAccessibleSnapshot ReadState(TAccessiblePartId Id) const override
		{
			auto S = TWinControlAccessiblePeer::ReadState(0);
			auto& G = *Parts->Owner.Get();
			if (!Id)
			{
				if (G.GetSmoothScroll() != TDataGridScrollMode::None)
				{
					auto& A = S.Scroll.emplace();
					const auto Dpi = GridScale(G.GetHandle());
					const auto Read = [&](bool Horizontal, bool& Scrollable, double& Position, double& Size)
					{
						const auto View = G.Data_->ScrollRange(Horizontal, Dpi);
						if (View.Last)
						{
							Scrollable = true;
							Position = 100.0 * View.Position / View.Last;
							Size = 100.0 * View.Page / View.Content;
						}
					};
					Read(true, A.HorizontalScrollable, A.HorizontalPercent, A.HorizontalViewSize);
					Read(false, A.VerticalScrollable, A.VerticalPercent, A.VerticalViewSize);
				}
				S.Grid = TAccessibleGrid{ G.GetRowCount(), G.GetColCount() };
				S.TableOrder = TAccessibleTableOrder::RowMajor;
				S.SelectionPolicy = { G.GetMultiSelect(), false };
				S.SelectionPolicy.IdentityRevision = G.Data_->SelectionRevision;
				std::int64_t Count = 0;
				for (const auto& R : G.GetSelection())
				{
					Count += static_cast<std::int64_t>(G.GetRowSelect() ? 1 : R.Last.Col - R.First.Col + 1) * (R.Last.Row - R.First.Row + 1);
					if (Count > 20)
					{
						S.SelectionPolicy.BulkRevision = G.Data_->SelectionRevision;
						break;
					}
				}
				for (int C = 0; C < G.GetColCount(); ++C)
					S.ColumnHeaders.push_back(Parts->Ref(0, C));
				return S;
			}
			auto P = Cell(Id);
			const bool Header = P.Row < 0, Filter = P.Row == -2;
			const bool Container = P.Col < 0;
			const bool Row = Container && !Header;
			const auto& State = *G.Data_;
			S.Role = Header ? TAccessibleRole::HeaderItem : TAccessibleRole::Text;
			S.ReadOnly = Header || Container || !G.CanEdit(P);
			S.Focusable = S.Focusable && (Header ? !Container && !Filter && G.GetHeaderTabStop() : State.RowSelect == Row);
			const auto Focus = State.KeyboardCell();
			S.Focused = S.Focused && S.Focusable && P.Row == Focus.Row && (Row || P.Col == Focus.Col);
			if (!Header && State.Tree && (Row || P.Col == State.TreeColumn))
			{
				const auto Node = State.Tree->At(P.Row);
				S.Expand = !Node.Branch ? TAccessibleExpandState::Leaf
					: Node.Children     ? TAccessibleExpandState::Expanded
										: TAccessibleExpandState::Collapsed;
				S.Level = Node.Level + 1;
				S.PositionInSet = Node.Index + 1;
				S.SizeOfSet = Node.Size;
			}
			if (Container)
			{
				S.Role = Header ? TAccessibleRole::Header : TAccessibleRole::DataItem;
				if (Header)
				{
					if (!HeaderName)
						HeaderName = DefaultHeaderName();
					S.Name = *HeaderName;
				}
				else
				{
					S.Name = RowName(P.Row);
					S.AutomationId = std::to_wstring(P.Row);
					S.Selected = State.RowSelect && Parts->RowSelected(P.Row);
					S.Focusable = S.Focusable && G.RowTarget(P.Row).Row >= 0;
				}
			}
			bool Empty = false;
			if (!Header && !Row)
			{
				const auto Span = G.GetCellSpan(P);
				const auto Status = G.Data_->StateOf(G.Address(P));
				S.Selected = !State.RowSelect && Status.CanSelect() && State.Selected(P);
				Empty = Status.Empty;
				S.Enabled = S.Enabled && Status.Enabled;
				S.Focusable = S.Focusable && Status.CanSelect();
				S.GridItem = TAccessibleGridItem{ { Parts->Owner, 0 }, Span.Origin.Row, Span.Origin.Col, Span.RowSpan, Span.ColumnSpan };
				for (int C = P.Col; C < P.Col + Span.ColumnSpan; ++C)
					S.ColumnHeaders.push_back(Parts->Ref(0, C));
			}
			RECT Visible{};
			auto Client = Container ? G.DataArea() : G.CellArea(P);
			RECT R{};
			if (Container)
			{
				const auto Dpi = GridScale(G.GetHandle());
				Client.left = 0;
				if (Row)
					Client.top = State.Y.Pixels(0, Dpi);
				if (Header || P.Row + 1 >= State.Y.First)
				{
					R.top = State.Y.Offset(P.Row + 1, Dpi);
					R.bottom = GridEnd(R.top, State.Y.Pixels(P.Row + 1, Dpi));
					R.right = Client.right;
				}
			}
			else
				R = Filter ? G.FilterRect(P.Col) : G.CellRect(P);
			S.Offscreen = S.Offscreen || !IntersectRect(&Visible, &R, &Client);
			if (S.Offscreen)
				S.Bounds = {};
			else
			{
				MapWindowPoints(G.GetHandle(), nullptr, reinterpret_cast<POINT*>(&Visible), 2);
				S.Bounds = { double(Visible.left), double(Visible.top), double(Visible.right - Visible.left), double(Visible.bottom - Visible.top) };
			}
			if (Container)
				return S;
			if (Filter)
			{
				S.Role = TAccessibleRole::Button;
				S.Name = L"Filter " + G.Data_->Column(P.Col).Caption;
				S.Expand = G.GetOpenFilterColumn() == P.Col ? TAccessibleExpandState::Expanded : TAccessibleExpandState::Collapsed;
				if (G.HasColumnFilter(P.Col))
					S.ItemStatus = L"Filtered";
				return S;
			}
			if (Header)
			{
				const auto& Hint = State.Column(P.Col).Hint;
				S.HelpText = Hint.empty() ? G.GetFooterText(P.Col) : std::wstring(SplitHint(Hint).Long);
				const auto Direction = G.GetSortIndicator(P.Col);
				if (Direction != TListSortIndicator::None)
					S.ItemStatus = Direction == TListSortIndicator::Ascending ? L"Sorted ascending" : L"Sorted descending";
			}
			else
				S.ItemType = DataGridKindNames.at(static_cast<unsigned>(G.Data_->Column(P.Col).Kind));
			if (Empty)
				return S;
			if (!Header && G.IsNewRow(P.Row))
				S.ItemStatus = L"New record";
			const auto Face = Header ? TFace::Text : G.Data_->Column(P.Col).Presentation;
			if (Face == TFace::CheckBox || Face == TFace::Progress || Face == TFace::Rating || Face == TFace::Slider)
			{
				S.Name = G.Data_->Column(P.Col).Caption;
				TDataGridValue V;
				G.ReadValue(P, V);
				const int N = GraphicValue(Face, V);
				if (Face == TFace::CheckBox)
				{
					S.Role = TAccessibleRole::CheckBox;
					S.Toggle = N ? TAccessibleToggleState::On : TAccessibleToggleState::Off;
				}
				else
				{
					S.Role = Face == TFace::Progress ? TAccessibleRole::ProgressBar : TAccessibleRole::Slider;
					S.Range = TAccessibleRange{ double(N), 0., double(CellMaximum(Face)), 1., Face == TFace::Rating ? 1. : 10., S.ReadOnly };
				}
			}
			else
			{
				if (Face == TFace::Button)
					S.Role = TAccessibleRole::Button;
				if (Face == TFace::Hyperlink)
					S.Role = TAccessibleRole::Link;
				if (Face == TFace::Image)
					S.Role = TAccessibleRole::Image;
				S.Value = G.GetEditor() && P == G.GetCurrentCell() ? G.Data_->Editing->AccessibleText() : G.GetDisplayText(P);
				S.Name = Header ? S.Value : G.Data_->Column(P.Col).Caption;
			}
			return S;
		}

		std::optional<TAccessibleReference> Parent(TAccessiblePartId Id) const override
		{
			if (!Id)
				return TWinControlAccessiblePeer::Parent(0);
			auto P = Cell(Id);
			if (P.Row == -2)
				return Parts->Ref(0, P.Col);
			if (P.Col >= 0)
				return Parts->Ref(P.Row + 1, -1);
			return TAccessibleReference{ Parts->Owner, 0 };
		}

		std::vector<TAccessibleReference> Children(TAccessiblePartId Id) const override
		{
			auto& G = *Parts->Owner.Get();
			auto& S = *G.Data_;
			std::vector<TAccessibleReference> Items;
			if (Id)
			{
				const auto P = Cell(Id);
				if (P.Col >= 0)
				{
					if (P.Row == -1 && S.CanFilter(P.Col))
						return { Parts->Ref(-1, P.Col) };
					return {};
				}
				for (int C = 0; C < S.X.Count; ++C)
				{
					if (P.Row >= 0 && G.Origin({ C, P.Row }) != TGridCoord{ C, P.Row })
						continue;
					Items.push_back(Parts->Ref(P.Row + 1, C));
				}
				return Items;
			}
			if (!S.X.Count)
				return Items;
			Items.push_back(Parts->Ref(0, -1));
			// Include offscreen selections and the current row in display order.
			std::vector<std::pair<int, int>> Ranges;
			// Native scroll bar changes can request children before the new viewport snapshot is saved.
			const auto Dpi = GridScale(G.GetHandle());
			const int Bottom = G.DataArea().bottom;
			int EndRow = S.Y.First;
			while (EndRow < S.Y.Count && S.Y.Offset(EndRow, Dpi) < Bottom)
				++EndRow;
			Ranges.emplace_back(S.Y.First - 1, EndRow - 1);
			if (S.Current.Row >= 0)
				Ranges.emplace_back(S.Current.Row, S.Current.Row + 1);
			for (const auto& Range : G.GetSelection())
				Ranges.emplace_back(Range.First.Row, Range.Last.Row + 1);
			std::ranges::sort(Ranges);
			int Next = 0;
			for (const auto& [Start, End] : Ranges)
				for (Next = std::max(Next, Start); Next < End; ++Next)
					Items.push_back(Parts->Ref(Next + 1, -1));
			return Items;
		}

		std::vector<TAccessibleReference> Selection(TAccessiblePartId Id) const override
		{
			std::vector<TAccessibleReference> Result;
			std::unordered_set<TAccessiblePartId> Seen;
			auto& G = *Parts->Owner.Get();
			if (!Id && G.GetRowSelect())
			{
				for (int Row : G.GetSelectedRows())
					Result.push_back(Parts->Ref(Row + 1, -1));
			}
			else if (!Id)
				for (auto S : G.GetSelection())
					for (int R = S.First.Row; R <= S.Last.Row; ++R)
						for (int C = S.First.Col; C <= S.Last.Col; ++C)
						{
							if (!G.IsSelected({ C, R }))
								continue;
							const auto Ref = Parts->Ref(R + 1, C);
							if (G.Data_->CellSpan.GetBindingKind() == TEventBindingKind::Empty || Seen.insert(Ref.Part).second)
								Result.push_back(Ref);
						}
			return Result;
		}

		void Execute(const TAccessibleRequest& Request) override
		{
			if (!Request.Part)
			{
				auto& Grid = *Parts->Owner.Get();
				if (Grid.GetSmoothScroll() != TDataGridScrollMode::None &&
					(Request.Operation == TAccessibleOperation::Scroll || Request.Operation == TAccessibleOperation::SetScrollPercent))
				{
					const auto& S = *Grid.Data_;
					const auto Dpi = GridScale(Grid.GetHandle());
					const auto Target = [&](bool Horizontal) -> std::int64_t
					{
						const auto A = S.ScrollRange(Horizontal, Dpi);
						if (auto* Percent = std::get_if<TAccessibleScrollPercent>(&Request.Argument))
						{
							const auto Value = Horizontal ? Percent->Horizontal : Percent->Vertical;
							if (Value == -1)
								return A.Position;
							if (!std::isfinite(Value) || Value < 0 || Value > 100)
								throw std::invalid_argument("Invalid grid scroll percentage.");
							return std::llround(A.Last * Value / 100);
						}
						const auto& Amount = std::get<TAccessibleScrollRequest>(Request.Argument);
						switch (Horizontal ? Amount.Horizontal : Amount.Vertical)
						{
							case TAccessibleScrollAmount::SmallDecrement:
								return -A.Line;
							case TAccessibleScrollAmount::SmallIncrement:
								return A.Line;
							case TAccessibleScrollAmount::LargeDecrement:
								return -A.Page;
							case TAccessibleScrollAmount::LargeIncrement:
								return A.Page;
							default:
								return 0;
						}
					};
					const auto X = Target(true);
					const auto Y = Target(false);
					if (Request.Operation == TAccessibleOperation::Scroll)
						S.ScrollBy(X, Y);
					else
						Grid.ScrollViewport(X, Y, true);
					return;
				}
				TWinControlAccessiblePeer::Execute(Request);
				return;
			}
			auto P = Cell(Request.Part);
			auto& G = *Parts->Owner.Get();
			using O = TAccessibleOperation;
			const bool Row = P.Col == -1;
			if (Row)
			{
				if (P.Row < 0)
					throw std::logic_error("The grid header has no action.");
				if (Request.Operation == O::ScrollIntoView || Request.Operation == O::Realize)
				{
					G.RevealCell(P, true);
					return;
				}
				if (Request.Operation == O::Expand || Request.Operation == O::Collapse)
				{
					G.SetExpanded(P.Row, Request.Operation == O::Expand);
					return;
				}
				P = G.RowTarget(P.Row);
				if (P.Row < 0)
					throw std::logic_error("This row cannot receive input.");
				if (Request.Operation == O::Invoke)
				{
					G.Choose(P, false, false, false, true);
					if (Parts->Owner && Parts->Current(Request.Part) && G.GetCurrentCell() == P)
						G.EditOrActivate();
					return;
				}
				if (Request.Operation == O::FocusInternal)
				{
					TNativeAccessibilityAccess::FocusNative(G, G.GetHandle());
					if (Parts->Owner && Parts->Current(Request.Part))
						G.FocusRow(P.Row, TDataGrid::TReveal::None);
					return;
				}
			}
			if (P.Row >= 0 && !G.Selectable(P))
				throw std::logic_error("This cell cannot receive input.");
			if (Request.Operation == O::SetValue)
			{
				G.SetCellValue(P, std::get<std::wstring>(Request.Argument));
				return;
			}
			if (P.Row == -2)
			{
				if (Request.Operation == O::Expand)
					G.ShowFilter(P.Col, true);
				else if (Request.Operation == O::Collapse && G.GetOpenFilterColumn() == P.Col)
					G.CloseFilter();
				return;
			}
			if (P.Row == -1 && Request.Operation == O::FocusInternal && G.GetHeaderTabStop())
			{
				TNativeAccessibilityAccess::FocusNative(G, G.GetHandle());
				if (Parts->Current(Request.Part))
					G.FocusHeader(P.Col);
				return;
			}
			if (P.Row == -1 && Request.Operation == O::Invoke)
			{
				G.HeaderClick(P.Col, false, false);
				return;
			}
			if (P.Row >= 0 && (Request.Operation == O::Invoke || Request.Operation == O::Toggle || Request.Operation == O::SetRangeValue))
			{
				const auto Face = G.Data_->Column(P.Col).Presentation;
				std::optional<int> Target;
				if (Request.Operation == O::SetRangeValue)
				{
					const double N = std::get<double>(Request.Argument);
					if ((Face != TFace::Rating && Face != TFace::Slider) || !std::isfinite(N) || N != std::trunc(N) || N < 0 || N > CellMaximum(Face))
						throw std::invalid_argument("Invalid value for this cell.");
					Target = static_cast<int>(N);
				}
				if ((Request.Operation == O::Invoke && !CommandFace(Face)) || (Request.Operation == O::Toggle && Face != TFace::CheckBox) ||
					!G.ActivateGraphic(P, Target))
					throw std::logic_error("Cell action rejected.");
				return;
			}
			if (P.Row >= 0 && (Request.Operation == O::Expand || Request.Operation == O::Collapse))
			{
				G.SetExpanded(P.Row, Request.Operation == O::Expand);
				return;
			}
			if (Request.Operation == O::FocusInternal)
			{
				TNativeAccessibilityAccess::FocusNative(G, G.GetHandle());
				if (!Parts->Current(Request.Part))
					return;
			}
			else if (Request.Operation != O::Select && Request.Operation != O::AddToSelection && Request.Operation != O::RemoveFromSelection)
				throw std::logic_error("Unsupported cell operation.");
			G.Choose(G.Data_->EntryAddress(P), false, Request.Operation == O::AddToSelection, Request.Operation == O::RemoveFromSelection, true);
		}
	};
}

std::unique_ptr<TAccessiblePeer> TDataGrid::CreateAccessibilityPeer()
{
	return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TVirtualGridPeer>(*this);
}
