struct TCalendarViewGeometry
{
	static int Rows(const TCalendarView& C)
	{
		return C.GetGridRows();
	}

	static int Columns(const TCalendarView& C)
	{
		return C.GetGridColumns();
	}

	static std::uint64_t Revision(const TCalendarView& C)
	{
		const auto D = C.GetDisplayDate();
		std::uint64_t Page = C.GetDisplayMode() == TCalendarDisplayMode::Decade ? D.GetYear() / 10 : D.GetYear();
		if (C.GetDisplayMode() == TCalendarDisplayMode::Month)
			Page = (Page * 12 + D.GetMonth()) * 7 + static_cast<unsigned>(C.GetFirstDayOfWeek());
		return Page * 4 + static_cast<unsigned>(C.GetDisplayMode());
	}

	static std::optional<TGridCoord> Hit(const TCalendarView& C, TPixelPoint P)
	{
		const POINT Point{ P.X, P.Y };
		for (int Row = 0; Row < Rows(C); ++Row)
			for (int Col = 0; Col < Columns(C); ++Col)
			{
				const auto R = C.GetCellBounds(Row, Col);
				if (PtInRect(&R, Point))
					return TGridCoord{ Col, Row };
			}
		return {};
	}
};

class TCalendarViewPeer final : public TWinControlAccessiblePeer
{
	using TParts = TGridParts<TCalendarView, TCalendarViewGeometry>;
	std::shared_ptr<TParts> Parts;

public:
	explicit TCalendarViewPeer(TCalendarView& C)
		: TWinControlAccessiblePeer(C, TAccessibleRole::Calendar, true, false)
		, Parts(std::make_shared<TParts>(C))
	{
		TNativeAccessibleSourceConfiguration Config;
		Config.Owner = Parts->Owner;
		Config.Adapter = std::make_shared<TGridPartAdapter<TParts>>(Parts);
		TNativeAccessibilityAccess::SourceConfiguration(C) = std::move(Config);
	}

	TAccessibleLookup FocusedPart(TAccessiblePartId) const override
	{
		return { true, {} };
	}

	TAccessibleLookup GridCell(TAccessiblePartId Id, int Row, int Column) const override
	{
		return Id ? TAccessibleLookup{} : TAccessibleLookup{ true, Parts->Ref(Row, Column) };
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		const auto& C = *Parts->Owner.Get();
		const bool Days = C.DisplayMode == TCalendarDisplayMode::Month;
		const bool Selectable = Days && C.SelectionMode != TCalendarSelectionMode::None;
		if (Id)
		{
			(void)Parts->Cell(Id);
			TAccessiblePatternSet Patterns{ TAccessiblePattern::Legacy, TAccessiblePattern::GridItem };
			if (Selectable)
				Patterns.Add(TAccessiblePattern::SelectionItem);
			else if (!Days)
				Patterns.Add(TAccessiblePattern::Invoke);
			return Patterns;
		}
		auto Patterns = TWinControlAccessiblePeer::GetPatterns(0);
		Patterns.Add(TAccessiblePattern::Grid);
		if (Selectable)
			Patterns.Add(TAccessiblePattern::Selection);
		return Patterns;
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Id) const override
	{
		auto S = TWinControlAccessiblePeer::ReadState(0);
		auto& C = *Parts->Owner.Get();
		const bool Days = C.DisplayMode == TCalendarDisplayMode::Month;
		const bool Selectable = Days && C.SelectionMode != TCalendarSelectionMode::None;
		if (!Id)
		{
			S.Grid = TAccessibleGrid{ C.GetGridRows(), C.GetGridColumns() };
			if (Selectable)
			{
				S.SelectionPolicy = { C.SelectionMode == TCalendarSelectionMode::Multiple, false };
			}
			return S;
		}
		const auto P = Parts->Cell(Id);
		const auto D = C.GetCellDate(P.Row, P.Col);
		S.Role = TAccessibleRole::DataItem;
		S.GridItem = TAccessibleGridItem{ { Parts->Owner, 0 }, P.Row, P.Col, 1, 1 };
		S.Enabled = S.Enabled && D.has_value();
		S.Name = Days && D ? Wide(FormatCivilValue(*D)) : C.GetCellCaption(P.Row, P.Col);
		S.Value.clear();
		S.Description.clear();
		S.AccessKey.clear();
		S.Focusable = false;
		S.Focused = false;
		S.Selected = Selectable && D && std::ranges::binary_search(C.GetSelectedDates(), *D);
		auto R = C.GetCellBounds(P.Row, P.Col);
		if (S.Offscreen || IsRectEmpty(&R))
			S.Bounds = {};
		else
		{
			MapWindowPoints(C.GetHandle(), nullptr, reinterpret_cast<POINT*>(&R), 2);
			S.Bounds = { double(R.left), double(R.top), double(R.right - R.left), double(R.bottom - R.top) };
		}
		return S;
	}

	std::vector<TAccessibleReference> Children(TAccessiblePartId Id) const override
	{
		if (Id)
		{
			(void)Parts->Cell(Id);
			return {};
		}
		auto& C = *Parts->Owner.Get();
		std::vector<TAccessibleReference> Items;
		for (int Row = 0; Row < C.GetGridRows(); ++Row)
			for (int Col = 0; Col < C.GetGridColumns(); ++Col)
				Items.push_back(Parts->Ref(Row, Col));
		return Items;
	}

	std::optional<TAccessibleReference> Parent(TAccessiblePartId Id) const override
	{
		if (!Id)
			return TWinControlAccessiblePeer::Parent(0);
		(void)Parts->Cell(Id);
		return TAccessibleReference{ Parts->Owner, 0 };
	}

	std::vector<TAccessibleReference> Selection(TAccessiblePartId Id) const override
	{
		if (Id)
		{
			(void)Parts->Cell(Id);
			return {};
		}
		auto Items = Children(0);
		std::erase_if(Items,
			[&](const auto& Item)
			{
				return !Read(Item.Part).Selected;
			});
		return Items;
	}

	void Execute(const TAccessibleRequest& Request) override
	{
		if (!Request.Part)
		{
			TWinControlAccessiblePeer::Execute(Request);
			return;
		}
		auto& C = *Parts->Owner.Get();
		const auto Cell = Parts->Cell(Request.Part);
		if (!TNativeAccessibilityAccess::InputAllowed(C) || !Read(Request.Part).Enabled)
			throw std::logic_error("Calendar cell input is unavailable.");
		const auto Day = *C.GetCellDate(Cell.Row, Cell.Col);
		if (C.DisplayMode != TCalendarDisplayMode::Month && Request.Operation == TAccessibleOperation::Invoke)
		{
			C.ActivateCell(Cell.Row, Cell.Col);
			return;
		}
		if (C.DisplayMode != TCalendarDisplayMode::Month || C.SelectionMode == TCalendarSelectionMode::None)
			throw std::logic_error("Calendar cell does not support selection.");
		if (Request.Operation == TAccessibleOperation::Select)
		{
			C.SetDate(Day);
			return;
		}
		const bool Selected = Read(Request.Part).Selected;
		if (Request.Operation == TAccessibleOperation::AddToSelection)
		{
			if (!Selected)
			{
				if (C.SelectionMode == TCalendarSelectionMode::Single && !C.GetSelectedDates().empty())
					throw std::logic_error("The calendar allows a single selected date.");
				C.SelectDate(Day);
			}
			return;
		}
		if (Request.Operation == TAccessibleOperation::RemoveFromSelection)
		{
			if (Selected)
				C.SelectDate(Day);
			return;
		}
		throw std::logic_error("Unsupported calendar cell operation.");
	}
};
