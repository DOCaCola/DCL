namespace
{
	struct TGridOrderSuperseded
	{
	};

	// Only identities used by the view need an inverse map. Keep them together
	// and use direct indexing when the tracked IDs form a consecutive interval.
	class TGridLocations
	{
		struct TLocation
		{
			std::uint64_t Id;
			int Row;
		};

		std::vector<TLocation> Entries;
		bool Consecutive = false;

		TLocation* Lookup(std::uint64_t Id)
		{
			if (Consecutive)
			{
				const auto Index = Id - Entries.front().Id;
				return Index < Entries.size() ? &Entries[Index] : nullptr;
			}
			auto I = std::ranges::lower_bound(Entries, Id, {}, &TLocation::Id);
			return I != Entries.end() && I->Id == Id ? &*I : nullptr;
		}

	public:
		explicit TGridLocations(std::size_t Expected)
		{
			Entries.reserve(Expected);
		}

		void Add(std::uint64_t Id, int Row)
		{
			if (Entries.empty() || (Entries.front().Id != Id && Entries.back().Id != Id))
				Entries.push_back({ Id, Row });
		}

		void Prepare()
		{
			if (!std::ranges::is_sorted(Entries, {}, &TLocation::Id))
				std::ranges::sort(Entries, {}, &TLocation::Id);
			Entries.erase(std::ranges::unique(Entries, {}, &TLocation::Id).begin(), Entries.end());
			Consecutive = !Entries.empty() && Entries.back().Id - Entries.front().Id == Entries.size() - 1;
		}

		int& At(std::uint64_t Id)
		{
			return Lookup(Id)->Row;
		}

		bool Resolve(int Count, const auto& Read)
		{
			Prepare();
			// A single tracked ID can be checked anywhere. With more than one,
			// an unchecked gap could hide a repeated ID before the last match.
			const int Limit = Entries.size() == 1 ? Count : std::min(Count, static_cast<int>(Entries.size()));
			if (std::ranges::all_of(Entries,
					[&](auto E)
					{
						return E.Row >= 0 && E.Row < Limit && Read(E.Row) == E.Id;
					}))
				return true;
			for (auto& E : Entries)
				E.Row = -1;
			auto Remaining = Entries.size();
			for (int I = 0; Remaining && I < Count; ++I)
			{
				if (auto* Entry = Lookup(Read(I)))
				{
					if (Entry->Row != -1)
						throw std::invalid_argument("Repeated grid source row identity.");
					Entry->Row = I;
					--Remaining;
				}
			}
			return false;
		}
	};

	// A pass moves indices only. Keep the keys in input order so the next, more
	// significant pass can reuse the same permutation, including tied rows.
	class TGridOrder
	{
	public:
		using TMap = std::shared_ptr<const std::vector<int>>;

		TGridOrder(const TDataGridSource& Source, int Count, const TMap& Base, TEvent<TDataGridSortCompare&>& Compare)
			: Source_(Source)
			, Count_(Count)
			, Base_(Base)
			, Compare_(Compare)
		{
			Order_.resize(Base ? Base->size() : Count);
			std::iota(Order_.begin(), Order_.end(), 0);
		}

		TMap Build(std::span<const TDataGridSortKey> Keys, std::span<const TDataGridSortField> Fields, const auto& Check)
		{
			if (Base_)
				Order_ = *Base_;
			const bool Delegated = Source_.GetSortOrder(Fields, Order_);
			Check();
			if (Delegated)
			{
				if (Base_)
				{
					std::unordered_set<int> Available(Base_->begin(), Base_->end());
					for (const int Row : Order_)
						if (!Available.erase(Row))
							throw std::invalid_argument("Source sort must return a permutation of the supplied rows.");
				}
				else
				{
					std::vector<bool> Available(Count_, true);
					for (const int Row : Order_)
					{
						if (Row < 0 || Row >= Count_ || !Available[Row])
							throw std::invalid_argument("Source sort must return a permutation of the supplied rows.");
						Available[Row] = false;
					}
				}
			}
			else
			{
				std::iota(Order_.begin(), Order_.end(), 0);
				for (auto I = Keys.size(); I > 0; --I)
					SortKey(Keys[I - 1], Fields[I - 1], Check);
				if (Base_)
					for (auto& Row : Order_)
						Row = (*Base_)[Row];
			}
			return std::make_shared<const std::vector<int>>(std::move(Order_));
		}

	private:
		const TDataGridSource& Source_;
		int Count_;
		const TMap& Base_;
		TEvent<TDataGridSortCompare&>& Compare_;
		std::vector<int> Order_;

		int Row(int Index) const
		{
			return Base_ ? (*Base_)[Index] : Index;
		}

		static std::uint64_t SortBits(const TDataGridValue& V, TDataGridColumnKind Kind)
		{
			using K = TDataGridColumnKind;
			constexpr auto Sign = std::uint64_t{ 1 } << 63;
			switch (Kind)
			{
				case K::Integer:
					return static_cast<std::uint64_t>(V.GetInteger()) ^ Sign;
				case K::Currency:
					return static_cast<std::uint64_t>(V.GetCurrency().GetCoefficient()) ^ Sign;
				case K::Float:
				{
					const double Number = V.GetFloat();
					const auto Bits = std::bit_cast<std::uint64_t>(Number == 0 ? 0.0 : Number);
					return Bits & Sign ? ~Bits : Bits ^ Sign;
				}
				case K::Time:
					return V.GetTime().count();
				case K::Date:
				case K::DateTime:
				{
					const auto D = Kind == K::Date ? V.GetDate() : V.GetDateTime().GetDate();
					const auto Date = (D.GetYear() * 16ULL + D.GetMonth()) * 32 + D.GetDay();
					return Kind == K::Date ? Date : Date * 86400000 + GridTime(V.GetDateTime()).count();
				}
				default:
					throw std::logic_error("Expected a fixed-size grid sort key.");
			}
		}

		void Radix(TDataGridSortField Field, const auto& Read)
		{
			const int Count = static_cast<int>(Order_.size());
			const bool Descending = Field.Direction == TListSortIndicator::Descending;
			std::vector<std::uint64_t> Bits;
			Bits.reserve(Count);
			std::vector<bool> Empty;
			int Blanks = 0;
			std::uint64_t Differences = 0, FirstValue = 0;
			TDataGridValue V;
			for (int I = 0; I < Count; ++I)
			{
				Read(I, V);
				if (V.IsEmpty())
				{
					if (!Blanks)
						Empty.resize(Count);
					Empty[I] = true;
					++Blanks;
					Bits.push_back(0);
				}
				else
				{
					const auto Value = SortBits(V, Field.Kind);
					Bits.push_back(Descending ? ~Value : Value);
					if (I == Blanks)
						FirstValue = Bits.back();
					Differences |= Bits.back() ^ FirstValue;
				}
			}
			if (Blanks == Count || (!Blanks && !Differences))
				return;
			std::vector<int> Scratch(Count);
			// Keep nulls outside the digit passes. Every bit pattern can be a valid integer.
			const int First = Descending ? 0 : Blanks;
			const int End = First + (Count - Blanks);
			if (Blanks)
			{
				int Blank = Descending ? End : 0, Filled = First;
				for (int I : Order_)
					Scratch[Empty[I] ? Blank++ : Filled++] = I;
				Order_.swap(Scratch);
			}
			auto Input = std::span(Order_).subspan(First, End - First);
			auto Output = std::span(Scratch).subspan(First, End - First);
			for (int Shift = 0; Differences; Shift += 8, Differences >>= 8)
			{
				if (!(Differences & 255))
					continue;
				std::array<int, 256> Next{};
				const auto Digit = [&](int I)
				{
					return (Bits[I] >> Shift) & 255;
				};
				for (int I : Input)
					++Next[Digit(I)];
				int Position = 0;
				for (auto& Offset : Next)
					Position += std::exchange(Offset, Position);
				for (int I : Input)
					Output[Next[Digit(I)]++] = I;
				std::swap(Input, Output);
			}
			if (Input.data() != Order_.data() + First)
				std::copy(Input.begin(), Input.end(), Order_.begin() + First);
		}

		void SortKey(TDataGridSortKey Key, TDataGridSortField Field, const auto& Check)
		{
			const auto Read = [&](int I, TDataGridValue& V)
			{
				V.Clear();
				Source_.GetValue(Row(I), Field.Field, V);
				Check();
				if (!V.IsEmpty() && V.GetKind() != Field.Kind)
					throw std::invalid_argument("Grid source value does not match the column kind.");
			};
			const auto Stable = [&](const auto& Compare)
			{
				std::stable_sort(Order_.begin(), Order_.end(),
					[&](int I, int J)
					{
						const int Result = Compare(I, J);
						return Key.Direction == TListSortIndicator::Ascending ? Result < 0 : Result > 0;
					});
			};
			const bool Custom = Compare_.GetBindingKind() != TEventBindingKind::Empty;
			// Short sibling lists cost less to compare than to distribute into buckets.
			if (!Custom && Field.Kind != TDataGridColumnKind::Text && Order_.size() >= 64)
			{
				Radix(Field, Read);
				return;
			}
			const auto By = [&](auto Get, auto Put)
			{
				using R = std::invoke_result_t<decltype(Get), const TDataGridValue&>;
				using T = std::conditional_t<std::is_same_v<R, std::wstring_view>, std::wstring,
					std::conditional_t<std::is_default_constructible_v<R>, R, std::optional<R>>>;
				std::vector<T> Values;
				std::vector<bool> Empty;
				Values.reserve(Order_.size());
				TDataGridValue V;
				for (int I = 0; I < static_cast<int>(Order_.size()); ++I)
				{
					Read(I, V);
					if (V.IsEmpty())
					{
						if (Empty.empty())
							Empty.resize(Order_.size());
						Empty[I] = true;
						Values.emplace_back();
					}
					else
						Values.emplace_back((V.*Get)());
				}
				const auto ValueAt = [&](int I) -> R
				{
					if constexpr (std::is_default_constructible_v<R>)
						return Values[I];
					else
						return *Values[I];
				};
				TDataGridValue First, Second;
				Stable(
					[&](int I, int J)
					{
						if (!Empty.empty() && (Empty[I] || Empty[J]))
							return int(Empty[J]) - int(Empty[I]);
						if (Custom)
						{
							(First.*Put)(ValueAt(I));
							(Second.*Put)(ValueAt(J));
							TDataGridSortCompare Args{ Key.Column, Field.Field, Row(I), Row(J), First, Second, {} };
							Compare_.Invoke(Args);
							Check();
							if (Args.Result)
								return *Args.Result;
						}
						return CompareGridValues(ValueAt(I), ValueAt(J));
					});
			};
			using K = TDataGridColumnKind;
			switch (Field.Kind)
			{
				case K::Text:
					By(&TDataGridValue::GetText, &TDataGridValue::SetText);
					break;
				case K::Integer:
					By(&TDataGridValue::GetInteger, &TDataGridValue::SetInteger);
					break;
				case K::Float:
					By(&TDataGridValue::GetFloat, &TDataGridValue::SetFloat);
					break;
				case K::Currency:
					By(&TDataGridValue::GetCurrency, &TDataGridValue::SetCurrency);
					break;
				case K::Date:
					By(&TDataGridValue::GetDate, &TDataGridValue::SetDate);
					break;
				case K::Time:
					By(&TDataGridValue::GetTime, &TDataGridValue::SetTime);
					break;
				case K::DateTime:
					By(&TDataGridValue::GetDateTime, &TDataGridValue::SetDateTime);
					break;
			}
		}
	};
}

#include "virtual_grid_tree.inc"
#include "virtual_grid_footer.inc"

void TDataGrid::SetSource(std::shared_ptr<TDataGridSource> Source)
{
	RefreshRows(std::move(Source), {});
}

void TDataGrid::RefreshRows(std::shared_ptr<TDataGridSource> Source, std::optional<int> TopRow)
{
	CheckMutable();
	const TComponentRef<TDataGrid> Self(*this);
	const auto Revision = Data_->Revision;
	CancelEdit();
	if (!Self || Data_->Revision != Revision)
		return;
	const auto Selection = Data_->SelectionRevision, Heights = Data_->HeightRevision, Focus = Data_->FocusRevision;
	const int Count = Source ? Source->GetRowCount() : 0;
	if (!Self || Data_->Revision != Revision || Data_->SelectionRevision != Selection || Data_->HeightRevision != Heights ||
		Data_->FocusRevision != Focus)
		return;
	if (Count < 0 || Count == INT_MAX)
		throw std::invalid_argument("Invalid virtual row count.");
	const bool Reset = Source != Data_->Source;
	ApplyRows(std::move(Source), Count, {}, Data_->Keys, Data_->Filters, Reset, Reset ? TTreeAction::Rebuild : TTreeAction::Refresh, -1, TopRow);
}

void TDataGrid::RefreshSource()
{
	SetSource(GetSource());
}

void TDataGrid::RefreshSource(int TopRow)
{
	if (TopRow < 0)
		throw std::out_of_range("Invalid display row.");
	RefreshRows(GetSource(), TopRow);
}

void TDataGrid::SetRowMap(std::span<const int> Rows)
{
	CheckMutable();
	auto& S = *Data_;
	if (Rows.size() > static_cast<size_t>(S.SourceCount))
		throw std::invalid_argument("Too many mapped rows.");
	std::vector<bool> Seen(S.SourceCount);
	bool Identity = Rows.size() == static_cast<size_t>(S.SourceCount);
	int Index = 0;
	for (int Row : Rows)
	{
		if (Row < 0 || Row >= S.SourceCount || Seen[Row])
			throw std::invalid_argument("Invalid or repeated source row.");
		Seen[Row] = true;
		Identity = Identity && Row == Index;
		++Index;
	}
	ApplyRows(
		S.Source, S.SourceCount, Identity ? nullptr : std::make_shared<const std::vector<int>>(Rows.begin(), Rows.end()), S.Keys, S.Filters, false);
}

void TDataGrid::ClearRowMap()
{
	CheckMutable();
	auto& S = *Data_;
	ApplyRows(S.Source, S.SourceCount, {}, S.Keys, S.Filters, false);
}

void TDataGrid::RememberSelection()
{
	auto& S = *Data_;
	if (!S.RowSelect || S.Current.Row >= 0)
		ResolveCurrent();
	const auto Self = S.Owner;
	const auto Revision = S.Revision, Selection = S.SelectionRevision;
	S.SelectedIds.clear();
	for (auto Range : S.Selection)
		for (int I = Range.First.Row; I <= Range.Last.Row; ++I)
		{
			const auto Id = GetRowId(I);
			if (!Self || Revision != S.Revision || Selection != S.SelectionRevision)
				return;
			S.SelectedIds.push_back(Id);
		}
	S.RememberFocus();
}

void TDataGrid::TState::RememberFocus()
{
	if (Current.Row >= 0)
	{
		const auto Self = Owner;
		const auto Version = Revision, SelectionVersion = SelectionRevision, FocusVersion = FocusRevision;
		const auto Focus = Self.Get()->GetRowId(Current.Row);
		if (!Self || Revision != Version || SelectionRevision != SelectionVersion || FocusRevision != FocusVersion)
			return;
		const auto Start = Anchor.Row == Current.Row ? Focus : Self.Get()->GetRowId(Anchor.Row);
		if (!Self || Revision != Version || SelectionRevision != SelectionVersion || FocusRevision != FocusVersion)
			return;
		CurrentId = Focus;
		AnchorId = Start;
	}
	else
	{
		CurrentId.reset();
		AnchorId.reset();
	}
}

struct TDataGrid::TState::TPreviousView
{
	int First, Append;
	std::int64_t Origin;
	TGridCoord Current;
	std::shared_ptr<const TTree> Tree;
	std::vector<TGridSelection> Selection;

	void InvalidateChanges(TDataGrid& Grid, std::span<const TVisibleRow> Before, bool ResetSelection) const
	{
		auto& S = *Grid.Data_;
		const auto W = Grid.GetHandle();
		const auto HeaderHeight = S.Y.Pixels(0, GridScale(W));
		const bool PhaseChanged = S.Tree && S.TreeLines && ((Origin ^ S.Y.Position(GridScale(W))) & 1);
		const bool Indexed = S.CellState.GetBindingKind() != TEventBindingKind::Empty || S.CellStyle.GetBindingKind() != TEventBindingKind::Empty ||
			S.CellSpan.GetBindingKind() != TEventBindingKind::Empty || S.DrawCell.GetBindingKind() != TEventBindingKind::Empty;
		const auto ChangedLine = [&](int Old, int Row)
		{
			if ((Old == Append) != Grid.IsNewRow(Row) || (Old == Current.Row) != (Row == S.Current.Row) ||
				(Row == S.Current.Row && (Current.Col != S.Current.Col || ResetSelection)))
				return true;
			if (ResetSelection &&
				std::ranges::any_of(Selection,
					[Old](const auto& Range)
					{
						return Range.First.Row <= Old && Old <= Range.Last.Row;
					}))
				return true;
			if (Old != Row && (Indexed || (S.AlternatingRows && ((Old ^ Row) & 1))))
				return true;
			return PhaseChanged || bool(Tree) != bool(S.Tree) || (S.Tree && !S.Tree->SameGlyphs(Row, *Tree, Old, S.TreeLines));
		};
		// Compare physical strips, even when a height change has shifted the
		// index of a later strip in the snapshot. Surviving selections follow IDs.
		const auto Hover = S.Hot;
		if (Hover && Hover->Row >= 0)
			S.Hot.reset();
		size_t I = 0;
		int Row = S.Y.First - 1;
		for (const auto& Line : S.Viewport)
		{
			while (I < Before.size() && Before[I].Top < Line.Top)
				++I;
			const int Old = First + static_cast<int>(I);
			const bool Same = I < Before.size() && Line.Top == Before[I].Top && Line.Bottom == Before[I].Bottom && Line.Id == Before[I].Id;
			if (Same && Hover && Hover->Row == Old)
				S.Hot = TGridCoord{ Hover->Col, Row };
			if (!Same || ChangedLine(Old, Row))
				Grid.InvalidateRow(Row);
			++Row;
		}
		if (Hover && !S.Hot)
			S.Tip.Hide();
		Grid.TrackHot(S.Pointer);
		// A shorter view may expose background below the last remaining row.
		if (!Before.empty())
		{
			auto Tail = Grid.DataArea();
			Tail.left = 0;
			Tail.top = S.Viewport.empty() ? HeaderHeight : S.Viewport.back().Bottom;
			Tail.bottom = std::min<LONG>(Tail.bottom, Before.back().Bottom);
			if (!IsRectEmpty(&Tail))
				InvalidateRect(W, &Tail, FALSE);
		}
	}
};

void TDataGrid::ApplyRows(std::shared_ptr<TDataGridSource> Source, int Count, TGridOrder::TMap Base, std::vector<TDataGridSortKey> Keys,
	TFilters Filters, bool Reset, TTreeAction Action, int Branch, std::optional<int> RequestedTop)
{
	auto& S = *Data_;
	const auto Revision = S.Revision;
	const TComponentRef<TDataGrid> Self(*this);
	if (!CommitEdit() || !Self || S.Revision != Revision)
		return;
	Filters.ResolveDates();
	const auto SelectionRevision = S.SelectionRevision, HeightRevision = S.HeightRevision, FocusRevision = S.FocusRevision;
	const auto Check = [&]
	{
		if (!Self || S.Revision != Revision || S.SelectionRevision != SelectionRevision || S.HeightRevision != HeightRevision ||
			S.FocusRevision != FocusRevision)
			throw TGridOrderSuperseded{};
	};
	std::vector<TDataGridSortField> Fields;
	for (const auto& Key : Keys)
	{
		const auto& Column = S.Column(Key.Column);
		Fields.push_back({ Column.Field < 0 ? S.Visible[Key.Column] : Column.Field, Key.Direction, Column.Kind });
	}
	std::shared_ptr<TTree> Tree;
	const bool Refresh = Action == TTreeAction::Refresh;
	const bool Collapsing = Action == TTreeAction::Collapse || Action == TTreeAction::CollapseAll;
	TTree::TTransitions Events{ Collapsing ? S.Collapsing : S.Expanding, Collapsing ? S.Collapsed : S.Expanded };
	auto Map = Base;
	int N = Base ? static_cast<int>(Base->size()) : Count;
	std::optional<std::uint64_t> NewId;
	std::vector<TDataGridValue> Footer;
	bool Restore = false, SamePositions = false;
	bool IdentityChanged = false;
	TGridLocations Locations(Reset ? 0 : S.Heights.size() + S.SelectedIds.size() + 3);
	std::vector<std::pair<int, std::uint64_t>> Ancestors;
	TGridLocations HiddenHeights(0);
	try
	{
		const bool Hierarchical = Source && Source->GetHierarchy();
		Check();
		if (Hierarchical)
		{
			Tree = std::make_shared<TTree>();
			if (!Tree->Build(S, *Source, Count, Base, Filters, Keys, Fields, Reset, Action, Branch, Events, Check))
				return;
			Tree->Prune(S, Refresh);
			N = Tree->Root->Count;
			Map.reset();
		}
		else if (Filters.Active() && N)
		{
			TDataGridValue V;
			std::vector<int> Matched;
			for (int I = 0; I < N; ++I)
			{
				const int Row = Base ? (*Base)[I] : I;
				if (Filters.Accept(*Source, Row, V, Check))
					Matched.push_back(Row);
			}
			if (Matched.size() != static_cast<size_t>(N))
			{
				N = static_cast<int>(Matched.size());
				Map = std::make_shared<const std::vector<int>>(std::move(Matched));
			}
		}
		// A plain sort changes the order but not the aggregate inputs.
		if (!Tree && !Filters.Active() && Keys != S.Keys)
			Footer = S.Footer;
		else
			Footer = S.Summarize(Source, N,
				[&](int I)
				{
					return Tree ? Tree->At(I).Source : Map ? (*Map)[I] : I;
				},
				Check, {});
		if (!Tree && !Keys.empty() && N > 0)
			Map = TGridOrder(*Source, Count, Map, S.SortCompare).Build(Keys, Fields, Check);
		// The append slot is outside the data order and is never aggregated.
		if (S.AllowUserToAddRows && Source && !Tree && !Base)
		{
			if (auto* Writer = Source->GetWriter())
				NewId = Writer->GetNewRowId();
			Check();
			if (NewId)
			{
				if (N >= INT_MAX - 1)
					throw std::length_error("No space for the new record.");
				++N;
			}
		}
		Restore = !Reset && N && S.Y.Count > 1;
		IdentityChanged = N != S.Y.Count - 1;
		if (Refresh && !IdentityChanged)
		{
			int I = S.Y.First - 1;
			for (const auto& Row : S.Viewport)
			{
				const auto Id = NewId && I == N - 1 ? *NewId : Source->GetRowId(Tree ? Tree->At(I).Source : Map ? (*Map)[I] : I);
				Check();
				if (Id != Row.Id)
				{
					IdentityChanged = true;
					break;
				}
				++I;
			}
		}
		if (Restore && Branch >= 0 && (!Tree->Removed || !Tree->Added))
		{
			// Inserting or removing a contiguous branch translates known positions directly.
			const auto Position = [&](int R)
			{
				if (R <= Branch)
					return R;
				if (R <= Branch + Tree->Removed)
					return -1;
				return R + Tree->Added - Tree->Removed;
			};
			bool Hidden = false;
			for (const auto& [Id, H] : S.Heights)
			{
				Locations.Add(Id, Position(H.Row));
				Hidden |= H.Row < 0;
			}
			size_t I = 0;
			for (const auto& Range : S.Selection)
				for (int R = Range.First.Row; R <= Range.Last.Row; ++R)
					Locations.Add(S.SelectedIds[I++], Position(R));
			if (S.CurrentId)
				Locations.Add(*S.CurrentId, Position(S.Current.Row));
			if (S.AnchorId)
				Locations.Add(*S.AnchorId, Position(S.Anchor.Row));
			if (S.TopId)
				Locations.Add(*S.TopId, Position(S.Y.First - 1));
			Locations.Prepare();
			if (Hidden)
				for (int R = Branch + 1; R <= Branch + Tree->Added; ++R)
				{
					const auto Id = Source->GetRowId(Tree->At(R).Source);
					Check();
					if (S.Heights.contains(Id))
						Locations.At(Id) = R;
				}
		}
		else if (Restore || (!Reset && N && !S.Heights.empty()))
		{
			size_t Index = 0;
			for (const auto& Range : S.Selection)
				for (int R = Range.First.Row; R <= Range.Last.Row; ++R)
					Locations.Add(S.SelectedIds[Index++], R);
			for (const auto& [Id, H] : S.Heights)
				Locations.Add(Id, H.Row);
			if (S.CurrentId)
				Locations.Add(*S.CurrentId, S.Current.Row);
			if (S.AnchorId)
				Locations.Add(*S.AnchorId, S.Anchor.Row);
			if (!Refresh && S.TopId)
				Locations.Add(*S.TopId, S.Y.First - 1);
			if (Action == TTreeAction::CollapseAll)
				for (const int Start : { S.Current.Row, S.Y.First - 1 })
				{
					int R = Start;
					while (R >= 0 && (R = S.Tree->At(R).Parent) >= 0)
					{
						const auto Id = Source->GetRowId(S.Tree->At(R).Source);
						Check();
						Locations.Add(Id, R);
						Ancestors.emplace_back(Start, Id);
					}
				}
			SamePositions = Locations.Resolve(N,
				[&](int I)
				{
					const auto Id = NewId && I == N - 1 ? *NewId : Source->GetRowId(Tree ? Tree->At(I).Source : Map ? (*Map)[I] : I);
					Check();
					return Id;
				});
		}
		if (Refresh && !Tree && Filters.Active() && !S.Heights.empty())
		{
			// A missing display position alone does not distinguish a filtered
			// row from a deleted row. Resolve only these IDs in source order.
			for (const auto& [Id, H] : S.Heights)
			{
				if (!N || Locations.At(Id) < 0)
					HiddenHeights.Add(Id, -1);
			}
			HiddenHeights.Resolve(Count,
				[&](int Row)
				{
					const auto Id = Source->GetRowId(Row);
					Check();
					return Id;
				});
		}
	}
	catch (const TGridOrderSuperseded&)
	{
		return;
	}

	const auto Find = [&](std::optional<std::uint64_t> Id)
	{
		return Id ? Locations.At(*Id) : -1;
	};
	Detail::TGridAxis Y(N + 1, 1, 1, S.Y.DefaultSize);
	std::vector<TGridSelection> Selection;
	bool Changed = !Restore;
	bool ReplacementSelection = false;
	auto Current = S.Current, Anchor = S.Anchor;
	if (Restore)
	{
		const auto CollapsedParent = [&](int R)
		{
			if (Branch >= 0)
				return Branch;
			// A veto can leave some ancestors open. Use the nearest survivor.
			for (const auto& [Old, Id] : Ancestors)
				if (Old == R && Find(Id) >= 0)
					return Find(Id);
			return -1;
		};
		int Top = Refresh ? std::min(S.Y.First, N) - 1 : Find(S.TopId);
		if (Top < 0 && Collapsing)
			Top = CollapsedParent(S.Y.First - 1);
		Y.First = Top < 0 ? std::min(S.Y.First, N) : Top + 1;
		if (Top >= 0)
			Y.Inset = S.Y.Inset;
		Current.Row = Find(S.CurrentId);
		Anchor.Row = Find(S.AnchorId);
		if (SamePositions)
			Selection = S.Selection;
		else
		{
			std::size_t Index = 0;
			std::vector<int> Positions;
			for (const auto& Range : S.Selection)
			{
				Positions.clear();
				for (int R = Range.First.Row; R <= Range.Last.Row; ++R)
				{
					const auto Row = Locations.At(S.SelectedIds[Index++]);
					if (Row >= 0)
						Positions.push_back(Row);
					else
						Changed = true;
				}
				if (!std::ranges::is_sorted(Positions))
					std::sort(Positions.begin(), Positions.end());
				for (auto R : Positions)
				{
					if (!Selection.empty() && Selection.back().First.Col == Range.First.Col && Selection.back().Last.Col == Range.Last.Col &&
						Selection.back().Last.Row + 1 == R)
						Selection.back().Last.Row = R;
					else
						Selection.push_back({ { Range.First.Col, R }, { Range.Last.Col, R } });
				}
			}
		}
		if (Current.Row < 0 && S.Current.Row >= 0)
		{
			if (Collapsing)
			{
				Current.Row = CollapsedParent(S.Current.Row);
				if (!std::ranges::any_of(Selection,
						[&](auto R)
						{
							return Contains(R, Current);
						}))
					Selection.push_back(
						{ { S.RowSelect ? 0 : Current.Col, Current.Row }, { S.RowSelect ? S.X.Count - 1 : Current.Col, Current.Row } });
				Changed = true;
			}
			else if (!Selection.empty())
				Current = Selection.front().First;
			else
				Current.Row = std::min(S.Current.Row, N - 1);
		}
		if (Anchor.Row < 0)
			Anchor = Current;
		if (Current.Row >= 0 && Selection.empty() && !S.Selection.empty())
		{
			ReplacementSelection = true;
			Selection.push_back({ { S.RowSelect ? 0 : Current.Col, Current.Row }, { S.RowSelect ? S.X.Count - 1 : Current.Col, Current.Row } });
		}
	}
	if (Reset)
		S.Heights.clear();
	else
	{
		for (const auto& [Id, H] : S.Heights)
		{
			const int R = N ? Locations.At(Id) : -1;
			if (R >= 0)
				Y.SetSize(R + 1, H.Height, true);
		}
		for (auto I = S.Heights.begin(); I != S.Heights.end();)
		{
			auto& [Id, H] = *I;
			H.Row = N ? Locations.At(Id) : -1;
			if (H.Row < 0 && (Tree ? !Tree->Nodes.contains(Id) : Refresh && (!Filters.Active() || HiddenHeights.At(Id) < 0)))
				I = S.Heights.erase(I);
			else
				++I;
		}
	}
	if (RequestedTop)
	{
		Y.First = N ? std::min(*RequestedTop, N - 1) + 1 : 1;
		Y.Inset = 0;
	}
	const bool Reposition = RequestedTop && (S.Y.First != Y.First || S.Y.Inset != Y.Inset);
	const bool Layout = !Refresh || N != S.Y.Count - 1 || Y.Overrides() != S.Y.Overrides() || bool(S.Tree) != bool(Tree) ||
		(IdentityChanged && (!S.Wrapped.empty() || S.MeasureRow.GetBindingKind() != TEventBindingKind::Empty));
	const bool FooterChanged = Refresh &&
		!std::ranges::equal(S.Footer, Footer,
			[](const auto& A, const auto& B)
			{
				return A.Compare(B) == 0;
			});
	TState::TPreviousView Previous{ S.Y.First - 1, S.NewId ? S.Y.Count - 2 : -1, S.Tree && S.TreeLines ? S.Y.Position(GridScale(GetHandle())) : 0,
		S.Current, std::move(S.Tree), {} };
	++S.HeightRevision;
	S.Tree = std::move(Tree);
	S.Filters = std::move(Filters);
	if (Source != S.Source)
		S.Prefix.clear();
	S.Source = std::move(Source);
	if (S.Source != S.Stored)
		S.Stored.reset();
	S.SourceCount = Count;
	S.NewId = NewId;
	S.Footer = std::move(Footer);
	S.Base = std::move(Base);
	S.Map = std::move(Map);
	S.Keys = std::move(Keys);
	if (!S.Keys.empty())
		S.ManualIndicator.reset();
	if (Layout)
		S.Y = std::move(Y);
	else if (Reposition)
	{
		S.Y.First = Y.First;
		S.Y.Inset = Y.Inset;
	}
	if (Restore)
	{
		S.Current = Current;
		S.Anchor = Anchor;
		Changed |= S.Selection != Selection;
		Previous.Selection = std::exchange(S.Selection, std::move(Selection));
	}
	else
		S.ResetSelection();
	if (!Refresh || IdentityChanged)
		++S.Revision;
	if (Changed)
		++S.SelectionRevision;
	const auto Stamp = S.Revision, Published = S.HeightRevision, Selected = S.SelectionRevision;
	const auto Origin = S.ScrollOrigin();
	// Retain the identity snapshot when every tracked row was verified in place.
	// A cell-state or span callback may still require moving the current cell.
	if (!Restore || !SamePositions || S.CellState.GetBindingKind() != TEventBindingKind::Empty ||
		S.CellSpan.GetBindingKind() != TEventBindingKind::Empty)
		RememberSelection();
	if (!Self || S.Revision != Stamp)
		return;
	if (Refresh)
	{
		if (FooterChanged && GetHandle())
		{
			RECT R{};
			GetClientRect(GetHandle(), &R);
			R.top = DataArea().bottom;
			InvalidateRect(GetHandle(), &R, FALSE);
		}
		ReplacementSelection |= S.SelectionRevision != Selected;
		if (S.HeightRevision == Published && !Layout && !Reposition && !IdentityChanged && !S.Tree && !ReplacementSelection &&
			S.Current == Previous.Current)
		{
			if (!GetHandle())
				RememberTop();
			return;
		}
		if (IdentityChanged && (!EndRowInteraction() || S.Revision != Stamp))
			return;
		const auto Before = std::move(S.Viewport);
		if (Layout || Reposition)
			UpdateLayout(false);
		if (!Self || S.Revision != Stamp)
			return;
		if (S.HeightRevision == Published)
			RememberTop();
		if (!Self || S.Revision != Stamp)
			return;
		if (S.HeightRevision != Published)
		{
			// A size callback during measurement, bar publication or the ID snapshot
			// invalidates the layout, not the rows. Clamp the original request again
			// against the new dimensions and repaint the complete view.
			S.X.First = Origin.Col;
			S.X.Inset = Origin.Left;
			S.Y.First = Origin.Row;
			S.Y.Inset = Origin.Top;
			if (GetHandle())
				UpdateLayout();
			else
				RememberTop();
			if (!Self || S.Revision != Stamp)
				return;
		}
		else if (GetHandle())
			Previous.InvalidateChanges(*this, Before, ReplacementSelection);
		if (IdentityChanged && IsApplicationReady())
			PublishAccessibilityChanges(std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
		return;
	}
	PublishStructure();
	for (const auto& Node : Events.Completed)
	{
		if (!Self || S.Revision != Revision + 1)
			break;
		Events.After.Invoke(Node);
	}
}

void TDataGrid::Sort(int Col, TListSortIndicator Direction, bool Add)
{
	CheckMutable();
	std::vector<TDataGridSortKey> Keys;
	if (Add)
		Keys = Data_->Keys;
	const auto Found = std::ranges::find(Keys, Col, &TDataGridSortKey::Column);
	if (Found == Keys.end())
		Keys.push_back({ Col, Direction });
	else
		Found->Direction = Direction;
	SetSortKeys(Keys);
}

void TDataGrid::SetSortKeys(std::span<const TDataGridSortKey> Keys)
{
	CheckMutable();
	auto& S = *Data_;
	std::vector<bool> Used(S.X.Count);
	for (auto K : Keys)
	{
		S.X.Check(K.Column);
		if (Used[K.Column] || (K.Direction != TListSortIndicator::Ascending && K.Direction != TListSortIndicator::Descending))
			throw std::invalid_argument("Invalid or repeated grid sort key.");
		Used[K.Column] = true;
	}
	if (std::ranges::equal(Keys, S.Keys))
		return;
	ApplyRows(S.Source, S.SourceCount, S.Base, { Keys.begin(), Keys.end() }, S.Filters, false);
}

void TDataGrid::ClearSort()
{
	SetSortKeys({});
}

std::span<const TDataGridSortKey> TDataGrid::GetSortKeys() const
{
	GetContext().CheckThread();
	return Data_->Keys;
}

void TDataGrid::SetSortIndicator(int Col, TListSortIndicator Indicator)
{
	CheckMutable();
	auto& S = *Data_;
	S.X.Check(Col);
	if (!S.Keys.empty())
		throw std::logic_error("Clear sorting before setting a manual indicator.");
	if (Indicator == TListSortIndicator::None)
		S.ManualIndicator.reset();
	else
		S.ManualIndicator = TDataGridSortKey{ Col, Indicator };
	Invalidate();
	if (IsApplicationReady())
		PublishAccessibilityChanges(std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
}

TListSortIndicator TDataGrid::GetSortIndicator(int Col) const
{
	GetContext().CheckThread();
	Data_->X.Check(Col);
	if (Data_->ManualIndicator && Data_->ManualIndicator->Column == Col)
		return Data_->ManualIndicator->Direction;
	const auto Found = std::ranges::find(Data_->Keys, Col, &TDataGridSortKey::Column);
	return Found == Data_->Keys.end() ? TListSortIndicator::None : Found->Direction;
}

void TDataGrid::HeaderClick(int Col, bool Shift, bool Control)
{
	const TComponentRef<TDataGrid> Self(*this);
	const auto Revision = Data_->ColumnRevision;
	bool Handled = false;
	if (Data_->ColumnClick.GetBindingKind() != TEventBindingKind::Empty)
		Data_->ColumnClick.Invoke(Col, Handled);
	if (Handled || !Self || Data_->ColumnRevision != Revision)
		return;
	const auto Old = Data_->Keys;
	if (Control)
		ClearSort();
	else
	{
		const bool Reverse =
			(Shift || (!Data_->Keys.empty() && Data_->Keys.front().Column == Col)) && GetSortIndicator(Col) == TListSortIndicator::Ascending;
		Sort(Col, Reverse ? TListSortIndicator::Descending : TListSortIndicator::Ascending, Shift);
	}
	if (Self && IsApplicationReady() && Old != Data_->Keys)
		Data_->SortChange.Invoke();
}

TEvent<>& TDataGrid::GetOnFilterChange()
{
	return Data_->FilterChange;
}

TEvent<>& TDataGrid::GetOnSortChange()
{
	return Data_->SortChange;
}

TEvent<TDataGridSortCompare&>& TDataGrid::GetOnSortCompare()
{
	return Data_->SortCompare;
}

void TDataGrid::ApplyFilters(TFilters Filters)
{
	auto& S = *Data_;
	ApplyRows(S.Source, S.SourceCount, S.Base, S.Keys, std::move(Filters), false);
}

void TDataGrid::SetRowFilter(TDataGridRowFilter Predicate)
{
	CheckMutable();
	auto F = Data_->Filters;
	if (!Predicate && !F.Predicate)
		return;
	F.Predicate = Predicate ? std::make_shared<const TDataGridRowFilter>(std::move(Predicate)) : nullptr;
	ApplyFilters(std::move(F));
}

void TDataGrid::ClearFilters()
{
	CheckMutable();
	if (Data_->Filters.Active())
		ApplyFilters({});
}

bool TDataGrid::HasColumnFilter(int Col) const
{
	GetContext().CheckThread();
	Data_->X.Check(Col);
	return Data_->Filters.Find(Col) != nullptr;
}

void TDataGrid::ClearColumnFilter(int Col)
{
	CheckMutable();
	if (!HasColumnFilter(Col))
		return;
	auto F = Data_->Filters;
	std::erase_if(F.Columns,
		[&](const auto& K)
		{
			return K.Column == Col;
		});
	ApplyFilters(std::move(F));
}

void TDataGrid::SetColumnFilter(int Col, std::span<const TDataGridValue> Values, bool Exclude)
{
	CheckMutable();
	auto& S = *Data_;
	S.X.Check(Col);
	if (Exclude && Values.empty())
	{
		ClearColumnFilter(Col);
		return;
	}
	const auto& C = S.Column(Col);
	for (const auto& V : Values)
		if (!V.IsEmpty() && V.GetKind() != C.Kind)
			throw std::invalid_argument("Filter value does not match the column kind.");
	auto F = S.Filters;
	F.Replace({ Col, C.Field < 0 ? S.Visible[Col] : C.Field, C.Kind, Exclude, std::make_shared<const TFilterValues>(Values.begin(), Values.end()) });
	ApplyFilters(std::move(F));
}

std::optional<TDataGridFilterCondition> TDataGrid::GetColumnCondition(int Col) const
{
	GetContext().CheckThread();
	Data_->X.Check(Col);
	const auto* F = Data_->Filters.Find(Col);
	return F ? F->Condition : std::nullopt;
}

void TDataGrid::SetColumnCondition(int Col, const TDataGridFilterCondition& Condition)
{
	CheckMutable();
	auto& S = *Data_;
	S.X.Check(Col);
	const auto& C = S.Column(Col);
	ValidateCondition(C.Kind, Condition);
	auto F = S.Filters;
	F.Replace({ Col, C.Field < 0 ? S.Visible[Col] : C.Field, C.Kind, false, {}, Condition });
	ApplyFilters(std::move(F));
}

bool TDataGrid::FindCell(std::wstring_view Text, TDataGridFindOptions Options)
{
	CheckMutable();
	auto& S = *Data_;
	if (Options.Column)
		S.X.Check(*Options.Column);
	const int Width = Options.Column ? 1 : S.X.Count;
	const auto Total = static_cast<std::int64_t>(GetRowCount()) * Width;
	if (!Total)
		return false;
	const auto Self = TComponentRef<TDataGrid>(*this);
	const auto Revision = S.Revision;
	auto Index =
		S.Current.Row < 0 ? (Options.Previous ? 0LL : -1LL) : static_cast<std::int64_t>(S.Current.Row) * Width + (Options.Column ? 0 : S.Current.Col);
	// In a single-column search, include the current row if that cell is still ahead.
	if (S.Current.Row >= 0 && Options.Column && (Options.Previous ? *Options.Column < S.Current.Col : *Options.Column > S.Current.Col))
		Index += Options.Previous ? 1 : -1;
	TGridFormatter Formatter;
	TDataGridValue Value;
	for (auto Remaining = Total; Remaining; --Remaining)
	{
		Index += Options.Previous ? -1 : 1;
		if (Index == Total)
			Index = 0;
		else if (Index < 0)
			Index = Total - 1;
		const TGridCoord P{ Options.Column.value_or(static_cast<int>(Index % Width)), static_cast<int>(Index / Width) };
		if (Origin(P) != P || !Selectable(P))
			continue;
		ReadValue(P, Value);
		if (!Self || Revision != S.Revision)
			return false;
		if (MatchesGridText(Formatter.Display(S.Column(P.Col), Value), Text, Options.WholeCell, Options.MatchCase))
		{
			SelectCell(P);
			return true;
		}
	}
	return false;
}
