TCalendarView::TCalendarView(TConstructionKey Key)
	: TCustomCalendarControl(Key)
	, Display_(GetDate())
	, Selected_{ GetDate() }
	, TodayColor_(TRgbColor{ 0, 120, 215 })
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 280, 260 });
}

TCivilDate TCalendarView::GetDisplayDate() const
{
	GetContext().CheckThread();
	return Display_;
}

void TCalendarView::SetDisplayDate(TCivilDate Value)
{
	CheckMutable();
	if (Value.GetYear() < GetMinYear() || Value.GetYear() > GetMaxYear())
		throw std::out_of_range("Display date is outside the calendar range.");
	if (Display_ == Value)
		return;
	Display_ = Value;
	Refresh();
}

void TCalendarView::Navigate(int Periods)
{
	const int Months = DisplayMode_ == TCalendarDisplayMode::Decade ? 120 : DisplayMode_ == TCalendarDisplayMode::Year ? 12 : 1;
	const auto Delta = std::clamp<std::int64_t>(std::int64_t{ Periods } * Months, -120000, 120000);
	SetDisplayDate(Detail::Calendar::AddMonths(Display_, static_cast<int>(Delta), GetMinYear(), GetMaxYear()));
}

int TCalendarView::GetGridRows() const
{
	return DisplayMode_ == TCalendarDisplayMode::Month ? 6 : 3;
}

int TCalendarView::GetGridColumns() const
{
	return DisplayMode_ == TCalendarDisplayMode::Month ? 7 : 4;
}

std::optional<TCivilDate> TCalendarView::GetCellDate(int Row, int Column) const
{
	if (Row < 0 || Row >= GetGridRows() || Column < 0 || Column >= GetGridColumns())
		throw std::out_of_range("Invalid calendar cell.");
	const int Index = Row * GetGridColumns() + Column;
	const auto Year = Display_.GetYear();
	if (DisplayMode_ == TCalendarDisplayMode::Decade)
	{
		const int CellYear = Year - Year % 10 - 1 + Index;
		if (CellYear < GetMinYear() || CellYear > GetMaxYear())
			return {};
		return Detail::Calendar::InMonth(CellYear, Display_.GetMonth(), Display_.GetDay());
	}
	if (DisplayMode_ == TCalendarDisplayMode::Year)
		return Detail::Calendar::InMonth(Year, Index + 1, Display_.GetDay());
	using namespace std::chrono;
	const TCivilDate First(Year, Display_.GetMonth(), 1);
	const year_month_day Cell(sys_days(Detail::Calendar::Parts(First)) + days(Index - Detail::Calendar::WeekColumn(First, FirstDayOfWeek_)));
	if (int(Cell.year()) < GetMinYear() || int(Cell.year()) > GetMaxYear())
		return {};
	return Detail::Calendar::Date(Cell);
}

std::wstring TCalendarView::GetWeekdayCaption(int Column) const
{
	if (Column < 0 || Column >= 7)
		throw std::out_of_range("Invalid weekday column.");
	return Detail::Calendar::WeekdayCaption(GetFirstDayOfWeek(), Column);
}

std::wstring TCalendarView::GetCellCaption(int Row, int Col) const
{
	const auto Day = GetCellDate(Row, Col);
	if (!Day)
		return {};
	if (DisplayMode_ == TCalendarDisplayMode::Month)
		return std::to_wstring(Day->GetDay());
	if (DisplayMode_ == TCalendarDisplayMode::Decade)
		return std::to_wstring(Day->GetYear());
	return Detail::Calendar::Format(TCivilDateTime(*Day), false, L"MMM");
}

void TCalendarView::ActivateCell(int Row, int Column)
{
	CheckMutable();
	const auto Cell = GetCellDate(Row, Column);
	if (!Cell)
		return;
	if (DisplayMode_ == TCalendarDisplayMode::Month)
	{
		SelectDate(*Cell);
		return;
	}
	Display_ = *Cell;
	SetDisplayMode(DisplayMode_ == TCalendarDisplayMode::Decade ? TCalendarDisplayMode::Year : TCalendarDisplayMode::Month);
}

void TCalendarView::Refresh()
{
	const auto Year = Display_.GetYear();
	if (Year < GetMinYear())
		Display_ = TCivilDate(GetMinYear(), 1, 1);
	if (Year > GetMaxYear())
		Display_ = TCivilDate(GetMaxYear(), 12, 31);
	if (SelectionMode_ == TCalendarSelectionMode::None)
		Selected_.clear();
	else if (SelectionMode_ == TCalendarSelectionMode::Single && Selected_.size() > 1)
		Selected_.assign(1, GetDate());
	std::erase_if(Selected_,
		[&](const auto& Day)
		{
			return Day.GetYear() < GetMinYear() || Day.GetYear() > GetMaxYear();
		});
	TCustomCalendarControl::Refresh();
	const int PageYear = DisplayMode_ == TCalendarDisplayMode::Decade ? Display_.GetYear() / 10 : Display_.GetYear();
	const int PageMonth = DisplayMode_ == TCalendarDisplayMode::Month ? Display_.GetMonth() : 0;
	const std::array Page{ static_cast<int>(DisplayMode_), PageYear, PageMonth, GetMinYear(), GetMaxYear(),
		PageMonth ? static_cast<int>(FirstDayOfWeek_) : 0 };
	if (Page != PublishedPage_)
	{
		PublishedPage_ = Page;
		if (HandleAllocated())
			PublishAccessibilityChanges(std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
	}
}

void TCalendarView::ValueChanged()
{
	Display_ = GetDate();
	if (SelectionMode_ == TCalendarSelectionMode::None)
		Selected_.clear();
	else
		Selected_.assign(1, Display_);
	Refresh();
}

const std::vector<TCivilDate>& TCalendarView::GetSelectedDates() const
{
	GetContext().CheckThread();
	return Selected_;
}

void TCalendarView::SelectDate(TCivilDate Value)
{
	CheckMutable();
	if (SelectionMode_ == TCalendarSelectionMode::None)
		return;
	if (SelectionMode_ == TCalendarSelectionMode::Single)
	{
		if (!Selected_.empty() && Selected_.front() == Value)
		{
			Selected_.clear();
			SetDisplayDate(Value);
			Refresh();
			NotifyChange();
		}
		else
		{
			const bool SameDate = GetDate() == Value;
			SetDate(Value);
			if (SameDate)
				NotifyChange();
		}
		return;
	}
	if (Value.GetYear() < GetMinYear() || Value.GetYear() > GetMaxYear())
		throw std::out_of_range("Selection is outside the calendar range.");
	const auto It = std::lower_bound(Selected_.begin(), Selected_.end(), Value);
	if (It != Selected_.end() && *It == Value)
		Selected_.erase(It);
	else
		Selected_.insert(It, Value);
	SetCurrentDate(Value);
	Display_ = Value;
	Refresh();
	NotifyChange();
}

void TCalendarView::SelectRange(TCivilDate End)
{
	using namespace std::chrono;
	const auto First = std::min(Display_, End), Last = std::max(Display_, End);
	auto Begin = std::lower_bound(Selected_.begin(), Selected_.end(), First);
	auto After = std::upper_bound(Begin, Selected_.end(), Last);
	const auto StartDay = sys_days(Detail::Calendar::Parts(First));
	const auto EndDay = sys_days(Detail::Calendar::Parts(Last));
	if (After - Begin == (EndDay - StartDay).count() + 1)
	{
		Selected_.erase(Begin, After);
	}
	else
	{
		std::vector<TCivilDate> Selection(Selected_.begin(), Begin);
		for (auto Day = StartDay; Day <= EndDay; Day += days(1))
			Selection.push_back(Detail::Calendar::Date(year_month_day(Day)));
		Selection.insert(Selection.end(), After, Selected_.end());
		Selected_.swap(Selection);
	}
	SetCurrentDate(End);
	Display_ = End;
	Refresh();
	NotifyChange();
}

TCalendarDisplayMode TCalendarView::GetDisplayMode() const
{
	GetContext().CheckThread();
	return DisplayMode_;
}

void TCalendarView::SetDisplayMode(TCalendarDisplayMode Value)
{
	CheckMutable();
	Detail::ModernInteger<0, 2>(static_cast<std::int64_t>(Value));
	if (DisplayMode_ == Value)
		return;
	const auto Previous = DisplayMode_;
	const TComponentRef<TCalendarView> Self(*this);
	DisplayMode_ = Value;
	Refresh();
	if (Self && IsApplicationReady())
	{
		Detail::ApplicationCallback(
			[&]
			{
				OnChangeView_.Invoke(Previous, Value);
			});
	}
}

TCalendarSelectionMode TCalendarView::GetSelectionMode() const
{
	GetContext().CheckThread();
	return SelectionMode_;
}

void TCalendarView::SetSelectionMode(TCalendarSelectionMode Value)
{
	CheckMutable();
	Detail::ModernInteger<0, 2>(static_cast<std::int64_t>(Value));
	if (SelectionMode_ == Value)
		return;
	SelectionMode_ = Value;
	ValueChanged();
}

namespace
{
	struct TCalendarLayout
	{
		const TCalendarView& View;
		RECT Area{}, Title{}, Previous{}, Next{};
		int Top, Rows, Columns;

		explicit TCalendarLayout(const TCalendarView& C)
			: View(C)
			, Rows(C.GetGridRows())
			, Columns(C.GetGridColumns())
		{
			GetClientRect(C.GetHandle(), &Area);
			const auto Dpi = C.GetWindowDpi()->GetValue();
			const int Header = MulDiv(36, Dpi, 96);
			const int Week = C.GetDisplayMode() == TCalendarDisplayMode::Month ? MulDiv(24, Dpi, 96) : 0;
			Top = std::min<int>(Area.bottom, Header + Week);
			Title = { 0, 0, std::max<LONG>(0, Area.right - 2 * Header), Header };
			Previous = { Area.right - 2 * Header, 0, Area.right - Header, Header };
			Next = { Area.right - Header, 0, Area.right, Header };
		}

		RECT Cell(int Row, int Column) const
		{
			const int H = Area.bottom - Top;
			return { MulDiv(Area.right, Column, Columns), Top + MulDiv(H, Row, Rows), MulDiv(Area.right, Column + 1, Columns),
				Top + MulDiv(H, Row + 1, Rows) };
		}

		RECT ItemAt(const std::optional<TPixelPoint>& Position) const
		{
			if (!Position)
				return {};
			const POINT Point{ Position->X, Position->Y };
			if (!PtInRect(&Area, Point))
				return {};
			if (PtInRect(&Next, Point))
				return Next;
			if (PtInRect(&Previous, Point))
				return Previous;
			if (PtInRect(&Title, Point) && View.GetDisplayMode() != TCalendarDisplayMode::Decade)
				return Title;
			if (Point.y < Top)
				return {};
			for (int R = 0; R < Rows; ++R)
			{
				if (Point.y >= Cell(R, 0).bottom)
					continue;
				for (int C = 0; C < Columns; ++C)
				{
					const auto Box = Cell(R, C);
					if (PtInRect(&Box, Point) && View.GetCellDate(R, C))
						return Box;
				}
				break;
			}
			return {};
		}
	};

	// Keep the last pointer position so navigation and resizing can hit-test the new layout.
	void ChangeCalendarHover(TCalendarView& View, std::optional<TPixelPoint>& Position, std::optional<TPixelPoint> Value)
	{
		const TCalendarLayout Layout(View);
		const auto Before = Layout.ItemAt(Position), After = Layout.ItemAt(Value);
		Position = Value;
		if (EqualRect(&Before, &After))
			return;
		if (!IsRectEmpty(&Before))
			InvalidateRect(View.GetHandle(), &Before, FALSE);
		if (!IsRectEmpty(&After))
			InvalidateRect(View.GetHandle(), &After, FALSE);
	}

	void CalendarText(HDC DC, RECT R, const std::wstring& Text, UINT Align = DT_CENTER)
	{
		DrawTextW(DC, Text.c_str(), static_cast<int>(Text.size()), &R, Align | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
	}

	void CalendarFill(HDC DC, RECT R, COLORREF Color)
	{
		SetDCBrushColor(DC, Color);
		FillRect(DC, &R, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
	}

	class TCalendarPalette
	{
	public:
		explicit TCalendarPalette(const TCustomControl& C)
			: View_(Detail::TNativeThemeAccess::View(C))
			, Environment_(ExistingSession(C.GetContext())->Colors.GetEnvironment())
		{
		}

		COLORREF Get(const TColorValue& Color, TSystemColor Default) const
		{
			if (std::holds_alternative<TParentColor>(Color))
			{
				const bool Text = Default == TSystemColor::WindowText || Default == TSystemColor::HighlightText;
				return (Text ? View_->Text : View_->Background)->GetProjection().Color;
			}
			return Detail::ProjectNativeColor(Color, Default, Environment_).Color;
		}

	private:
		std::shared_ptr<Detail::TNativeThemeView> View_;
		Detail::TNativeColorEnvironment Environment_;
	};
} // namespace

RECT TCalendarView::GetCellBounds(int Row, int Column) const
{
	if (Row < 0 || Row >= GetGridRows() || Column < 0 || Column >= GetGridColumns())
		throw std::out_of_range("Invalid calendar cell.");
	if (!HandleAllocated())
		throw std::logic_error("Calendar cell bounds require a realized control.");
	return TCalendarLayout(*this).Cell(Row, Column);
}

void TCalendarView::Paint(HDC DC, const RECT& Update)
{
	const TCalendarLayout Layout(*this);
	const auto InClip = [&](const RECT& Box)
	{
		RECT Clip{};
		return IntersectRect(&Clip, &Box, &Update) && RectVisible(DC, &Clip);
	};
	const int Save = SaveDC(DC);
	SetBkMode(DC, TRANSPARENT);
	const TCalendarPalette Palette(*this);
	CalendarFill(DC, Update, Palette.Get(GetBackgroundColor(), TSystemColor::Window));
	const COLORREF Text = Palette.Get(GetTextColor(), TSystemColor::WindowText);
	::SetTextColor(DC, Text);
	const auto HotFill = Palette.Get(GetHighlightColor(), TSystemColor::ControlFace);
	const auto Hot = Layout.ItemAt(Hover_);
	if (InClip(Hot))
		CalendarFill(DC, Hot, HotFill);
	if (InClip(Layout.Title))
	{
		const TCivilDateTime Shown(Display_);
		std::wstring Title;
		if (DisplayMode_ == TCalendarDisplayMode::Month)
			Title = Detail::Calendar::Format(Shown, false, L"MMMM yyyy");
		else if (DisplayMode_ == TCalendarDisplayMode::Year)
			Title = std::to_wstring(Display_.GetYear());
		else
		{
			const int Start = Display_.GetYear() - Display_.GetYear() % 10;
			Title = std::to_wstring(Start) + L" – " + std::to_wstring(Start + 9);
		}
		auto Bounds = Layout.Title;
		Bounds.left += 5;
		CalendarText(DC, Bounds, Title, DT_LEFT);
	}
	if (InClip(Layout.Previous))
		CalendarText(DC, Layout.Previous, L"‹");
	if (InClip(Layout.Next))
		CalendarText(DC, Layout.Next, L"›");
	if (Update.top < Layout.Top && Update.bottom > Layout.Title.bottom)
	{
		for (int I = 0; I < Layout.Columns; ++I)
		{
			const auto Cell = Layout.Cell(0, I);
			const RECT Label{ Cell.left, Layout.Title.bottom, Cell.right, Layout.Top };
			if (InClip(Label))
				CalendarText(DC, Label, GetWeekdayCaption(I));
		}
	}
	const auto SelectedFill = Palette.Get(GetSelectionColor(), TSystemColor::Highlight);
	const auto TodayFill = Palette.Get(GetTodayColor(), TSystemColor::Highlight);
	const auto SelectedText = Palette.Get(GetSelectionFontColor(), TSystemColor::HighlightText);
	const auto Today = Detail::LocalCivilSeed(GetMode()).GetDate();
	for (int R = 0; R < Layout.Rows; ++R)
	{
		for (int C = 0; C < Layout.Columns; ++C)
		{
			const auto Rect = Layout.Cell(R, C);
			if (!InClip(Rect))
				continue;
			const auto Day = GetCellDate(R, C);
			if (!Day)
				continue;
			const bool Selected = DisplayMode_ == TCalendarDisplayMode::Month && std::ranges::binary_search(Selected_, *Day);
			const bool IsToday = HighlightToday_ && DisplayMode_ == TCalendarDisplayMode::Month && *Day == Today;
			if (Selected || IsToday)
				CalendarFill(DC, Rect, Selected ? SelectedFill : TodayFill);
			const bool Adjacent = DisplayMode_ == TCalendarDisplayMode::Month && Day->GetMonth() != Display_.GetMonth();
			::SetTextColor(DC, Selected || IsToday ? SelectedText : Adjacent ? ::Dcl::SystemColor(COLOR_GRAYTEXT) : Text);
			CalendarText(DC, Rect, GetCellCaption(R, C));
			if (*Day == Display_ && GetFocus() == GetHandle())
				DrawFocusRect(DC, &Rect);
		}
	}
	RestoreDC(DC, Save);
}

bool TCalendarView::Input(const TCustomInput& V)
{
	if (GetMode() == TCreationMode::Design)
		return false;
	if (V.Kind == TCustomInputKind::PointerMove)
	{
		if (!Hover_)
		{
			TRACKMOUSEEVENT Track{ sizeof(Track), TME_LEAVE, GetHandle(), 0 };
			TrackMouseEvent(&Track);
		}
		ChangeCalendarHover(*this, Hover_, V.ClientPosition);
		return true;
	}
	if (V.Kind == TCustomInputKind::Wheel)
	{
		const auto Wheel = Detail::AccumulateScrollWheel(V.WheelDelta, WheelResidual_);
		WheelResidual_ = Wheel.Residual;
		if (Wheel.Notches)
			Navigate(-Wheel.Notches);
		return true;
	}
	if (V.Kind == TCustomInputKind::PointerDown && V.Button == TPointerButton::Left)
	{
		const TComponentRef<TCalendarView> Self(*this);
		if (!(GetWindowLongPtrW(GetAncestor(GetHandle(), GA_ROOT), GWL_EXSTYLE) & WS_EX_NOACTIVATE))
			SetFocus(GetHandle());
		if (!Self)
			return true;
		const POINT P{ V.ClientPosition.X, V.ClientPosition.Y };
		const TCalendarLayout Layout(*this);
		if (P.y < Layout.Title.bottom)
		{
			if (P.x >= Layout.Next.left)
				Navigate(1);
			else if (P.x >= Layout.Previous.left)
				Navigate(-1);
			else if (DisplayMode_ != TCalendarDisplayMode::Decade)
				SetDisplayMode(DisplayMode_ == TCalendarDisplayMode::Month ? TCalendarDisplayMode::Year : TCalendarDisplayMode::Decade);
			return true;
		}
		for (int Row = 0; Row < GetGridRows(); ++Row)
			for (int Col = 0; Col < GetGridColumns(); ++Col)
			{
				const auto Cell = Layout.Cell(Row, Col);
				if (PtInRect(&Cell, P))
				{
					const auto Day = GetCellDate(Row, Col);
					if (Day && V.Shift && DisplayMode_ == TCalendarDisplayMode::Month && SelectionMode_ == TCalendarSelectionMode::Multiple)
						SelectRange(*Day);
					else
						ActivateCell(Row, Col);
					return true;
				}
			}
		return true;
	}
	if (V.Kind != TCustomInputKind::KeyDown)
		return false;
	if (V.Key == VK_NEXT || V.Key == VK_PRIOR)
	{
		Navigate(V.Key == VK_NEXT ? 1 : -1);
		return true;
	}
	if (V.Key == VK_SPACE || V.Key == VK_RETURN)
	{
		if (DisplayMode_ == TCalendarDisplayMode::Month)
			SelectDate(Display_);
		else
			SetDisplayMode(DisplayMode_ == TCalendarDisplayMode::Year ? TCalendarDisplayMode::Month : TCalendarDisplayMode::Year);
		return true;
	}
	if (V.Control && V.Key == VK_UP)
	{
		SetDisplayMode(DisplayMode_ == TCalendarDisplayMode::Month ? TCalendarDisplayMode::Year : TCalendarDisplayMode::Decade);
		return true;
	}
	int Delta;
	switch (V.Key)
	{
		case VK_LEFT:
			Delta = -1;
			break;
		case VK_RIGHT:
			Delta = 1;
			break;
		case VK_UP:
			Delta = -GetGridColumns();
			break;
		case VK_DOWN:
			Delta = GetGridColumns();
			break;
		default:
			return false;
	}
	if (DisplayMode_ == TCalendarDisplayMode::Month)
		SetDisplayDate(Detail::Calendar::AddDays(Display_, Delta, GetMinYear(), GetMaxYear()));
	else
		SetDisplayDate(
			Detail::Calendar::AddMonths(Display_, Delta * (DisplayMode_ == TCalendarDisplayMode::Year ? 1 : 12), GetMinYear(), GetMaxYear()));
	return true;
}

bool TCalendarView::NativeMessage(UINT Message, WPARAM, LPARAM, LRESULT&)
{
	if (Message == WM_MOUSELEAVE && Hover_)
	{
		ChangeCalendarHover(*this, Hover_, {});
	}
	return false;
}
