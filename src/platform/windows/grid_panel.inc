TGridPanel::TGridPanel(TConstructionKey Key)
	: TPanel(Key)
{
}

const TGridTracks& TGridPanel::GetRowCollection() const
{
	GetContext().CheckThread();
	return Rows_;
}

const TGridTracks& TGridPanel::GetColumnCollection() const
{
	GetContext().CheckThread();
	return Columns_;
}

namespace
{
	Detail::TGridDimensions GridDimensions(const TGridTracks& Columns, const TGridTracks& Rows)
	{
		return { static_cast<int>(Columns.GetCount()), static_cast<int>(Rows.GetCount()) };
	}

	std::vector<TGridCell> OccupiedCells(const TGridPanel& Panel, const TControl* Except = nullptr)
	{
		std::vector<TGridCell> Cells;
		for (std::size_t I = 0; I < Panel.GetControlCount(); ++I)
		{
			const auto& Child = Panel.GetControl(I);
			if (&Child != Except)
				Cells.push_back(Panel.GetCell(Child));
		}
		return Cells;
	}

	bool TracksFit(const TGridPanel& Panel, const TGridTracks& Columns, const TGridTracks& Rows)
	{
		const auto Size = GridDimensions(Columns, Rows);
		for (std::size_t I = 0; I < Panel.GetControlCount(); ++I)
		{
			if (!Size.Contains(Panel.GetCell(Panel.GetControl(I))))
				return false;
		}
		return true;
	}

	bool ColumnsFit(const TGridPanel& Panel, const TGridTracks& Columns)
	{
		return TracksFit(Panel, Columns, Panel.GetRowCollection());
	}

	bool RowsFit(const TGridPanel& Panel, const TGridTracks& Rows)
	{
		return TracksFit(Panel, Panel.GetColumnCollection(), Rows);
	}
} // namespace

void TGridPanel::SetRowCollection(const TGridTracks& Value)
{
	CheckMutable();
	ValidateGridTracks(Value);
	if (!RowsFit(*this, Value))
		throw std::invalid_argument("An occupied grid cell extends beyond the rows.");
	Detail::ChangePanelValue<TGridPanel, &TGridPanel::Rows_>(*this, Value);
}

void TGridPanel::SetColumnCollection(const TGridTracks& Value)
{
	CheckMutable();
	ValidateGridTracks(Value);
	if (!ColumnsFit(*this, Value))
		throw std::invalid_argument("An occupied grid cell extends beyond the columns.");
	Detail::ChangePanelValue<TGridPanel, &TGridPanel::Columns_>(*this, Value);
}

TGridExpandStyle TGridPanel::GetExpandStyle() const
{
	GetContext().CheckThread();
	return Expand_;
}

void TGridPanel::SetExpandStyle(TGridExpandStyle Value)
{
	CheckMutable();
	if (static_cast<unsigned>(Value) > 2)
		throw std::invalid_argument("Unknown grid expansion style.");
	Detail::ChangePanelValue<TGridPanel, &TGridPanel::Expand_>(*this, Value);
}

TGridCell TGridPanel::GetCell(const TControl& Child) const
{
	if (Child.GetParent() != this)
		throw std::invalid_argument("The control must be a child of this grid.");
	return Child.GridCell_.value();
}

void TGridPanel::SetCell(TControl& Child, TGridCell Value)
{
	CheckMutable();
	if (GetCell(Child) == Value)
		return;
	if (!Detail::CellAvailable(GridDimensions(Columns_, Rows_), Value, OccupiedCells(*this, &Child)))
		throw std::invalid_argument("Grid cell overlaps another child or exceeds the tracks.");
	auto Plan = Detail::TLayoutAccess::PrepareChange(*this);
	Plan.Install();
	Child.GridCell_ = Value;
	Detail::TLayoutAccess::ChangePublished(*this);
}

void TGridPanel::PrepareChildPlacement(const TControl& Child, Detail::TChildPlacement& Placement) const
{
	auto Size = GridDimensions(Columns_, Rows_);
	const auto Cell = Detail::PlaceGridCell(Size, Expand_, Child.GridCell_.value_or(TGridCell{}), OccupiedCells(*this));
	Placement.Columns = Detail::ExtendGridTracks(Columns_, Size.Columns);
	Placement.Rows = Detail::ExtendGridTracks(Rows_, Size.Rows);
	Placement.Cell = Cell;
}

void TGridPanel::ApplyChildPlacement(const Detail::TChildPlacement& Placement)
{
	Columns_ = *Placement.Columns;
	Rows_ = *Placement.Rows;
}

namespace
{
	TGridPanel* GridParent(const TControl& Child)
	{
		auto* Parent = Child.GetParent();
		return Parent && Parent->GetClassIdentity().IsA(TGridPanel::StaticIdentity()) ? static_cast<TGridPanel*>(Parent) : nullptr;
	}
}

void TGridPanel::ApplyPlacement(TControl& Child, TGridCell Cell)
{
	if (auto* Panel = GridParent(Child))
	{
		Panel->SetCell(Child, Cell);
	}
	else if (Child.IsLoading() && !Child.GetParent())
	{
		Child.GridCell_ = Cell;
	}
	else
	{
		throw std::invalid_argument("Grid placement requires a grid parent.");
	}
}

const TClassIdentity& TGridPanel::StaticIdentity()
{
	static const TClassIdentity Identity("TGridPanel", &TPanel::StaticIdentity(),
		[]
		{
			auto Traits = TPanel::StaticIdentity().GetTraits();
			Traits.Layout = { 63, true, true, true, true };
			return Traits;
		}());
	return Identity;
}

const TClassIdentity& TGridPanel::GetClassIdentity() const
{
	return StaticIdentity();
}

struct TGridPanel::TCellWrite final : TPreparedPropertyWrite
{
	TComponentRef<TGridPanel> Panel;
	TComponentRef<TControl> Child;
	TGridCell Before, After;
	Detail::TLayoutAccess::TPreparedChange Layout;

	TCellWrite(TGridPanel& Grid, TControl& Target, TGridCell Cell)
		: Panel(Grid)
		, Child(Target)
		, Before(Grid.GetCell(Target))
		, After(Cell)
		, Layout(Detail::TLayoutAccess::PrepareChange(Grid))
	{
		if (!Available())
			throw std::invalid_argument("Grid cell overlaps another child or exceeds the tracks.");
	}

	bool Available() const
	{
		const auto& Grid = *Panel.Get();
		if (!GridDimensions(Grid.Columns_, Grid.Rows_).Contains(After))
			return false;
		for (std::size_t I = 0; I < Grid.GetControlCount(); ++I)
		{
			const auto& Other = Grid.GetControl(I);
			if (&Other != Child.Get() && Detail::CellsOverlap(Grid.GetCell(Other), After))
				return false;
		}
		return true;
	}

	bool IsCurrent() const override
	{
		return Panel && Child && Child.Get()->GetParent() == Panel.Get() && Panel.Get()->GetCell(*Child.Get()) == Before && Layout.IsCurrent() &&
			Available();
	}

	void Publish() noexcept override
	{
		Layout.Install();
		Child.Get()->GridCell_ = After;
	}

	void Complete() override
	{
		if (Panel)
			Detail::TLayoutAccess::ChangePublished(*Panel.Get());
	}

	static std::unique_ptr<TPreparedPropertyWrite> Prepare(
		TComponent& Target, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
	{
		auto& Child = Detail::DescriptorReceiver<TControl>(Target);
		auto* Grid = GridParent(Child);
		if (!Grid)
			throw std::invalid_argument("Grid placement requires a grid parent.");
		const auto Read = [&](std::size_t I)
		{
			return Detail::CheckedIntegerCast<int>(std::get<std::int64_t>(Values[I]));
		};
		return std::make_unique<TCellWrite>(*Grid, Child, TGridCell{ Read(0), Read(1), Read(2), Read(3) });
	}
};

std::vector<TPropertyAssignment> TGridPanel::SaveChildPlacement(const TControl& Child) const
{
	const auto Cell = GetCell(Child);
	return { { "Column", std::int64_t{ Cell.Column } }, { "Row", std::int64_t{ Cell.Row } }, { "ColumnSpan", std::int64_t{ Cell.ColumnSpan } },
		{ "RowSpan", std::int64_t{ Cell.RowSpan } } };
}

void TGridPanel::RestoreChildPlacement(TControl& Child, std::span<const TPropertyAssignment> Placement)
{
	const auto Coordinate = [&](std::size_t Index)
	{
		return static_cast<int>(std::get<std::int64_t>(Placement[Index].Value));
	};
	SetCell(Child, { Coordinate(0), Coordinate(1), Coordinate(2), Coordinate(3) });
}

const TClassDescriptor& TGridPanel::ChildPlacement()
{
	static const TClassIdentity Identity("TGridChildPlacement", nullptr);
	static const TClassDescriptor Type = []
	{
		constexpr std::array<std::string_view, 4> Names{ "Column", "Row", "ColumnSpan", "RowSpan" };
		const auto SpanSize = +[](const TPropertyValue& Value)
		{
			if (Detail::CheckedIntegerCast<int>(std::get<std::int64_t>(Value)) < 1)
				throw std::out_of_range("Positive grid span required.");
		};
		const auto Coordinate = +[](const TPropertyValue& Value)
		{
			if (Detail::CheckedIntegerCast<int>(std::get<std::int64_t>(Value)) < -1)
				throw std::out_of_range("Invalid grid coordinate.");
		};
		auto Member = [&]<int TGridCell::* Field>(std::string_view Name, bool Span)
		{
			return TPropertyDescriptor(
				Name, TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return std::int64_t{ Detail::DescriptorReceiver<TControl>(C).GridCell_.value_or(TGridCell{}).*Field };
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					auto& Child = Detail::DescriptorReceiver<TControl>(C);
					auto Cell = Child.GridCell_.value_or(TGridCell{});
					Cell.*Field = Detail::CheckedIntegerCast<int>(std::get<std::int64_t>(V));
					ApplyPlacement(Child, Cell);
				},
				nullptr, TPropertyRole::PersistentValue, Span ? SpanSize : Coordinate, nullptr,
				[](TComponent& O)
				{
					(void)Detail::DescriptorReceiver<TControl>(O);
				})
				.WithCompiledRead("Dcl::TCompiledFormReads::" + std::string(Name))
				.WithCategory(TPropertyCategory::Layout);
		};
		const auto Apply = [](TComponent& C, std::span<const TPropertyValue> Values)
		{
			auto Read = [&](std::size_t Index)
			{
				return static_cast<int>(std::get<std::int64_t>(Values[Index]));
			};
			ApplyPlacement(Detail::DescriptorReceiver<TControl>(C), { Read(0), Read(1), Read(2), Read(3) });
		};
		return TClassDescriptor(Identity, nullptr,
			{ Member.template operator()<&TGridCell::Column>(Names[0], false), Member.template operator()<&TGridCell::Row>(Names[1], false),
				Member.template operator()<&TGridCell::ColumnSpan>(Names[2], true), Member.template operator()<&TGridCell::RowSpan>(Names[3], true) },
			{}, TClassConstruction::Abstract,
			{ { "Column", std::int64_t{ -1 } }, { "Row", std::int64_t{ -1 } }, { "ColumnSpan", std::int64_t{ 1 } },
				{ "RowSpan", std::int64_t{ 1 } } },
			{ TPropertyGroupDescriptor(
				"GridPlacement", Names, [](std::span<const TPropertyValue>) {}, Apply,
				[](TComponent& C)
				{
					(void)Detail::DescriptorReceiver<TControl>(C);
				},
				nullptr, TPropertyGroupLoadPhase::Ordinary, TCellWrite::Prepare) });
	}();
	return Type;
}

const TClassDescriptor& TGridPanel::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TGridPanel;
		constexpr auto Persistent = TPropertyRole::PersistentValue;
		auto Layout = TPanel::StaticClass().GetLayoutCapabilities();
		Layout.ManagesChildren = true;
		const std::array Choices{ TPropertyChoice{ std::int64_t{ 0 }, L"AddRows" }, TPropertyChoice{ std::int64_t{ 1 }, L"AddColumns" },
			TPropertyChoice{ std::int64_t{ 2 }, L"FixedSize" } };
		const auto Validate = [](const TComponentGraphNode& Node, const TComponentGraphView& Graph)
		{
			const auto Size = GridDimensions(std::get<TGridTracks>(Node.GetValue("ColumnCollection", "GridPlacement")),
				std::get<TGridTracks>(Node.GetValue("RowCollection", "GridPlacement")));
			std::vector<TGridCell> Used;
			for (const auto Id : Node.VisualChildren)
			{
				const auto& Child = Graph.Find(Id);
				if (!Child.IsClassAvailable())
				{
					Graph.Defer(Child, "GridPlacement");
					continue;
				}
				auto Read = [&](std::string_view Name)
				{
					return static_cast<int>(std::get<std::int64_t>(Child.GetValue(Name, "GridPlacement")));
				};
				const TGridCell Cell{ Read("Column"), Read("Row"), Read("ColumnSpan"), Read("RowSpan") };
				if (!Detail::CellAvailable(Size, Cell, Used))
					throw TComponentGraphError(TComponentGraphErrorKind::Property, Id, "Column", "Grid placements must fit without overlapping.");
				Used.push_back(Cell);
			}
		};
		return TClassDescriptor(StaticIdentity(), &TPanel::StaticClass(),
			{ MakeProperty<C, TGridTracks, &C::GetColumnCollection, &C::SetColumnCollection>(
				  "ColumnCollection", nullptr, Persistent, nullptr, L"Column sizes.", {}, Detail::TPanelWrite<C, &C::Columns_, ColumnsFit>::Prepare)
					.WithCategory(TPropertyCategory::Layout)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::GridTracks)),
				MakeProperty<C, TGridTracks, &C::GetRowCollection, &C::SetRowCollection>(
					"RowCollection", nullptr, Persistent, nullptr, L"Row sizes.", {}, Detail::TPanelWrite<C, &C::Rows_, RowsFit>::Prepare)
					.WithCategory(TPropertyCategory::Layout)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::GridTracks)),
				TPropertyDescriptor(
					"ExpandStyle", TValueKind::Integer,
					[](const TComponent& O) -> TPropertyValue
					{
						return static_cast<std::int64_t>(Detail::DescriptorReceiver<C>(O).GetExpandStyle());
					},
					[](TComponent& O, const TPropertyValue& V)
					{
						Detail::DescriptorReceiver<C>(O).SetExpandStyle(static_cast<TGridExpandStyle>(std::get<std::int64_t>(V)));
					},
					nullptr, Persistent, nullptr, nullptr,
					[](TComponent& O)
					{
						(void)Detail::DescriptorReceiver<C>(O);
					},
					L"Action when the grid is full.", Choices, TReferenceLoadPhase::References, nullptr, Detail::TPanelWrite<C, &C::Expand_>::Prepare)
					.WithCategory(TPropertyCategory::Behavior) },
			{}, TClassConstruction::Concrete,
			{ { "ColumnCollection", DefaultGridTracks() }, { "RowCollection", DefaultGridTracks() }, { "ExpandStyle", std::int64_t{ 0 } } }, {}, {},
			nullptr, nullptr, Validate, {}, Layout, {}, {}, &ChildPlacement());
	}();
	return Type;
}

namespace
{
	Detail::TLayoutAccess::TGridGeometry NativeGridGeometry(const TGridPanel& Panel)
	{
		RECT R{};
		if (!GetClientRect(Panel.GetHandle(), &R))
			NativeError("Grid client rectangle");
		R = Detail::TCheckAccess::ContentRectangle(Panel, R);
		const auto Dpi = Panel.GetWindowDpi().value();
		const auto Inset = Detail::TLayoutAccess::PixelInsets(Panel.GetPadding(), Dpi);
		R.left += Inset.Left;
		R.top += Inset.Top;
		R.right -= Inset.Right;
		R.bottom -= Inset.Bottom;
		return Detail::TLayoutAccess::GridGeometry(Panel, R, Dpi, nullptr);
	}
} // namespace

TPixelBounds TGridPanel::CellBounds(TGridCell Cell) const
{
	if (!GridDimensions(Columns_, Rows_).Contains(Cell))
		throw std::invalid_argument("Cell outside grid.");
	const auto E = NativeGridGeometry(*this);
	return { E.Columns[Cell.Column], E.Rows[Cell.Row], E.Columns[Cell.Column + Cell.ColumnSpan] - E.Columns[Cell.Column],
		E.Rows[Cell.Row + Cell.RowSpan] - E.Rows[Cell.Row] };
}

TGridCell TGridPanel::CellAt(TPixelPoint Point) const
{
	const auto E = NativeGridGeometry(*this);
	const auto Locate = [](const auto& Edges, int Value)
	{
		if (Value < Edges.front() || Value >= Edges.back())
			return -1;
		return static_cast<int>(std::upper_bound(Edges.begin(), Edges.end(), Value) - Edges.begin() - 1);
	};
	return { Locate(E.Columns, Point.X), Locate(E.Rows, Point.Y) };
}

void TCompiledFormWrites::GridPlacement(TControl& Control, std::int64_t Column, std::int64_t Row, std::int64_t ColumnSpan, std::int64_t RowSpan)
{
	using namespace Detail;
	TGridPanel::ApplyPlacement(Control, { static_cast<int>(Column), static_cast<int>(Row), static_cast<int>(ColumnSpan), static_cast<int>(RowSpan) });
}

int TCompiledFormReads::Column(const TControl& C)
{
	return C.GridCell_.value_or(TGridCell{}).Column;
}

int TCompiledFormReads::Row(const TControl& C)
{
	return C.GridCell_.value_or(TGridCell{}).Row;
}

int TCompiledFormReads::ColumnSpan(const TControl& C)
{
	return C.GridCell_.value_or(TGridCell{}).ColumnSpan;
}

int TCompiledFormReads::RowSpan(const TControl& C)
{
	return C.GridCell_.value_or(TGridCell{}).RowSpan;
}
