TDataGridClipboardCopy TDataGrid::GetClipboardCopy() const
{
	GetContext().CheckThread();
	return Data_->ClipboardCopy;
}

void TDataGrid::SetClipboardCopy(TDataGridClipboardCopy Value)
{
	CheckMutable();
	if (Value < TDataGridClipboardCopy::None || Value > TDataGridClipboardCopy::CellsWithHeadings)
		throw std::invalid_argument("Invalid grid clipboard copy mode.");
	Data_->ClipboardCopy = Value;
}

void TDataGrid::SelectAll()
{
	auto& S = *Data_;
	const int Count = GetRowCount() - int(S.NewId.has_value());
	if (!Count || !S.X.Count)
		return;
	std::vector<TGridSelection> Ranges;
	// Uniform rows need only a single range. A row with no selectable cell
	// cannot be a member of a row selection.
	if (S.RowSelect && (S.CellState.GetBindingKind() != TEventBindingKind::Empty || S.CellSpan.GetBindingKind() != TEventBindingKind::Empty))
	{
		for (int Row = 0; Row < Count; ++Row)
		{
			if (RowTarget(Row).Row < 0)
				continue;
			if (!Ranges.empty() && Ranges.back().Last.Row + 1 == Row)
				Ranges.back().Last.Row = Row;
			else
				Ranges.push_back({ { 0, Row }, { S.X.Count - 1, Row } });
		}
	}
	else if (!S.RowSelect || RowTarget(0).Row >= 0)
		Ranges.push_back({ { 0, 0 }, { S.X.Count - 1, Count - 1 } });
	if (S.Selection == Ranges)
		return;
	S.Selection = std::move(Ranges);
	++S.SelectionRevision;
	FinishSelection(true, false, true, TReveal::None);
}

void TDataGrid::CopySelection() const
{
	const auto& S = *Data_;
	const auto Mode = S.ClipboardCopy;
	if (S.Selection.empty() || Mode == TDataGridClipboardCopy::None)
		return;
	const auto Self = S.Owner;
	const auto Version = S.Revision, ColumnVersion = S.ColumnRevision, Selection = S.SelectionRevision;
	const int Count = GetRowCount() - int(S.NewId.has_value());
	int Left = S.X.Count, Right = -1;
	std::vector<std::pair<int, int>> Runs;
	for (const auto& Range : S.Selection)
	{
		if (Range.First.Row >= Count)
			continue;
		Left = std::min(Left, Range.First.Col);
		Right = std::max(Right, Range.Last.Col);
		Runs.emplace_back(Range.First.Row, std::min(Count - 1, Range.Last.Row));
	}
	if (Runs.empty())
		return;
	std::ranges::sort(Runs);
	std::wstring Text;
	const auto Append = [&](std::wstring Value)
	{
		std::ranges::replace(Value, L'\t', L' ');
		Text += Value;
	};
	bool First = true;
	if (Mode == TDataGridClipboardCopy::CellsWithHeadings)
	{
		for (int Col = Left; Col <= Right; ++Col)
		{
			if (Col != Left)
				Text += L'\t';
			Append(S.Column(Col).Caption);
		}
		First = false;
	}
	// Copy each selected display row once. Disjoint cell ranges keep their
	// horizontal positions, with empty fields for the holes between them.
	int Next = 0;
	for (const auto& [Start, End] : Runs)
	{
		Next = std::max(Next, Start);
		for (; Next <= End; ++Next)
		{
			if (!First)
				Text += L"\r\n";
			First = false;
			for (int Col = Left; Col <= Right; ++Col)
			{
				if (Col != Left)
					Text += L'\t';
				const TGridCoord Cell{ Col, Next };
				if (Origin(Cell) == Cell && (S.RowSelect || IsSelected(Cell)))
					Append(GetDisplayText(Cell));
				if (!Self || Version != S.Revision || ColumnVersion != S.ColumnRevision || Selection != S.SelectionRevision)
					return;
			}
		}
	}
	TApplication(GetContext()).GetClipboard().SetText(Text);
}

int TDataGrid::GetSearchColumn() const
{
	GetContext().CheckThread();
	return Data_->SearchColumn;
}

void TDataGrid::SetSearchColumn(int Column)
{
	CheckMutable();
	if (Column < -1)
		throw std::invalid_argument("Invalid search column.");
	if (std::exchange(Data_->SearchColumn, Column) != Column)
		Data_->Prefix.clear();
}

bool TDataGrid::TypeToFind(wchar_t Key)
{
	auto& S = *Data_;
	const int Count = GetRowCount() - int(S.NewId.has_value());
	const int Col = S.SearchFieldColumn();
	if (!Count || Col >= S.X.Count || GetEditor())
		return false;

	// Use the message timestamp so queued input keeps its original spacing.
	const auto Now = static_cast<DWORD>(GetMessageTime());
	if (Now - S.SearchTick > 1000)
		S.Prefix.clear();
	S.SearchTick = Now;
	const bool Cycle = S.Prefix.size() == 1 && CompareStringOrdinal(S.Prefix.data(), 1, &Key, 1, TRUE) == CSTR_EQUAL;
	const bool Next = S.Prefix.empty() || Cycle;
	if (!Cycle)
		S.Prefix.push_back(Key);

	const auto Self = TComponentRef<TDataGrid>(*this);
	const auto Revision = S.Revision;
	const auto Prefix = S.Prefix;
	TGridFormatter Formatter;
	TDataGridValue Value;
	int Row = S.Current.Row;
	if (Row < 0 || Row >= Count)
		Row = 0;
	else if (Next)
		Row = (Row + 1) % Count;
	for (int I = 0; I < Count; ++I, Row = (Row + 1) % Count)
	{
		const auto P = Origin({ Col, Row });
		const bool Empty = S.CellState.GetBindingKind() != TEventBindingKind::Empty ? GetCellState(P).Empty : S.Column(P.Col).Empty;
		if (!Self || Revision != S.Revision)
			return true;
		if (Empty)
			continue;
		ReadValue(P, Value);
		if (!Self || Revision != S.Revision || Prefix != S.Prefix)
			return true;
		const auto Text = Formatter.Display(S.Column(P.Col), Value);
		const int Length = static_cast<int>(Prefix.size());
		if (Text.size() < Prefix.size() || CompareStringOrdinal(Text.data(), Length, Prefix.data(), Length, TRUE) != CSTR_EQUAL)
			continue;
		const auto Target = S.RowSelect ? RowTarget(Row) : P;
		if (Target.Row < 0 || !Selectable(Target))
			continue;
		Choose(Target, false, false, false, true);
		return true;
	}
	return true;
}

TEvent<const TDataGridEditCell&>& TDataGrid::GetOnRowActivate()
{
	return Data_->RowActivate;
}

bool TDataGrid::EditOrActivate()
{
	auto& S = *Data_;
	const auto P = S.Current;
	if (P.Row < 0)
		return false;
	const auto Self = S.Owner;
	const auto Revision = S.Revision;
	const bool Editable = CanEdit(P);
	if (!Self || Revision != S.Revision || P != S.Current)
		return false;
	if (Editable)
		return StartEdit(true);
	if (IsNewRow(P.Row) || S.RowActivate.GetBindingKind() == TEventBindingKind::Empty || !Selectable(P))
		return false;
	S.RowActivate.Invoke(Address(P));
	return true;
}

TGridCoord TDataGrid::RowTarget(int Row) const
{
	GetSourceRow(Row);
	const auto& S = *Data_;
	TGridCoord P{ std::max(0, S.Current.Col), Row };
	if ((StepCell(P, 1, 0, true) || StepCell(P, -1, 0)) && P.Row == Row)
		return P;
	return { -1, -1 };
}

std::vector<int> TDataGrid::GetSelectedRows() const
{
	if (!GetRowSelect())
		throw std::logic_error("Row selection requires RowSelect.");
	std::vector<int> Indices;
	for (const auto& Range : Data_->Selection)
		for (int Row = Range.First.Row; Row <= Range.Last.Row; ++Row)
			Indices.push_back(Row);
	if (!std::ranges::is_sorted(Indices))
		std::ranges::sort(Indices);
	return Indices;
}

std::vector<std::uint64_t> TDataGrid::GetSelectedRowIds() const
{
	const auto Indices = GetSelectedRows();
	std::vector<std::uint64_t> Ids;
	Ids.reserve(Indices.size());
	for (int Row : Indices)
		Ids.push_back(GetRowId(Row));
	return Ids;
}

void TDataGrid::SetSelectedRows(std::span<const int> Indices)
{
	CheckMutable();
	auto& S = *Data_;
	if (!S.RowSelect)
		throw std::logic_error("Row selection requires RowSelect.");
	std::vector<int> Ordered;
	if (!std::ranges::is_sorted(Indices))
	{
		Ordered.assign(Indices.begin(), Indices.end());
		std::ranges::sort(Ordered);
		Indices = Ordered;
	}
	if ((!S.MultiSelect && Indices.size() > 1) || std::adjacent_find(Indices.begin(), Indices.end()) != Indices.end())
		throw std::invalid_argument("Invalid grid row selection.");
	std::vector<TGridSelection> Ranges;
	for (int Row : Indices)
	{
		if (RowTarget(Row).Row < 0)
			throw std::invalid_argument("The grid row is not selectable.");
		if (!Ranges.empty() && Ranges.back().Last.Row + 1 == Row)
			Ranges.back().Last.Row = Row;
		else
			Ranges.push_back({ { 0, Row }, { S.X.Count - 1, Row } });
	}
	if (S.Selection == Ranges)
		return;
	S.Selection = std::move(Ranges);
	++S.SelectionRevision;
	FinishSelection(true, false, false, TReveal::None);
}

int TDataGrid::GetFocusedRow() const
{
	return GetCurrentCell().Row;
}

void TDataGrid::SetFocusedRow(int Row)
{
	FocusRow(Row, TReveal::Selection);
}

void TDataGrid::FocusRow(int Row, TReveal Reveal)
{
	CheckMutable();
	auto& S = *Data_;
	if (!S.RowSelect)
		throw std::logic_error("Row focus requires RowSelect.");
	if (Row == S.Current.Row)
		return;
	const auto P = Row == -1 ? TGridCoord{ -1, -1 } : RowTarget(Row);
	if (P.Row != Row)
		throw std::invalid_argument("The grid row cannot receive focus.");
	const auto Self = TComponentRef<TDataGrid>(*this);
	const auto Revision = S.Revision;
	if (GetEditor() && (!CommitEdit() || !Self || Revision != S.Revision))
		return;
	S.Current = S.Anchor = P;
	S.EntryColumn = P.Col;
	FinishSelection(false, true, false, Reveal);
}
