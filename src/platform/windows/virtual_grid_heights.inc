namespace
{
	constexpr UINT WrapFlags = DT_WORDBREAK | DT_NOPREFIX | DT_EDITCONTROL;
}

bool TDataGrid::GetAllowRowResize() const
{
	GetContext().CheckThread();
	return Data_->AllowRowResize;
}

void TDataGrid::SetAllowRowResize(bool Allow)
{
	CheckMutable();
	Data_->AllowRowResize = Allow;
	if (!Allow && Data_->Drag == TState::TDrag::RowResize)
	{
		CancelInteraction();
		if (GetHandle() && GetCapture() == GetHandle())
			ReleaseCapture();
	}
}

TEvent<TDataGridMeasureRow&>& TDataGrid::GetOnMeasureRow()
{
	return Data_->MeasureRow;
}

void TDataGrid::RefreshRowHeights()
{
	CheckMutable();
	Data_->ResetMeasurements();
	UpdateLayout();
}

int TDataGrid::GetRowHeight(int Row) const
{
	GetSourceRow(Row);
	const auto& Axis = Data_->Y;
	if (!GetHandle())
		return Axis.Size(Row + 1);
	if (!MeasureRows(Row + 1, 1, 1))
		throw std::logic_error("Grid changed while measuring the row.");
	if (Axis.Overrides().contains(Row + 1))
		return Axis.Size(Row + 1);
	const auto Dpi = GridScale(GetHandle());
	const auto Result = MulDiv(Axis.Pixels(Row + 1, Dpi), 96, Dpi);
	RECT R{};
	GetClientRect(GetHandle(), &R);
	Data_->Y.TrimMeasurements(std::max<LONG>(1, R.bottom));
	return Result;
}

void TDataGrid::SetRowHeight(int Row, int Height)
{
	CheckMutable();
	if (Height < 1)
		throw std::invalid_argument("Row height must be positive.");
	const auto Id = GetRowId(Row);
	auto& S = *Data_;
	S.Heights[Id] = { Row, Height };
	++S.HeightRevision;
	S.Y.SetSize(Row + 1, Height, true);
	RowHeightChanged(Row);
}

void TDataGrid::ResetRowHeight(int Row)
{
	CheckMutable();
	const auto Id = GetRowId(Row);
	auto& S = *Data_;
	S.Heights.erase(Id);
	++S.HeightRevision;
	S.Y.SetSize(Row + 1, S.Y.DefaultSize);
	RowHeightChanged(Row);
}

void TDataGrid::UpdateCellValue(TGridCoord Cell)
{
	UpdateCellValues({ &Cell, 1 });
}

void TDataGrid::UpdateCellValues(std::span<const TGridCoord> Cells)
{
	CheckMutable();
	if (Cells.empty())
		return;
	auto& S = *Data_;
	std::vector<int> Fields;
	for (auto Cell : Cells)
	{
		S.X.Check(Cell.Col);
		GetSourceRow(Cell.Row);
		if (!S.Footer.empty())
			Fields.push_back(S.Fields[Cell.Col].first);
	}
	const TComponentRef<TDataGrid> Self(*this);
	const auto Revision = S.Revision;
	if (!Fields.empty())
	{
		std::sort(Fields.begin(), Fields.end());
		RefreshFooter(Fields);
		if (!Self || Revision != S.Revision)
			return;
	}
	std::optional<std::unordered_set<int>> Measured;
	const auto MeasureOnce = [&](int Row)
	{
		if (Cells.size() == 1)
			return true;
		if (!Measured)
			Measured.emplace();
		return Measured->insert(Row).second;
	};
	for (auto Cell : Cells)
	{
		const int I = Cell.Row + 1;
		const auto W = GetHandle();
		bool Resized = false;
		if (W && S.Y.HasHeight(I) && !S.Y.Overrides().contains(I) && MeasureOnce(I))
		{
			const auto Dpi = GridScale(W);
			const int Old = S.Y.Pixels(I, Dpi);
			++S.HeightRevision;
			S.Y.SetSize(I, S.Y.DefaultSize);
			// Offscreen rows stay unmeasured until the next visit.
			auto Client = DataArea();
			const int Top = S.Y.Offset(I, Dpi);
			if (I >= S.Y.First && Top < Client.bottom && !MeasureRows(I, 1, 1))
				return;
			Resized = Old != S.Y.Pixels(I, Dpi);
		}
		if (Resized)
			RowHeightChanged(Cell.Row);
		else
			InvalidateCell(Cell);
		if (!Self || Revision != S.Revision)
			return;
	}
	if (IsApplicationReady())
		PublishAccessibilityChanges(std::array{ TAccessibleChange{} });
}

void TDataGrid::RowHeightChanged(int Row)
{
	const auto W = GetHandle();
	if (!W)
		return;
	auto& S = *Data_;
	const auto Dpi = GridScale(W);
	auto R = DataArea();
	R.left = 0;
	if (S.SmoothScroll != TDataGridScrollMode::None)
	{
		UpdateLayout();
		return;
	}
	const int Top = S.Y.Offset(Row + 1, Dpi);
	const bool InViewport = Top >= 0 && Top < R.bottom;
	if (InViewport && !MeasureRows(Row + 1, 1, R.bottom - Top))
		return;
	if (Detail::GridScrollLimits(W, S.X, S.Y, Dpi, S.Reserved(Dpi)) != S.LastOrigin)
	{
		UpdateLayout();
		return;
	}
	if (InViewport)
	{
		R.top = Top;
		RememberTop();
		PositionEditor();
		TrackHot(S.Pointer);
		InvalidateRect(W, &R, FALSE);
	}
}

bool TDataGrid::MeasureRows(int First, int Step, int Extent) const
{
	auto& S = *Data_;
	if (S.Measuring || !S.Source || First < 1 || First >= S.Y.Count || !Detail::TNativeFontAccess::HasView(*this))
		return true;
	const bool Event = IsApplicationReady() && S.MeasureRow.GetBindingKind() != TEventBindingKind::Empty;
	if (!Event && S.Wrapped.empty())
		return true;
	const auto W = GetHandle();
	const auto Dpi = GridScale(W);
	while (First > 0 && First < S.Y.Count && Extent > 0 && S.Y.HasHeight(First))
	{
		Extent -= S.Y.Pixels(First, Dpi);
		First += Step;
	}
	if (Extent <= 0 || First <= 0 || First >= S.Y.Count)
		return true;

	struct TMeasure
	{
		TComponentRef<TDataGrid> Owner;
		HWND Window;
		HDC Dc;

		~TMeasure()
		{
			if (Owner)
				Owner.Get()->Data_->Measuring = false;
			if (Dc)
				ReleaseDC(Window, Dc);
		}
	} Lease{ S.Owner, W, GetDC(W) };

	if (!Lease.Dc)
		throw std::system_error(GetLastError(), std::system_category(), "Row measurement DC");
	S.Measuring = true;
	auto SelectedFont = Detail::TNativeFontAccess::Select(*this, Lease.Dc);
	const auto Revision = S.HeightRevision;
	const auto Current = [&]
	{
		return Lease.Owner && Revision == S.HeightRevision && W == GetHandle();
	};
	const int Inset = MulDiv(6, Dpi, 96), Border = GetSystemMetricsForDpi(SM_CYEDGE, Dpi);
	TGridFormatter Format;
	TDataGridValue V;
	for (int I = First; I > 0 && I < S.Y.Count && Extent > 0; I += Step)
	{
		int Height = S.Y.Pixels(I, Dpi);
		if (!S.Y.HasHeight(I))
		{
			const int Row = I - 1;
			for (int Col : S.Wrapped)
			{
				const int Left = S.ImageInset(Col) + (S.Tree && S.TreeColumn == Col ? S.TreeLayout(Dpi).Leading(GetLevel(Row)) : Inset);
				const TGridCoord Cell{ Col, Row };
				if (S.CellState.GetBindingKind() != TEventBindingKind::Empty ? GetCellState(Cell).Empty : S.Column(Col).Empty)
					continue;
				int Width = S.X.Pixels(Col, Dpi) - Left - Inset;
				if (S.CellSpan.GetBindingKind() != TEventBindingKind::Empty)
				{
					const auto Span = GetCellSpan(Cell);
					if (Span.Origin != Cell || Span.RowSpan > 1)
						continue;
					Width = static_cast<int>(std::min<std::int64_t>(INT_MAX, S.X.Prefix(Col + Span.ColumnSpan, Dpi) - S.X.Prefix(Col, Dpi))) - Left -
						Inset;
				}
				if (Width <= 0)
					continue;
				ReadValue({ Col, Row }, V);
				if (!Current())
					return false;
				const auto Text = Format.Display(S.Column(Col), V);
				if (Text.empty())
					continue;
				RECT R{ 0, 0, Width, 0 };
				DrawTextW(Lease.Dc, Text.data(), static_cast<int>(Text.size()), &R, WrapFlags | DT_CALCRECT);
				Height = std::max<int>(Height, R.bottom + 2 * Border);
			}
			if (Event && !IsNewRow(Row))
			{
				const int Logical = std::max(1, MulDiv(Height, 96, Dpi));
				TDataGridMeasureRow Args{ Row, GetSourceRow(Row), GetRowId(Row), Logical };
				if (!Current())
					return false;
				S.MeasureRow.Invoke(Args);
				if (!Current())
					return false;
				if (Args.Height < 1)
					throw std::invalid_argument("Measured row height must be positive.");
				if (Logical != Args.Height)
					Height = std::max(1, MulDiv(Args.Height, Dpi, 96));
			}
			S.Y.SetRowPixels(I, Height);
		}
		Extent -= Height;
	}
	return true;
}

int TDataGrid::RowEdge(TPixelPoint Point) const
{
	const auto& S = *Data_;
	if (!S.AllowRowResize || S.Y.Count <= 1)
		return -1;
	const auto Dpi = GridScale(GetHandle());
	const int Tolerance = MulDiv(3, Dpi, 96);
	if (!S.Footer.empty() && Point.Y >= DataArea().bottom)
		return -1;
	const int Start = S.Reserved(Dpi).Width;
	const int Column = Point.X < Start ? -1 : S.X.Hit(Point.X - Start, Dpi);
	if (Point.X < 0 || (Point.X >= Start && Column < 0))
		return -1;
	const int I = S.Y.Hit(Point.Y, Dpi);
	const int Prior = I < 0 ? S.Y.Count - 1 : I - 1;
	int Row;
	if (I > 0 && S.Y.Offset(I, Dpi) + S.Y.Pixels(I, Dpi) - Point.Y <= Tolerance)
		Row = I - 1;
	else if (Prior >= S.Y.First && Point.Y - (S.Y.Offset(Prior, Dpi) + S.Y.Pixels(Prior, Dpi)) < Tolerance)
		Row = Prior - 1;
	else
		return -1;
	if (Column >= 0 && Row >= 0 && S.CellSpan.GetBindingKind() != TEventBindingKind::Empty)
	{
		const auto Span = GetCellSpan({ Column, Row });
		if (Span.Origin.Row + Span.RowSpan > Row + 1)
			return -1;
	}
	return Row;
}

void TDataGrid::SetGuide(int Y)
{
	auto& S = *Data_;
	if (Y == S.Guide)
		return;
	if (auto W = GetHandle())
	{
		auto R = DataArea();
		R.left = 0;
		for (int At : { S.Guide, Y })
			if (At >= 0)
			{
				R.top = At - 1;
				R.bottom = At + 1;
				InvalidateRect(W, &R, FALSE);
			}
	}
	S.Guide = Y;
}
