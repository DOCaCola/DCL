TEvent<int, bool&>& TDataGrid::GetOnColumnClick()
{
	return Data_->ColumnClick;
}

TEvent<int, TPixelPoint>& TDataGrid::GetOnColumnRightClick()
{
	return Data_->ColumnRightClick;
}

TEvent<int, int>& TDataGrid::GetOnColumnResized()
{
	return Data_->ColumnResized;
}

void TDataGrid::ResizeColumn(int Col, int Width, int Previous)
{
	const auto Self = Data_->Owner;
	const auto Version = Data_->ColumnRevision;
	SetColWidth(Col, Width);
	if (Width != Previous && Self && Data_->ColumnRevision == Version && GetColWidth(Col) == Width)
		Data_->ColumnResized.Invoke(Col, Width);
}

void TDataGrid::AutoSizeColumn(int Col)
{
	const auto& S = *Data_;
	const auto W = GetHandle();
	const auto Dpi = GridScale(W);
	TGridDC Lease{ W, GetDC(W) };
	if (!Lease.Dc)
		throw std::system_error(GetLastError(), std::system_category(), "Measure grid column");
	auto Selected = Detail::TNativeFontAccess::Select(*this, Lease.Dc);
	const auto Extent = [&](std::wstring_view Text, bool Vertical)
	{
		RECT R{};
		DrawTextW(Lease.Dc, Text.data(), static_cast<int>(Text.size()), &R, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
		return static_cast<int>(Vertical ? R.bottom : R.right);
	};
	const auto Self = S.Owner;
	const auto Revision = S.Revision;
	const auto& Column = S.Column(Col);
	const int MarginX = MulDiv(6, Dpi, 96);
	int Width = Extent(Column.Caption, Column.VerticalHeader) + 2 * MarginX;
	if (S.CanFilter(Col) || S.Filters.Find(Col))
		Width += MulDiv(20, Dpi, 96);
	const auto Bottom = DataArea().bottom;
	const int Minimum = Column.MinWidth;
	for (int I = S.Y.First; I < S.Y.Count && S.Y.Offset(I, Dpi) < Bottom; ++I)
	{
		const auto Text = GetDisplayText({ Col, I - 1 });
		if (!Self || S.Revision != Revision || GetHandle() != W)
			return;
		const int Leading = S.Tree && S.TreeColumn == Col ? S.TreeLayout(Dpi).Leading(S.Tree->At(I - 1).Level) : MarginX;
		Width = std::max(Width, Leading + S.ImageInset(Col) + Extent(Text, false) + MarginX);
	}
	ResizeColumn(Col, std::max(Minimum, MulDiv(Width, 96, Dpi)), GetColWidth(Col));
}

bool TDataGrid::GetLockFrozenColumns() const
{
	GetContext().CheckThread();
	return Data_->LockFrozenColumns;
}

void TDataGrid::SetLockFrozenColumns(bool Value)
{
	CheckMutable();
	if (std::exchange(Data_->LockFrozenColumns, Value) != Value)
		HeaderOptionsChanged();
}

bool TDataGrid::GetHeaderTabStop() const
{
	GetContext().CheckThread();
	return Data_->HeaderTabStop;
}

void TDataGrid::SetHeaderTabStop(bool Value)
{
	CheckMutable();
	if (std::exchange(Data_->HeaderTabStop, Value) != Value)
		HeaderOptionsChanged();
}

int TDataGrid::GetHeaderHintWidth() const
{
	GetContext().CheckThread();
	return Data_->HeaderHintWidth;
}

void TDataGrid::SetHeaderHintWidth(int Value)
{
	CheckMutable();
	if (Value <= 0)
		throw std::invalid_argument("Invalid heading hint width.");
	if (std::exchange(Data_->HeaderHintWidth, Value) != Value)
		RefreshHint();
}

bool TDataGrid::GetLabelTips() const
{
	GetContext().CheckThread();
	return Data_->LabelTips;
}

void TDataGrid::SetLabelTips(bool Value)
{
	CheckMutable();
	if (std::exchange(Data_->LabelTips, Value) != Value)
		HeaderOptionsChanged();
}

void TDataGrid::HeaderOptionsChanged()
{
	auto& S = *Data_;
	if (S.Ghost && S.Pressed < S.X.Fixed && S.LockFrozenColumns)
		S.ClearHeadingDrag(GetHandle());
	if (!S.LabelTips)
		S.Tip.Hide();
	if (!S.HeaderTabStop && S.HeaderFocus >= 0)
		FocusHeader(-1, false);
	else if (IsApplicationReady())
		PublishAccessibilityChanges(std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
}

void TDataGrid::FocusHeader(int Col, bool InputChange)
{
	auto& S = *Data_;
	S.HeaderFocus = Col;
	S.Prefix.clear();
	auto Target = S.KeyboardCell();
	if (Col < 0 && S.RowSelect)
		Target.Col = -1;
	if (!RevealCell(Target, InputChange))
		return;
	Invalidate();
	if (IsApplicationReady())
		PublishAccessibilityChanges(std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
}

bool TDataGrid::HeaderKey(const TCustomInput& V)
{
	auto& S = *Data_;
	const int Col = S.HeaderFocus;
	if (V.Key == VK_TAB)
	{
		if (!S.HeaderTabStop || !S.X.Count || V.Control || V.Alt || V.Shift != (Col >= 0))
			return false;
		FocusHeader(V.Shift ? -1 : std::max(0, S.Current.Col));
		return true;
	}
	if (V.Key == VK_DOWN && V.Alt && S.CanFilter(Col))
	{
		ShowFilter(Col, true);
		return true;
	}
	if (V.Alt)
		return false;
	switch (V.Key)
	{
		case VK_LEFT:
		case VK_RIGHT:
			FocusHeader(std::clamp(Col + (V.Key == VK_LEFT ? -1 : 1), 0, S.X.Count - 1));
			break;
		case VK_RETURN:
		case VK_SPACE:
			HeaderClick(Col, V.Shift, V.Control);
			break;
		default:
			return false;
	}
	return true;
}

int TDataGrid::ContextColumn(POINT Screen, bool Keyboard) const
{
	if (Data_->ColumnRightClick.GetBindingKind() == TEventBindingKind::Empty)
		return -1;
	if (Keyboard)
		return Data_->HeaderFocus;
	ScreenToClient(GetHandle(), &Screen);
	auto P = CellAt({ Screen.x, Screen.y });
	return P && P->Row == -1 ? P->Col : -1;
}

bool TDataGrid::PreparePopupPoint(POINT Screen, bool Keyboard)
{
	// A heading with its own handler receives the original context request.
	return ContextColumn(Screen, Keyboard) < 0;
}

std::optional<TControlHint> TDataGrid::GetHintAt(TPixelPoint Point) const
{
	GetContext().CheckThread();
	const auto& S = *Data_;
	const int Height = S.Y.Pixels(0, GridScale(GetHandle()));
	if (Point.Y >= Height)
	{
		// A cached hint for the body must not cover the column headings.
		auto Body = TControl::GetHintAt(Point);
		if (Body)
		{
			Body->ClientBounds.Top = Height;
			Body->ClientBounds.Height = std::max(0, Body->ClientBounds.Height - Height);
		}
		return Body;
	}
	if (S.Drag != TState::TDrag::None || S.Popup)
		return {};
	const auto P = CellAt(Point);
	if (!P || P->Row != -1)
		return {};
	const auto& Text = S.Column(P->Col).Hint;
	if (Text.empty())
		return {};
	const auto Bounds = CellRect(*P);
	const auto Pane = CellArea(*P);
	RECT R{};
	if (!IntersectRect(&R, &Bounds, &Pane))
		return {};
	return TControlHint{ Text, { R.left, R.top, R.right - R.left, R.bottom - R.top }, {}, P->Col, S.HeaderHintWidth };
}

void TDataGrid::ShowLabelTip(TPixelPoint Point)
{
	auto& S = *Data_;
	if (!S.LabelTips || S.Drag != TState::TDrag::None || S.Popup || GetEditor() || !IsApplicationReady())
		return;
	const auto Cell = CellAt(Point);
	if (!Cell || Cell->Row < 0 || Cell != S.Hot)
		return;
	const auto P = *Cell;
	const auto& C = S.Column(P.Col);
	if (C.Presentation != TFace::Text && C.Presentation != TFace::Hyperlink && C.Presentation != TFace::Button)
		return;
	const auto Self = S.Owner;
	const auto Revision = S.Revision;
	auto Text = GetDisplayText(P);
	if (!Self || Revision != S.Revision || Text.empty())
		return;
	const auto W = GetHandle();
	const auto Dpi = GridScale(W);
	const auto Bounds = CellRect(P);
	auto Area = Bounds;
	InflateRect(&Area, -MulDiv(6, Dpi, 96), 0);
	if (S.Tree && S.TreeColumn == P.Col)
		Area.left = S.TreeLayout(Dpi).ContentLeft(Bounds.left, S.Tree->At(P.Row).Level);
	Area.left += S.ImageInset(P.Col);
	const auto Pane = CellArea(P);
	RECT Clip{};
	if (!IntersectRect(&Clip, &Bounds, &Pane))
		return;

	TGridDC Lease{ W, GetDC(W) };
	if (!Lease.Dc)
		throw std::system_error(GetLastError(), std::system_category(), "Measure grid label");
	auto Selected = Detail::TNativeFontAccess::Select(*this, Lease.Dc);
	const bool Wrap = C.WordWrap;
	RECT Extent{ 0, 0, std::max(1L, Area.right - Area.left), 0 };
	DrawTextW(Lease.Dc, Text.c_str(), static_cast<int>(Text.size()), &Extent, DT_CALCRECT | (Wrap ? WrapFlags : DT_SINGLELINE | DT_NOPREFIX));
	if (Wrap)
		Area.top += GetSystemMetricsForDpi(SM_CYEDGE, Dpi);
	else
		Area.top += std::max(0L, (Area.bottom - Area.top - Extent.bottom) / 2);
	const auto Alignment = C.GetAlignment();
	const auto Spare = std::max(0L, Area.right - Area.left - Extent.right);
	if (Alignment == THeaderAlignment::Right)
		Area.left += Spare;
	else if (Alignment == THeaderAlignment::Center)
		Area.left += Spare / 2;
	if (Area.left >= Clip.left && Area.top >= Clip.top && Area.left + Extent.right <= std::min(Clip.right, Area.right) &&
		Area.top + Extent.bottom <= std::min(Clip.bottom, Area.bottom))
		return;
	Area.left = std::clamp(Area.left, Clip.left, Clip.right - 1);
	Area.top = std::max(Area.top, Clip.top);
	S.Tip.Show(W, std::move(Text), Area, static_cast<HFONT>(GetCurrentObject(Lease.Dc, OBJ_FONT)));
}
