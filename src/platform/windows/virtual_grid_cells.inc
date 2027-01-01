TEvent<TDataGridCellSpan&>& TDataGrid::GetOnCellSpan()
{
	return Data_->CellSpan;
}

TEvent<TDataGridCellState&>& TDataGrid::GetOnCellState()
{
	return Data_->CellState;
}

TEvent<TDataGridCellStyle&>& TDataGrid::GetOnCellStyle()
{
	return Data_->CellStyle;
}

TEvent<TDataGridDrawCell&>& TDataGrid::GetOnDrawCell()
{
	return Data_->DrawCell;
}

TDataGridEditCell TDataGrid::Address(TGridCoord P) const
{
	return { P, GetSourceRow(P.Row), Data_->Fields.at(P.Col).first, GetRowId(P.Row) };
}

TDataGridCellSpan TDataGrid::GetCellSpan(TGridCoord P) const
{
	GetContext().CheckThread();
	auto& S = *Data_;
	S.X.Check(P.Col);
	TDataGridCellSpan Span{ Address(P), P };
	if (IsNewRow(P.Row) || S.CellSpan.GetBindingKind() == TEventBindingKind::Empty || !IsApplicationReady())
		return Span;
	const auto Frozen = S.X.Fixed;
	const int ColumnLimit = S.X.Count;
	const int Last = GetRowCount() - int(S.NewId.has_value());
	S.CellSpan.Invoke(Span);
	const auto A = Span.Origin;
	if (A.Col < 0 || A.Row < 0 || A.Col > P.Col || A.Row > P.Row || Span.ColumnSpan <= P.Col - A.Col || Span.RowSpan <= P.Row - A.Row ||
		Span.ColumnSpan > (A.Col < Frozen ? Frozen : ColumnLimit) - A.Col || Span.RowSpan > Last - A.Row)
		throw std::invalid_argument("A grid span must contain the requested cell and stay within its pane.");
	return Span;
}

TGridCoord TDataGrid::Origin(TGridCoord P) const
{
	return P.Row < 0 || Data_->CellSpan.GetBindingKind() == TEventBindingKind::Empty ? P : GetCellSpan(P).Origin;
}

TDataGridCellState TDataGrid::GetCellState(TGridCoord P) const
{
	GetContext().CheckThread();
	return Data_->StateOf(Address(Origin(P)));
}

bool TDataGrid::Selectable(TGridCoord P) const
{
	const auto& S = *Data_;
	if (S.CellState.GetBindingKind() != TEventBindingKind::Empty)
		return Data_->StateOf(Address(P)).CanSelect();
	const auto& C = S.Column(P.Col);
	return C.Enabled && C.Selectable && !C.Empty;
}

TGridCoord TDataGrid::TState::EntryAddress(TGridCoord Cell) const
{
	if (EntryColumn > Cell.Col && EntryColumn < X.Count && CellSpan.GetBindingKind() != TEventBindingKind::Empty &&
		Owner.Get()->Origin({ EntryColumn, Cell.Row }) == Cell)
		return { EntryColumn, Cell.Row };
	return Cell;
}

bool TDataGrid::TState::StepRow(TGridCoord& Target, int Direction) const
{
	const auto& Grid = *Owner.Get();
	int Column = Current.Col;
	int Row = Current.Row + Direction;
	if (CellSpan.GetBindingKind() != TEventBindingKind::Empty)
	{
		const auto Span = Grid.GetCellSpan(Current);
		if (EntryColumn >= Current.Col && EntryColumn < Current.Col + Span.ColumnSpan)
			Column = EntryColumn;
		if (Direction > 0)
			Row = Current.Row + Span.RowSpan;
	}
	Target = { Column, Row };
	if (!Grid.StepCell(Target, 0, Direction, true))
		return false;
	Target.Col = Column;
	return true;
}

bool TDataGrid::StepCell(TGridCoord& P, int DX, int DY, bool Include) const
{
	const auto& S = *Data_;
	auto Q = P;
	if (!Include)
	{
		Q.Col += DX;
		Q.Row += DY;
	}
	while (Q.Col >= 0 && Q.Col < S.X.Count && Q.Row >= 0 && Q.Row < S.Y.Count - 1)
	{
		const auto Cell = Origin(Q);
		if ((Include || Cell != P) && Selectable(Cell))
		{
			P = Cell;
			return true;
		}
		if (DY && S.CellState.GetBindingKind() == TEventBindingKind::Empty && S.CellSpan.GetBindingKind() == TEventBindingKind::Empty)
			return false;
		Q.Col += DX;
		Q.Row += DY;
	}
	return false;
}

void TDataGrid::ResolveCurrent()
{
	auto& S = *Data_;
	if (!S.X.Count || S.Y.Count <= 1)
		return;
	auto P = S.Current.Row < 0 || S.Current.Col < 0 ? TGridCoord{} : Origin(S.Current);
	if (P == S.Current && Selectable(P))
		return;
	auto Q = P;
	if (!StepCell(Q, 1, 0, true) && !StepCell(Q, -1, 0) && !StepCell(Q, 0, 1) && !StepCell(Q, 0, -1))
		Q = { -1, -1 };
	S.EntryColumn = Q.Col;
	S.Anchor = S.Current = Q;
	S.Selection.clear();
	if (Q.Col >= 0)
		S.Selection.push_back({ { S.RowSelect ? 0 : Q.Col, Q.Row }, { S.RowSelect ? S.X.Count - 1 : Q.Col, Q.Row } });
	++S.SelectionRevision;
}

// A partially scrolled span starts at the first exposed member. Resolve it
// directly from axis prefixes, including any measured row heights.
RECT TDataGrid::SpanRect(const TDataGridCellSpan& Span) const
{
	const auto& S = *Data_;
	const auto Dpi = GridScale(GetHandle());
	const auto A = Span.Origin;
	const int Col = A.Col < S.X.Fixed ? A.Col : std::max(A.Col, S.X.First);
	const int Row = std::max(A.Row + 1, S.Y.First);
	const int EndCol = A.Col + Span.ColumnSpan, EndRow = A.Row + Span.RowSpan + 1;
	if (Col >= EndCol || Row >= EndRow)
		return {};
	if (S.SmoothScroll != TDataGridScrollMode::None)
	{
		// Retain the origin of a partly hidden span so its text moves with the cells.
		const auto X = [&](int C)
		{
			const auto Edge = S.Reserved(Dpi).Width + S.X.Prefix(C, Dpi) - (A.Col < S.X.Fixed ? 0 : S.X.Position(Dpi));
			return static_cast<LONG>(std::clamp<std::int64_t>(Edge, INT_MIN, INT_MAX));
		};
		const auto Y = [&](int R)
		{
			return static_cast<LONG>(std::clamp<std::int64_t>(S.Y.Prefix(R, Dpi) - S.Y.Position(Dpi), INT_MIN, INT_MAX));
		};
		return { X(S.UsesPixels(true) ? A.Col : Col), Y(S.UsesPixels(false) ? A.Row + 1 : Row), X(EndCol), Y(EndRow) };
	}
	const int X = S.X.Offset(Col, Dpi), Y = S.Y.Offset(Row, Dpi);
	const auto Left = static_cast<LONG>(std::min<std::int64_t>(INT_MAX, static_cast<std::int64_t>(X) + S.Reserved(Dpi).Width));
	return { Left, Y, static_cast<LONG>(std::min<std::int64_t>(INT_MAX, Left + S.X.Prefix(EndCol, Dpi) - S.X.Prefix(Col, Dpi))),
		static_cast<LONG>(std::min<std::int64_t>(INT_MAX, Y + S.Y.Prefix(EndRow, Dpi) - S.Y.Prefix(Row, Dpi))) };
}
