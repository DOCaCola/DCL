struct TDataGridGeometry
{
	static int Rows(const TDrawGrid& C)
	{
		return C.GetRowCount();
	}

	static int Columns(const TDrawGrid& C)
	{
		return C.GetColCount();
	}

	static std::uint64_t Revision(const TDrawGrid& C)
	{
		return TGridPeerAccess::Revision(C);
	}

	static std::optional<TGridCoord> Hit(const TDrawGrid& C, TPixelPoint Point)
	{
		return C.CellAt(Point);
	}
};

using TDataGridParts = TGridParts<TDrawGrid, TDataGridGeometry>;

bool GridSelectionOperation(TAccessibleOperation Operation)
{
	return Operation == TAccessibleOperation::Select || Operation == TAccessibleOperation::AddToSelection ||
		Operation == TAccessibleOperation::RemoveFromSelection;
}

std::optional<TGridSelection> AccessibleGridSelection(const TDrawGrid& Grid, TGridCoord Cell, TAccessibleOperation Operation)
{
	const bool Rows = (Grid.GetOptions() & static_cast<unsigned>(TGridOption::RowSelect)) != 0;
	if (Operation == TAccessibleOperation::Select)
		return TGridSelection{ { Rows ? Grid.GetFixedCols() : Cell.Col, Cell.Row }, { Rows ? Grid.GetColCount() - 1 : Cell.Col, Cell.Row } };
	auto Result = Grid.GetSelection();
	const auto& A = Result.First;
	const auto& B = Result.Last;
	const bool Contains = Cell.Col >= A.Col && Cell.Col <= B.Col && Cell.Row >= A.Row && Cell.Row <= B.Row;
	const bool Add = Operation == TAccessibleOperation::AddToSelection;
	if (Contains == Add)
		return Result;
	if (!(Grid.GetOptions() & static_cast<unsigned>(TGridOption::RangeSelect)))
		return {};
	// One cell can change a rectangle only at the end of a single row or column.
	// In row-selection mode the unit is an entire data row.
	const auto ChangeEdge = [&](int& First, int& Last, int At)
	{
		if (Add && At == First - 1)
			--First;
		else if (Add && At == Last + 1)
			++Last;
		else if (!Add && First != Last && At == First)
			++First;
		else if (!Add && First != Last && At == Last)
			--Last;
		else
			return false;
		return true;
	};
	if (Rows || (A.Col == B.Col && Cell.Col == A.Col))
	{
		if (ChangeEdge(Result.First.Row, Result.Last.Row, Cell.Row))
			return Result;
	}
	else if (A.Row == B.Row && Cell.Row == A.Row && ChangeEdge(Result.First.Col, Result.Last.Col, Cell.Col))
		return Result;
	return {};
}

class TDataGridSourceAdapter final : public TGridPartAdapter<TDataGridParts>
{
public:
	using TGridPartAdapter::TGridPartAdapter;

	void ValidateRequest(const TNativeAccessiblePresentationSource& Source, const TAccessibleRequest& Request) const override
	{
		if (Request.Part && GridSelectionOperation(Request.Operation))
		{
			if (!AccessibleGridSelection(*Parts->Owner.Get(), Parts->Cell(Request.Part), Request.Operation))
				throw std::logic_error("The selected grid cells must form one nonempty rectangle.");
			return;
		}
		TGridPartAdapter::ValidateRequest(Source, Request);
	}
};

class TDrawGridPeer final : public TWinControlAccessiblePeer
{
public:
	explicit TDrawGridPeer(TDrawGrid& C)
		: TWinControlAccessiblePeer(C, TAccessibleRole::DataGrid, true, false)
		, Parts(std::make_shared<TDataGridParts>(C))
	{
		TNativeAccessibleSourceConfiguration Config;
		Config.Owner = Parts->Owner;
		Config.Adapter = std::make_shared<TDataGridSourceAdapter>(Parts);
		TNativeAccessibilityAccess::SourceConfiguration(C) = std::move(Config);
	}

	TAccessibleLookup FocusedPart(TAccessiblePartId Id) const override
	{
		auto& Grid = *Parts->Owner.Get();
		if (Id || !Grid.GetHandle() || GetFocus() != Grid.GetHandle())
			return { true, {} };
		return { true, Parts->Ref(Grid.GetRow(), Grid.GetCol()) };
	}

	TAccessibleLookup GridCell(TAccessiblePartId Id, int Row, int Column) const override
	{
		return Id ? TAccessibleLookup{} : TAccessibleLookup{ true, Parts->Ref(Row, Column) };
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		if (Id)
		{
			const auto P = Parts->Cell(Id);
			TAccessiblePatternSet Patterns{ TAccessiblePattern::Legacy, TAccessiblePattern::GridItem, TAccessiblePattern::TableItem };
			const auto& G = *Parts->Owner.Get();
			if (P.Row >= G.GetFixedRows() && P.Col >= G.GetFixedCols())
				Patterns.Add(TAccessiblePattern::SelectionItem);
			return Patterns;
		}
		auto Patterns = TWinControlAccessiblePeer::GetPatterns(0);
		Patterns.Add(TAccessiblePattern::Grid);
		Patterns.Add(TAccessiblePattern::Table);
		Patterns.Add(TAccessiblePattern::Selection);
		return Patterns;
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Id) const override
	{
		auto S = TWinControlAccessiblePeer::ReadState(0);
		auto& G = *Parts->Owner.Get();
		if (!Id)
		{
			S.Grid = TAccessibleGrid{ G.GetRowCount(), G.GetColCount() };
			S.TableOrder = TAccessibleTableOrder::RowMajor;
			S.SelectionPolicy = { (G.GetOptions() & static_cast<unsigned>(TGridOption::RangeSelect)) != 0, true };
			for (int R = 0; R < G.GetFixedRows(); ++R)
				for (int C = G.GetFixedCols(); C < G.GetColCount(); ++C)
					S.ColumnHeaders.push_back(Parts->Ref(R, C));
			for (int R = G.GetFixedRows(); R < G.GetRowCount(); ++R)
				for (int C = 0; C < G.GetFixedCols(); ++C)
					S.RowHeaders.push_back(Parts->Ref(R, C));
			return S;
		}
		const auto P = Parts->Cell(Id);
		bool Fixed = P.Col < G.GetFixedCols() || P.Row < G.GetFixedRows();
		S.Role = Fixed ? TAccessibleRole::HeaderItem : TAccessibleRole::DataItem;
		S.Name = TGridPeerAccess::Text(G, P);
		S.Value = S.Name;
		if (S.Name.empty())
			S.Name = L"Row " + std::to_wstring(P.Row + 1) + L", column " + std::to_wstring(P.Col + 1);
		S.GridItem = TAccessibleGridItem{ { Parts->Owner, 0 }, P.Row, P.Col, 1, 1 };
		if (!Fixed)
		{
			for (int R = 0; R < G.GetFixedRows(); ++R)
				S.ColumnHeaders.push_back(Parts->Ref(R, P.Col));
			for (int C = 0; C < G.GetFixedCols(); ++C)
				S.RowHeaders.push_back(Parts->Ref(P.Row, C));
		}
		const auto Sel = G.GetSelection();
		S.Selected = !Fixed && P.Col >= Sel.First.Col && P.Col <= Sel.Last.Col && P.Row >= Sel.First.Row && P.Row <= Sel.Last.Row;
		S.Focused = S.Focused && P == TGridCoord{ G.GetCol(), G.GetRow() };
		S.Focusable = false;
		auto Rect = G.CellRect(P);
		RECT Client{}, Visible{};
		GetClientRect(G.GetHandle(), &Client);
		S.Offscreen = S.Offscreen || !IntersectRect(&Visible, &Rect, &Client);
		if (S.Offscreen)
			S.Bounds = {};
		else
		{
			MapWindowPoints(G.GetHandle(), nullptr, reinterpret_cast<POINT*>(&Visible), 2);
			S.Bounds = { double(Visible.left), double(Visible.top), double(Visible.right - Visible.left), double(Visible.bottom - Visible.top) };
		}
		return S;
	}

	std::optional<TAccessibleReference> Parent(TAccessiblePartId Id) const override
	{
		if (!Id)
			return TWinControlAccessiblePeer::Parent(0);
		Parts->Cell(Id);
		return TAccessibleReference{ Parts->Owner, 0 };
	}

	std::vector<TAccessibleReference> Children(TAccessiblePartId Id) const override
	{
		if (Id)
		{
			Parts->Cell(Id);
			return {};
		}
		auto& G = *Parts->Owner.Get();
		std::vector<TAccessibleReference> Result;
		for (int R = 0; R < G.GetRowCount(); ++R)
			for (int C = 0; C < G.GetColCount(); ++C)
				Result.push_back(Parts->Ref(R, C));
		return Result;
	}

	std::vector<TAccessibleReference> Selection(TAccessiblePartId Id) const override
	{
		if (Id)
		{
			Parts->Cell(Id);
			return {};
		}
		const auto Range = Parts->Owner.Get()->GetSelection();
		std::vector<TAccessibleReference> Selected;
		for (int R = Range.First.Row; R <= Range.Last.Row; ++R)
			for (int C = Range.First.Col; C <= Range.Last.Col; ++C)
				Selected.push_back(Parts->Ref(R, C));
		return Selected;
	}

	void Execute(const TAccessibleRequest& Request) override
	{
		if (Request.Part && GridSelectionOperation(Request.Operation))
		{
			auto& G = *Parts->Owner.Get();
			const auto P = Parts->Cell(Request.Part);
			if (auto Range = AccessibleGridSelection(G, P, Request.Operation))
				TGridPeerAccess::Select(G, P, *Range, Request.Operation);
			return;
		}
		TWinControlAccessiblePeer::Execute(Request);
	}

private:
	std::shared_ptr<TDataGridParts> Parts;
};
