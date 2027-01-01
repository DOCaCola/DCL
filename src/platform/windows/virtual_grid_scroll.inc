namespace
{
	int GridEnd(int Start, int Size)
	{
		return static_cast<int>(std::min<std::int64_t>(INT_MAX, static_cast<std::int64_t>(Start) + Size));
	}

	void ShiftGridPixels(HWND W, RECT R, bool Horizontal, std::int64_t Delta, bool Merged)
	{
		if (!Delta || IsRectEmpty(&R))
			return;
		if (Merged || std::abs(Delta) >= (Horizontal ? R.right - R.left : R.bottom - R.top))
			InvalidateRect(W, &R, FALSE);
		else
			ScrollWindowEx(
				W, Horizontal ? static_cast<int>(Delta) : 0, Horizontal ? 0 : static_cast<int>(Delta), &R, &R, nullptr, nullptr, SW_INVALIDATE);
	}
}

struct TDataGrid::TState::TScrollRange
{
	std::int64_t Content, Position, Last;
	int Page, Line;

	// Native scroll bars use signed 32-bit positions. Only scale when the
	// virtual pixel extent exceeds their range, keeping both ends reachable.
	SCROLLINFO Info() const
	{
		SCROLLINFO I{ sizeof(I), SIF_RANGE | SIF_PAGE | SIF_POS };
		if (Last)
		{
			I.nMax = static_cast<int>(std::min<std::int64_t>(Content, INT_MAX)) - 1;
			I.nPage = Page;
			if (Content > INT_MAX)
				I.nPage = std::max(1, static_cast<int>(static_cast<double>(Page) * INT_MAX / Content));
			I.nPos = Content <= INT_MAX ? static_cast<int>(Position)
										: static_cast<int>(std::llround(static_cast<double>(Position) * (INT_MAX - I.nPage) / Last));
		}
		return I;
	}

	std::int64_t Thumb(HWND Window, int Bar, WPARAM W) const
	{
		const auto I = Info();
		SCROLLINFO Track{ sizeof(Track), SIF_TRACKPOS };
		if (I.nMax <= 65535)
			return HIWORD(W);
		GetScrollInfo(Window, Bar, &Track);
		return Content <= INT_MAX ? Track.nTrackPos : std::llround(static_cast<double>(Track.nTrackPos) * Last / (INT_MAX - I.nPage));
	}
};

TDataGrid::TState::TScrollRange TDataGrid::TState::ScrollRange(bool Horizontal, UINT Dpi) const
{
	const auto& A = Horizontal ? X : Y;
	const auto At = ScrollPosition(Horizontal, Dpi);
	if (!UsesPixels(Horizontal))
	{
		const int End = Horizontal ? LastOrigin.Col : LastOrigin.Row;
		return { A.Count - A.Fixed, At, End - A.Fixed, std::max(1, A.Count - End), 1 };
	}
	const auto Content = A.Prefix(A.Count, Dpi) - A.Prefix(A.Fixed, Dpi);
	const auto View = Horizontal ? Page.Width : Page.Height;
	return { Content, At, std::max<std::int64_t>(0, Content - View), View, Horizontal ? CharacterWidth : A.LinePixels(Dpi) };
}

TDataGridScrollMode TDataGrid::GetSmoothScroll() const
{
	GetContext().CheckThread();
	return Data_->SmoothScroll;
}

void TDataGrid::SetSmoothScroll(TDataGridScrollMode Value)
{
	CheckMutable();
	if (Value < TDataGridScrollMode::None || Value > TDataGridScrollMode::Both)
		throw std::invalid_argument("Invalid data grid scroll mode.");
	if (std::exchange(Data_->SmoothScroll, Value) != Value)
		ScrollModeChanged();
}

void TDataGrid::ScrollModeChanged()
{
	auto& S = *Data_;
	if (!S.UsesPixels(true))
		S.X.Inset = 0;
	if (!S.UsesPixels(false))
		S.Y.Inset = 0;
	S.WheelY = S.VerticalWheel = S.HorizontalWheel = 0;
	UpdateLayout();
}

RECT TDataGrid::CellArea(TGridCoord P) const
{
	auto R = DataArea();
	const auto Dpi = GridScale(GetHandle());
	if (P.Col >= Data_->X.Fixed)
		R.left = static_cast<LONG>(std::min<std::int64_t>(INT_MAX, R.left + Data_->X.Prefix(Data_->X.Fixed, Dpi)));
	if (P.Row >= 0)
		R.top = Data_->Y.Pixels(0, Dpi);
	return R;
}

void TDataGrid::PublishViewport()
{
	auto& S = *Data_;
	const auto W = GetHandle();
	const auto Dpi = GridScale(W);
	const auto R = CellArea({ S.X.Fixed, 0 });
	const auto Style = GetWindowLongPtrW(W, GWL_STYLE);
	const int BarWidth = GetSystemMetricsForDpi(SM_CXVSCROLL, Dpi);
	const int BarHeight = GetSystemMetricsForDpi(SM_CYHSCROLL, Dpi);
	const int Width = R.right - R.left + ((Style & WS_VSCROLL) ? BarWidth : 0);
	const int Height = R.bottom - R.top + ((Style & WS_HSCROLL) ? BarHeight : 0);
	const auto NeedsBar = [&](bool Horizontal, int Page)
	{
		const auto& A = Horizontal ? S.X : S.Y;
		const auto Fixed = A.Prefix(A.Fixed, Dpi);
		if (S.UsesPixels(Horizontal))
			return A.Prefix(A.Count, Dpi) - Fixed > std::max(1, Page);
		auto& Last = Horizontal ? S.LastOrigin.Col : S.LastOrigin.Row;
		Last = A.OriginFor(A.Count - 1, static_cast<int>(std::min<std::int64_t>(INT_MAX, Fixed + Page)), Dpi);
		return Last > A.Fixed;
	};
	const bool H = NeedsBar(true, Width);
	const bool V = NeedsBar(false, Height - (H ? BarHeight : 0));
	S.Page.Width = std::max(1, Width - (V ? BarWidth : 0));
	const bool FinalH = V ? NeedsBar(true, S.Page.Width) : H;
	S.Page.Height = std::max(1, Height - (FinalH ? BarHeight : 0));
	if (H != FinalH)
		NeedsBar(false, S.Page.Height);

	const auto Publish = [&](bool Horizontal)
	{
		auto& A = Horizontal ? S.X : S.Y;
		const int Bar = Horizontal ? SB_HORZ : SB_VERT;
		if (!S.UsesPixels(Horizontal))
		{
			Detail::PublishGridAxis(W, A, Bar, Horizontal ? S.LastOrigin.Col : S.LastOrigin.Row);
			return;
		}
		A.Inset = A.First < A.Count ? std::min(A.Inset, A.Pixels(A.First, Dpi) - 1) : 0;
		auto Axis = S.ScrollRange(Horizontal, Dpi);
		if (Axis.Position > Axis.Last)
		{
			Axis.Position = Axis.Last;
			A.SetPosition(Axis.Last, Dpi);
		}
		const auto Info = Axis.Info();
		SetScrollInfo(W, Bar, &Info, TRUE);
	};
	const auto Self = S.Owner;
	Publish(true);
	if (Self)
		Publish(false);
}

TEvent<TDataGridScrollMode>& TDataGrid::GetOnScroll()
{
	return Data_->Scroll;
}

// Keep the divider entirely in the fixed area so horizontal pixel copies never carry it into the data.
RECT TDataGrid::TState::FrozenDivider(UINT Dpi) const
{
	const auto R = Owner.Get()->CellArea({ X.Fixed, -1 });
	return { R.left - MulDiv(2, Dpi, 96), 0, R.left, R.bottom + Reserved(Dpi).Height };
}

void TDataGrid::TState::UpdateDivider(TScrollOrigin Previous) const
{
	if (Previous.Holding(X.Fixed) != ScrollOrigin().Holding(X.Fixed))
	{
		const auto W = Owner.Get()->GetHandle();
		const auto Divider = FrozenDivider(GridScale(W));
		InvalidateRect(W, &Divider, FALSE);
	}
}

void TDataGrid::TState::FinishScroll(TScrollOrigin Previous, bool Input)
{
	const auto Self = Owner;
	UpdateDivider(Previous);
	Self.Get()->ViewportChanged(false);
	if (!Self || !Input)
		return;
	const bool Horizontal = X.First != Previous.Col || X.Inset != Previous.Left;
	const bool Vertical = Y.First != Previous.Row || Y.Inset != Previous.Top;
	if (Horizontal)
		Scroll.Invoke(Vertical ? TDataGridScrollMode::Both : TDataGridScrollMode::Horizontal);
	else if (Vertical)
		Scroll.Invoke(TDataGridScrollMode::Vertical);
}

void TDataGrid::TState::ScrollBy(std::int64_t DX, std::int64_t DY) const
{
	auto& Grid = *Owner.Get();
	const auto Dpi = GridScale(Grid.GetHandle());
	// A wrapped predecessor can be taller than its estimate. Measure toward
	// the new edge before applying a relative motion to the current anchor.
	if (UsesPixels(false) && DY < -Y.Inset && -DY <= Page.Height && !Grid.MeasureRows(Y.First - 1, -1, static_cast<int>(-DY) - Y.Inset))
		return;
	Grid.ScrollViewport(ScrollPosition(true, Dpi) + DX, ScrollPosition(false, Dpi) + DY, true);
}

void TDataGrid::ScrollViewport(std::int64_t X, std::int64_t Y, bool InputChange)
{
	Data_->Tip.Hide();
	CheckMutable();
	auto& S = *Data_;
	const auto W = GetHandle();
	const auto Dpi = GridScale(W);
	const auto Self = S.Owner;
	const auto Previous = S.ScrollOrigin();
	const auto OldX = S.X.Position(Dpi);
	const auto Vertical = S.ScrollRange(false, Dpi);
	const bool End = Y >= Vertical.Last && Y > Vertical.Position;
	if (End && !MeasureRows(S.Y.Count - 1, -1, S.Page.Height))
		return;
	int First, Inset = 0;
	if (S.UsesPixels(false))
	{
		Y = End ? S.ScrollRange(false, Dpi).Last : std::clamp<std::int64_t>(Y, 0, Vertical.Last);
		First = S.Y.IndexAt(Y, Dpi);
		Inset = static_cast<int>(Y - (S.Y.Prefix(First, Dpi) - S.Y.Prefix(S.Y.Fixed, Dpi)));
	}
	else
	{
		First = S.Y.Fixed + static_cast<int>(std::clamp<std::int64_t>(Y, 0, std::max(0, S.Y.Count - 1 - S.Y.Fixed)));
		if (End)
			First = S.Y.OriginFor(S.Y.Count - 1, GridEnd(S.Y.Pixels(0, Dpi), S.Page.Height), Dpi);
	}
	if (!MeasureRows(First, 1, GridEnd(S.Page.Height, Inset)))
		return;
	const auto Before = S.Y.Position(Dpi);
	X = std::clamp<std::int64_t>(X, 0, S.ScrollRange(true, Dpi).Last);
	if (S.UsesPixels(true))
		S.X.SetPosition(X, Dpi);
	else
		S.X.First = S.X.Fixed + static_cast<int>(X);
	S.Y.First = First;
	S.Y.Inset = Inset;
	const auto Movement = Before - S.Y.Position(Dpi);
	S.Y.TrimMeasurements(S.Page.Height);
	const auto Target = S.Y.Position(Dpi);
	S.Updating = true;
	PublishViewport();
	if (!Self)
		return;
	S.Updating = false;
	auto R = CellArea({ S.X.Fixed, 0 });
	auto MovingColumns = R;
	MovingColumns.top = 0;
	MovingColumns.bottom += S.Reserved(Dpi).Height;
	const bool Merged = S.CellSpan.GetBindingKind() != TEventBindingKind::Empty;
	ShiftGridPixels(W, MovingColumns, true, OldX - S.X.Position(Dpi), Merged && !S.UsesPixels(true));
	R.left = 0;
	ShiftGridPixels(W, R, false, Movement + Target - S.Y.Position(Dpi), Merged && !S.UsesPixels(false));
	S.FinishScroll(Previous, InputChange);
}

void TDataGrid::EnsureRowVisible(int Row)
{
	CheckMutable();
	GetSourceRow(Row);
	RevealCell({ -1, Row }, false);
}

// A row address has no column. Leave that axis at its exact origin, including any pixel inset.
bool TDataGrid::RevealCell(TGridCoord P, bool InputChange)
{
	const auto W = GetHandle();
	if (!W || (P.Col < 0 && P.Row < 0))
		return true;
	auto& S = *Data_;
	const auto Self = S.Owner;
	const auto Dpi = GridScale(W);
	const auto Client = DataArea();
	if (P.Row >= 0 && P.Row + 1 >= S.Y.First && S.Y.Offset(P.Row + 1, Dpi) + static_cast<std::int64_t>(S.Y.Pixels(P.Row + 1, Dpi)) > Client.bottom &&
		!MeasureRows(P.Row + 1, -1, Client.bottom))
		return false;
	auto Whole = [&](const Detail::TGridAxis& Axis, int Index, int Limit)
	{
		if (Index < Axis.Fixed)
			return Axis.First;
		if (Index < Axis.First)
			return Index;
		if (static_cast<std::int64_t>(Axis.Offset(Index, Dpi)) + Axis.Pixels(Index, Dpi) > Limit)
			return Axis.OriginFor(Index, Limit, Dpi);
		return Axis.First;
	};
	if (S.SmoothScroll == TDataGridScrollMode::None)
	{
		ScrollTo({ Whole(S.X, P.Col, Client.right - Client.left), Whole(S.Y, P.Row + 1, Client.bottom) }, InputChange);
		return bool(Self);
	}
	const auto Span = P.Row < 0 || P.Col < 0 ? TDataGridCellSpan{} : GetCellSpan(P);
	if (P.Row >= 0 && !MeasureRows(P.Row + 1, 1, S.Page.Height))
		return false;
	const auto Reveal = [&](const Detail::TGridAxis& A, int I, int End, int Page)
	{
		const auto At = A.Position(Dpi);
		if (I < A.Fixed)
			return At;
		const auto Begin = A.Prefix(I, Dpi) - A.Prefix(A.Fixed, Dpi);
		const auto Limit = A.Prefix(End, Dpi) - A.Prefix(A.Fixed, Dpi);
		if (Begin < At || Limit - Begin > Page)
			return Begin;
		return std::max(At, Limit - Page);
	};
	ScrollViewport(
		S.UsesPixels(true) ? Reveal(S.X, P.Col, P.Col + Span.ColumnSpan, S.Page.Width) : Whole(S.X, P.Col, Client.right - Client.left) - S.X.Fixed,
		S.UsesPixels(false) ? Reveal(S.Y, P.Row + 1, P.Row + 1 + Span.RowSpan, S.Page.Height) : Whole(S.Y, P.Row + 1, Client.bottom) - S.Y.Fixed,
		InputChange);
	return bool(Self);
}

bool TDataGrid::PixelScrollMessage(bool Horizontal, WPARAM W)
{
	auto& S = *Data_;
	const auto Dpi = GridScale(GetHandle());
	const auto Axis = S.ScrollRange(Horizontal, Dpi);
	const auto Move = [&](int Amount)
	{
		S.ScrollBy(Horizontal ? Amount : 0, Horizontal ? 0 : Amount);
	};
	const auto Set = [&](std::int64_t Position)
	{
		ScrollViewport(Horizontal ? Position : S.ScrollPosition(true, Dpi), Horizontal ? S.ScrollPosition(false, Dpi) : Position, true);
	};
	switch (LOWORD(W))
	{
		case SB_LINEUP:
			Move(-Axis.Line);
			break;
		case SB_LINEDOWN:
			Move(Axis.Line);
			break;
		case SB_PAGEUP:
			Move(-Axis.Page);
			break;
		case SB_PAGEDOWN:
			Move(Axis.Page);
			break;
		case SB_TOP:
			Set(0);
			break;
		case SB_BOTTOM:
			Set(Axis.Last);
			break;
		case SB_THUMBTRACK:
		case SB_THUMBPOSITION:
			Set(Axis.Thumb(GetHandle(), Horizontal ? SB_HORZ : SB_VERT, W));
			break;
		default:
			return false;
	}
	return true;
}

void TDataGrid::RememberTop()
{
	auto& S = *Data_;
	S.Viewport.clear();
	S.TopId.reset();
	if (S.Y.First >= S.Y.Count)
		return;
	const auto Self = S.Owner;
	const auto Revision = S.Revision, Heights = S.HeightRevision;
	const auto First = GetRowId(S.Y.First - 1);
	if (!Self || Revision != S.Revision || Heights != S.HeightRevision)
		return;
	S.TopId = First;
	const auto W = GetHandle();
	if (!W)
		return;
	const int Bottom = DataArea().bottom;
	const auto Dpi = GridScale(W);
	int Top = S.Y.Pixels(0, Dpi) - S.Y.Inset;
	for (int I = S.Y.First; I < S.Y.Count && Top < Bottom; ++I)
	{
		const auto Id = I == S.Y.First ? *S.TopId : GetRowId(I - 1);
		if (!Self || Revision != S.Revision || Heights != S.HeightRevision)
			return;
		const int Edge = GridEnd(Top, S.Y.Pixels(I, Dpi));
		S.Viewport.push_back({ Id, Top, Edge });
		Top = Edge;
	}
}
