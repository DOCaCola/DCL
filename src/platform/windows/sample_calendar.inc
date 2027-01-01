TCalendar::TCalendar(TConstructionKey Key)
	: TDrawGrid(Key)
	, Date_(Detail::LocalCivilSeed(GetMode()).GetDate())
	, OnChange_(*this)
{
	SetFixedCols(0);
	SetFixedRows(1);
	SetColCount(7);
	SetRowCount(7);
	SetOptions(static_cast<TGridOptions>(TGridOption::DrawFocusSelected));
	SetGeometry(TChildGeometry{ { 0, 0 }, 224, 168 });
	Refresh();
}

TCivilDate TCalendar::GetCalendarDate() const
{
	GetContext().CheckThread();
	return Date_;
}

int TCalendar::GetDay() const
{
	return GetCalendarDate().GetDay();
}

int TCalendar::GetMonth() const
{
	return GetCalendarDate().GetMonth();
}

int TCalendar::GetYear() const
{
	return GetCalendarDate().GetYear();
}

bool TCalendar::GetUseCurrentDate() const
{
	GetContext().CheckThread();
	return Current_;
}

void TCalendar::SetCalendarDate(TCivilDate D)
{
	CheckMutable();
	Current_ = false;
	if (Date_ == D)
		return;
	Date_ = D;
	Refresh();
	if (IsApplicationReady())
		OnChange_.Invoke();
}

void TCalendar::SetDay(int D)
{
	SetCalendarDate({ GetYear(), GetMonth(), D });
}

void TCalendar::SetMonth(int M)
{
	Detail::ModernInteger<1, 12>(std::int64_t{ M });
	SetCalendarDate(Detail::Calendar::InMonth(GetYear(), M, GetDay()));
}

void TCalendar::SetYear(int Y)
{
	Detail::ModernInteger<1753, 9998>(std::int64_t{ Y });
	SetCalendarDate(Detail::Calendar::InMonth(Y, GetMonth(), GetDay()));
}

void TCalendar::SetUseCurrentDate(bool V)
{
	CheckMutable();
	if (Current_ == V)
		return;
	Current_ = V;
	if (V)
	{
		const auto D = Detail::LocalCivilSeed(GetMode()).GetDate();
		const bool Changed = D != Date_;
		Date_ = D;
		Refresh();
		if (Changed && IsApplicationReady())
			OnChange_.Invoke();
	}
}

void TCalendar::MoveMonth(int Delta)
{
	SetCalendarDate(Detail::Calendar::AddMonths(GetCalendarDate(), Delta, 1753, 9998));
}

void TCalendar::NextMonth()
{
	MoveMonth(1);
}

void TCalendar::PrevMonth()
{
	MoveMonth(-1);
}

void TCalendar::NextYear()
{
	MoveMonth(12);
}

void TCalendar::PrevYear()
{
	MoveMonth(-12);
}

int TCalendar::CellDay(TGridCoord P) const
{
	const auto First = TCivilDate(GetYear(), GetMonth(), 1);
	const int Offset = Detail::Calendar::WeekColumn(First, StartOfWeek_);
	const int DayNumber = (P.Row - 1) * 7 + P.Col - Offset + 1;
	return DayNumber > 0 && DayNumber <= Detail::Calendar::InMonth(GetYear(), GetMonth(), 31).GetDay() ? DayNumber : 0;
}

std::wstring TCalendar::CellText(TGridCoord P) const
{
	if (!P.Row)
		return Detail::Calendar::WeekdayCaption(StartOfWeek_, P.Col);
	const auto D = CellDay(P);
	return D ? std::to_wstring(D) : std::wstring{};
}

bool TCalendar::SelectCell(TGridCoord P, bool Extend)
{
	const int D = CellDay(P);
	if (ReadOnly_ || !D)
		return false;
	const TComponentRef<TCalendar> Self(*this);
	if (!TDrawGrid::SelectCell(P, Extend))
		return false;
	if (Self && D != GetDay())
		SetDay(D);
	return true;
}

void TCalendar::Refresh()
{
	const int Pos = GetDay() - 1 + Detail::Calendar::WeekColumn(TCivilDate(GetYear(), GetMonth(), 1), StartOfWeek_);
	ApplyCellSelection({ Pos % 7, Pos / 7 + 1 }, false);
	// Every day cell may show a different date now.
	if (GetHandle())
		Invalidate();
}

void TCalendar::Resize(TPixelSize Size)
{
	TDrawGrid::Resize(Size);
	auto Logical = PixelsToLogical(Size, *GetWindowDpi());
	SetDefaultColWidth(std::max(1, Logical.Width / 7));
	SetDefaultRowHeight(std::max(1, Logical.Height / 7));
}
