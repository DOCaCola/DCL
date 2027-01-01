struct TCalendarGrid
{
	HWND Window{};
	std::uint64_t Native{}, Period{};
	unsigned View{};
	int Count{}, PanelsPerRow{ 1 }, FirstYear{}, FirstMonth{}, FirstDay{}, WeekStart{};
	bool operator==(const TCalendarGrid&) const = default;

	int PanelColumns() const
	{
		return View == MCMV_MONTH ? 7 : 4;
	}

	int Columns() const
	{
		return PanelsPerRow * PanelColumns();
	}

	int RowsPerPanel() const
	{
		return View == MCMV_MONTH ? 6 : 3;
	}

	int Rows() const
	{
		return RowsPerPanel() * ((Count + PanelsPerRow - 1) / PanelsPerRow);
	}
};

struct TCalendarCell
{
	RECT Bounds{};
	SYSTEMTIME Start{}, End{};
	std::wstring Name;
	bool Selected{};
};

class TCalendarCellMap
{
public:
	explicit TCalendarCellMap(TMonthCalendar& C)
		: Owner(C)
	{
	}

	TComponentRef<TMonthCalendar> Owner;
	TCalendarGrid Grid;
	TAccessiblePartId First = 1;

	void Sync()
	{
		auto* C = Owner.Get();
		if (!C)
			throw std::out_of_range("Calendar is unavailable.");
		TCalendarGrid Next;
		Next.Window = C->GetHandle();
		Next.Native = TNativeAccessibilityAccess::Generation(*C);
		Next.Period = TCalendarAccess::Period(*C);
		const auto Query = [&](UINT Msg, LPARAM Param = 0)
		{
			const auto Result = SendMessageW(Next.Window, Msg, 0, Param);
			if (!Owner || C->GetHandle() != Next.Window || TNativeAccessibilityAccess::Generation(*C) != Next.Native ||
				TCalendarAccess::Period(*C) != Next.Period)
				throw std::out_of_range("Calendar grid changed during readback.");
			return Result;
		};
		if (Next.Window && C->GetMode() == TCreationMode::Runtime)
		{
			Next.View = static_cast<unsigned>(Query(MCM_GETCURRENTVIEW));
			Next.Count = static_cast<int>(Query(MCM_GETCALENDARCOUNT));
			Next.WeekStart = LOWORD(Query(MCM_GETFIRSTDAYOFWEEK));
			if (Next.Count > 1)
			{
				MCGRIDINFO Panel{ sizeof(Panel) };
				Panel.dwPart = MCGIP_CALENDAR;
				Panel.dwFlags = MCGIF_RECT;
				if (!Query(MCM_GETCALENDARGRIDINFO, reinterpret_cast<LPARAM>(&Panel)))
					throw std::out_of_range("Calendar panel is unavailable.");
				const auto Top = Panel.rc.top;
				for (Panel.iCalendar = 1; Panel.iCalendar < Next.Count; ++Panel.iCalendar)
				{
					if (!Query(MCM_GETCALENDARGRIDINFO, reinterpret_cast<LPARAM>(&Panel)))
						throw std::out_of_range("Calendar panel is unavailable.");
					if (Panel.rc.top != Top)
						break;
					++Next.PanelsPerRow;
				}
			}
			SYSTEMTIME Span[2]{};
			if (Query(MCM_GETMONTHRANGE, reinterpret_cast<LPARAM>(Span)))
			{
				Next.FirstYear = Span[0].wYear;
				Next.FirstMonth = Span[0].wMonth;
				Next.FirstDay = Span[0].wDay;
			}
		}
		if (!Owner || C->GetHandle() != Next.Window || TNativeAccessibilityAccess::Generation(*C) != Next.Native ||
			TCalendarAccess::Period(*C) != Next.Period)
			throw std::out_of_range("Calendar grid changed during readback.");
		if (Next != Grid)
		{
			const auto Slots = static_cast<std::size_t>(Next.Rows()) * Next.Columns();
			TAccessiblePartId Start = 0;
			for (std::size_t I = 0; I < Slots; ++I)
			{
				const auto Part = TAccessibilityAccess::NewPartId(*C);
				if (!I)
					Start = Part;
			}
			First = Start;
			Grid = Next;
		}
	}

	bool Contains(TAccessiblePartId Id) const
	{
		return Id >= First && Id - First < static_cast<TAccessiblePartId>(Grid.Rows()) * Grid.Columns();
	}

	TAccessiblePartId Part(int Row, int Col) const
	{
		if (Row < 0 || Row >= Grid.Rows() || Col < 0 || Col >= Grid.Columns())
			throw std::invalid_argument("Invalid calendar coordinates.");
		return First + static_cast<TAccessiblePartId>(Row) * Grid.Columns() + Col;
	}

	std::pair<int, int> Coordinates(TAccessiblePartId Id) const
	{
		if (!Contains(Id))
			throw std::out_of_range("Calendar cell has retired.");
		return { static_cast<int>((Id - First) / Grid.Columns()), static_cast<int>((Id - First) % Grid.Columns()) };
	}

	std::optional<TCalendarCell> Cell(TAccessiblePartId Id)
	{
		const auto [Row, Col] = Coordinates(Id);
		MCGRIDINFO Info{ sizeof(Info) };
		Info.dwPart = MCGIP_CALENDARCELL;
		Info.dwFlags = MCGIF_DATE | MCGIF_NAME | MCGIF_RECT;
		Info.iCalendar = (Row / Grid.RowsPerPanel()) * Grid.PanelsPerRow + Col / Grid.PanelColumns();
		if (Info.iCalendar >= Grid.Count)
			return {};
		Info.iRow = Row % Grid.RowsPerPanel();
		Info.iCol = Col % Grid.PanelColumns();
		wchar_t Name[128]{};
		Info.pszName = Name;
		Info.cchName = std::size(Name);
		const auto Present = SendMessageW(Grid.Window, MCM_GETCALENDARGRIDINFO, 0, reinterpret_cast<LPARAM>(&Info));
		if (!Owner || Owner.Get()->GetHandle() != Grid.Window || TNativeAccessibilityAccess::Generation(*Owner.Get()) != Grid.Native ||
			TCalendarAccess::Period(*Owner.Get()) != Grid.Period)
			throw std::out_of_range("Calendar cell changed during readback.");
		if (!Present || !Name[0] || IsRectEmpty(&Info.rc))
			return {};
		return TCalendarCell{ Info.rc, Info.stStart, Info.stEnd, Name, Info.bSelected != FALSE };
	}

	TCalendarCell Require(TAccessiblePartId Id)
	{
		auto Value = Cell(Id);
		if (!Value)
			throw std::out_of_range("Calendar cell is absent.");
		return std::move(*Value);
	}
};

std::pair<TCivilDate, TCivilDate> CalendarAccessibleSelection(const TMonthCalendar& C, const TCalendarCell& Cell, TAccessibleOperation Operation)
{
	const TCivilDate D{ Cell.Start.wYear, Cell.Start.wMonth, Cell.Start.wDay };
	auto Start = C.GetDate(), End = C.GetEndDate();
	if (Operation == TAccessibleOperation::Select)
		Start = End = D;
	else if (Operation == TAccessibleOperation::AddToSelection && C.GetMultiSelect())
	{
		Start = std::min(Start, D);
		End = std::max(End, D);
	}
	else if (Operation == TAccessibleOperation::RemoveFromSelection && C.GetMultiSelect())
	{
		if (D < Start || D > End)
			return { Start, End };
		if (Start == End || (D != Start && D != End))
			throw std::logic_error("Calendar requires a contiguous nonempty selection.");
		const std::chrono::sys_days Day{ std::chrono::year{ D.GetYear() } / D.GetMonth() / D.GetDay() };
		const std::chrono::year_month_day V{ Day + std::chrono::days{ D == Start ? 1 : -1 } };
		(D == Start ? Start : End) = TCivilDate{ int(V.year()), int(unsigned(V.month())), int(unsigned(V.day())) };
	}
	else
		throw std::logic_error("Unsupported calendar selection operation.");
	if (Start < C.GetMinDate() || End > C.GetMaxDate())
		throw std::invalid_argument("Day outside calendar bounds.");
	const auto Serial = [](TCivilDate V)
	{
		return std::chrono::sys_days{ std::chrono::year{ V.GetYear() } / V.GetMonth() / V.GetDay() };
	};
	if (Serial(End) - Serial(Start) >= std::chrono::days{ C.GetMaxSelectRange() })
		throw std::invalid_argument("Selection exceeds MaxSelectRange.");
	return { Start, End };
}

class TCalendarSourceAdapter final : public TNativeAccessibleSourceAdapter
{
public:
	explicit TCalendarSourceAdapter(std::shared_ptr<TCalendarCellMap> Cells)
		: Cells_(std::move(Cells))
	{
	}

	bool Current(const TNativeAccessiblePresentationSource& Source) const override
	{
		if (!Cells_->Owner || !TNativeAccessibleSourceAdapter::Current(Source))
			return false;
		if (!Source.RootPart)
			return true;
		Cells_->Sync();
		return Cells_->Contains(Source.RootPart) && Cells_->Cell(Source.RootPart).has_value();
	}

	bool LocalMember(const TNativeAccessiblePresentationSource& Source, const TAccessibleReference& Ref) const override
	{
		return Ref.Owner.GetIdentity() == Cells_->Owner.GetIdentity() && Ref.Part == Source.RootPart;
	}

	void ValidateRequest(const TNativeAccessiblePresentationSource& Source, const TAccessibleRequest& R) const override
	{
		if (R.Operation == TAccessibleOperation::Select || R.Operation == TAccessibleOperation::AddToSelection ||
			R.Operation == TAccessibleOperation::RemoveFromSelection)
		{
			Cells_->Sync();
			const auto Cell = Cells_->Require(R.Part);
			if (Cells_->Grid.View != MCMV_MONTH)
				throw std::logic_error("Selection is unavailable in this calendar view.");
			(void)CalendarAccessibleSelection(*Cells_->Owner.Get(), Cell, R.Operation);
		}
		else
			TNativeAccessibleSourceAdapter::ValidateRequest(Source, R);
	}

	TNativeAccessiblePresentationReference Resolve(const TNativeAccessiblePresentationSource& S, const TAccessibleReference& Ref) const override
	{
		if (Ref.Owner.GetIdentity() != Cells_->Owner.GetIdentity())
			return TNativeAccessibleSourceAdapter::Resolve(S, Ref);
		const auto Root = S.FragmentRootSource();
		if (!Root || !Root->Current())
			throw std::out_of_range("Calendar root has retired.");
		if (!Ref.Part)
			return { Root, 0 };
		Cells_->Sync();
		Cells_->Require(Ref.Part);
		return { TNativeAccessibilityAccess::ChildSource(*Root, Ref, Ref.Part, Root->Adapter), Ref.Part };
	}

	std::optional<TNativeAccessiblePresentationReference> GridTarget(
		const TNativeAccessiblePresentationSource& S, TAccessiblePartId Id, int Row, int Column) const override
	{
		if (Id)
			throw std::invalid_argument("Only the calendar root has a grid.");
		Cells_->Sync();
		const auto Part = Cells_->Part(Row, Column);
		if (!Cells_->Cell(Part))
			return {};
		return Resolve(S, { Cells_->Owner, Part });
	}

	std::optional<TNativeAccessiblePresentationReference> HitTarget(
		const TNativeAccessiblePresentationSource& S, TAccessiblePartId Id, double X, double Y) const override
	{
		if (!Id)
		{
			Cells_->Sync();
			const auto& G = Cells_->Grid;
			MCHITTESTINFO Hit{ sizeof(Hit) };
			Hit.pt = { static_cast<LONG>(X), static_cast<LONG>(Y) };
			if (ScreenToClient(G.Window, &Hit.pt))
			{
				SendMessageW(G.Window, MCM_HITTEST, 0, reinterpret_cast<LPARAM>(&Hit));
				if ((Hit.uHit & MCHT_CALENDARDATE) == MCHT_CALENDARDATE && Hit.iOffset >= 0 && Hit.iOffset < G.Count && Hit.iRow >= 0 &&
					Hit.iRow < G.RowsPerPanel() && Hit.iCol >= 0 && Hit.iCol < G.PanelColumns())
				{
					const auto Part = Cells_->Part(
						(Hit.iOffset / G.PanelsPerRow) * G.RowsPerPanel() + Hit.iRow, (Hit.iOffset % G.PanelsPerRow) * G.PanelColumns() + Hit.iCol);
					const auto Cell = Cells_->Cell(Part);
					if (Cell && PtInRect(&Cell->Bounds, Hit.pt))
						return Resolve(S, { Cells_->Owner, Part });
				}
			}
		}
		return TNativeAccessibleSourceAdapter::HitTarget(S, Id, X, Y);
	}

private:
	std::shared_ptr<TCalendarCellMap> Cells_;
};

class TCalendarPeer final : public TWinControlAccessiblePeer
{
public:
	explicit TCalendarPeer(TMonthCalendar& C)
		: TWinControlAccessiblePeer(C, TAccessibleRole::Calendar, true, false)
		, Cells_(std::make_shared<TCalendarCellMap>(C))
	{
		TNativeAccessibleSourceConfiguration Config;
		Config.Owner = Cells_->Owner;
		Config.Adapter = std::make_shared<const TCalendarSourceAdapter>(Cells_);
		TNativeAccessibilityAccess::SourceConfiguration(C) = std::move(Config);
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		if (Id)
		{
			Cells_->Sync();
			(void)Cells_->Coordinates(Id);
			return { TAccessiblePattern::Legacy, TAccessiblePattern::GridItem,
				Cells_->Grid.View == MCMV_MONTH ? TAccessiblePattern::SelectionItem : TAccessiblePattern::Invoke };
		}
		auto Patterns = TWinControlAccessiblePeer::GetPatterns(0);
		if (GetControl(0).GetMode() == TCreationMode::Runtime)
		{
			Patterns.Add(TAccessiblePattern::Grid);
			Patterns.Add(TAccessiblePattern::Selection);
		}
		return Patterns;
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Id) const override
	{
		auto S = TWinControlAccessiblePeer::ReadState(0);
		auto& C = static_cast<TMonthCalendar&>(GetControl(0));
		Cells_->Sync();
		const auto& G = Cells_->Grid;
		if (!Id)
		{
			if (C.GetMode() == TCreationMode::Runtime)
			{
				S.Grid = TAccessibleGrid{ G.Rows(), G.Columns() };
				S.SelectionPolicy = { C.GetMultiSelect(), true };
				S.Value = Wide(FormatCivilValue(C.GetDate()));
				if (C.GetEndDate() != C.GetDate())
					S.Value += L" / " + Wide(FormatCivilValue(C.GetEndDate()));
			}
			return S;
		}
		const auto Cell = Cells_->Require(Id);
		const auto [Row, Col] = Cells_->Coordinates(Id);
		S.Role = TAccessibleRole::DataItem;
		S.Name = Cell.Name;
		S.Value.clear();
		S.Description.clear();
		S.AccessKey.clear();
		S.Focusable = false;
		S.Focused = false;
		S.Selected = Cell.Selected;
		S.GridItem = TAccessibleGridItem{ { Cells_->Owner, 0 }, Row, Col, 1, 1 };
		if (G.View == MCMV_MONTH)
		{
			if (Cell.Start.wYear < 1753 || Cell.Start.wYear > 9998)
				S.Enabled = false;
			else
			{
				const TCivilDate D{ Cell.Start.wYear, Cell.Start.wMonth, Cell.Start.wDay };
				S.Enabled = S.Enabled && D >= C.GetMinDate() && D <= C.GetMaxDate();
				S.Selected = D >= C.GetDate() && D <= C.GetEndDate();
			}
		}
		auto Bounds = Cell.Bounds;
		POINT Origin{};
		RequireGeometry(ClientToScreen(G.Window, &Origin), "ClientToScreen calendar cell");
		OffsetRect(&Bounds, Origin.x, Origin.y);
		RECT Visible{},
			Host{ static_cast<LONG>(S.Bounds.X), static_cast<LONG>(S.Bounds.Y), static_cast<LONG>(S.Bounds.X + S.Bounds.Width),
				static_cast<LONG>(S.Bounds.Y + S.Bounds.Height) };
		IntersectRect(&Visible, &Bounds, &Host);
		S.Offscreen = S.Offscreen || IsRectEmpty(&Visible);
		S.Bounds = S.Offscreen ? TAccessibleBounds{}
							   : TAccessibleBounds{ double(Visible.left), double(Visible.top), double(Visible.right - Visible.left),
									 double(Visible.bottom - Visible.top) };
		return S;
	}

	std::vector<TAccessibleReference> Children(TAccessiblePartId Id) const override
	{
		Cells_->Sync();
		if (Id)
		{
			Cells_->Require(Id);
			return {};
		}
		auto Result = TWinControlAccessiblePeer::Children(0);
		for (int Row = 0; Row < Cells_->Grid.Rows(); ++Row)
			for (int Col = 0; Col < Cells_->Grid.Columns(); ++Col)
			{
				const auto Part = Cells_->Part(Row, Col);
				if (Cells_->Cell(Part))
					Result.push_back({ Cells_->Owner, Part });
			}
		return Result;
	}

	std::optional<TAccessibleReference> Parent(TAccessiblePartId Id) const override
	{
		if (!Id)
			return TWinControlAccessiblePeer::Parent(0);
		Cells_->Sync();
		Cells_->Require(Id);
		return TAccessibleReference{ Cells_->Owner, 0 };
	}

	std::vector<TAccessibleReference> Selection(TAccessiblePartId Id) const override
	{
		if (Id)
		{
			Cells_->Sync();
			Cells_->Require(Id);
			return {};
		}
		auto Items = Children(0);
		std::erase_if(Items,
			[&](const auto& I)
			{
				return !I.Part || !Read(I.Part).Selected;
			});
		return Items;
	}

	void Execute(const TAccessibleRequest& R) override
	{
		if (!R.Part)
		{
			TWinControlAccessiblePeer::Execute(R);
			return;
		}
		auto& C = static_cast<TMonthCalendar&>(GetControl(0));
		if (!TNativeAccessibilityAccess::InputAllowed(C) || !Read(R.Part).Enabled)
			throw std::logic_error("Calendar cell input is unavailable.");
		const auto Cell = Cells_->Require(R.Part);
		const auto G = Cells_->Grid;
		if (G.View != MCMV_MONTH && R.Operation == TAccessibleOperation::Invoke)
		{
			const auto Point = MAKELPARAM((Cell.Bounds.left + Cell.Bounds.right) / 2, (Cell.Bounds.top + Cell.Bounds.bottom) / 2);
			const TComponentRef<TMonthCalendar> Self(C);
			SendMessageW(G.Window, WM_LBUTTONDOWN, MK_LBUTTON, Point);
			if (Self && C.GetHandle() == G.Window && TNativeAccessibilityAccess::Generation(C) == G.Native)
				SendMessageW(G.Window, WM_LBUTTONUP, 0, Point);
			return;
		}
		if (G.View != MCMV_MONTH)
			throw std::logic_error("Calendar period only supports invocation.");
		const auto [Start, End] = CalendarAccessibleSelection(C, Cell, R.Operation);
		TCalendarAccess::Select(C, Start, End, true, true);
	}

private:
	std::shared_ptr<TCalendarCellMap> Cells_;
};
