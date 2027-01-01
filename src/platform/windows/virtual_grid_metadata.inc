const TClassIdentity& TDataGrid::StaticIdentity()
{
	static const TClassIdentity Id("TDataGrid", &TCustomControl::StaticIdentity(),
		[]
		{
			auto Traits = TCustomControl::StaticIdentity().GetTraits();
			Traits.Construction = TClassConstruction::Concrete;
			Traits.Visual = { true, false, false, false, false };
			Traits.Layout = { 63, true, true, true, false };
			Traits.TabStop = true;
			Traits.Geometry = TChildGeometry{ { 0, 0 }, 360, 180 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TDataGrid::GetClassIdentity() const
{
	return StaticIdentity();
}

struct TDataGrid::TMetadata
{
	struct TWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TDataGrid> Grid;
		TDataGridColumns Before, After;
		TStringList OldRows;
		std::shared_ptr<TDataGridRows> Storage;
		bool Replace = false;

		TWrite(TDataGrid& G, std::span<const TPropertyValue> V)
			: Grid(G)
			, Before(G.GetColumns())
			, After(std::get<TDataGridColumns>(V[0]))
			, OldRows(G.GetRows())
		{
			const auto& Cells = std::get<TStringList>(V[1]);
			Replace = OldRows != Cells || (G.Data_->Stored && !G.Data_->Stored->Data_->Matches(After));
			if (Replace)
				Storage = DecodeRows(After, Cells);
		}

		bool IsCurrent() const override
		{
			return Grid && Grid.Get()->GetColumns() == Before && Grid.Get()->GetRows() == OldRows;
		}

		void Publish() noexcept override
		{
			Grid.Get()->Data_->Columns = After;
			if (Replace)
				Grid.Get()->Data_->Stored = Storage;
		}

		void Complete() override
		{
			if (!Grid)
				return;
			auto& G = *Grid.Get();
			if (Replace)
				G.SetSource({});
			if (Grid && Before != After)
				G.ColumnsChanged();
			if (Grid && Replace)
				G.UseRows(Storage);
		}
	};

	static TPropertyGroupDescriptor Records()
	{
		static constexpr std::array<std::string_view, 2> Fields{ "Columns", "Rows" };
		return TPropertyGroupDescriptor(
			"DataGridData", Fields,
			[](std::span<const TPropertyValue> V)
			{
				const auto& Cells = std::get<TStringList>(V[1]);
				if (Cells.GetCount() && EncodeRows(DecodeRows(std::get<TDataGridColumns>(V[0]), Cells)) != Cells)
					throw std::invalid_argument("Stored cells must use canonical values.");
			},
			[](TComponent& O, std::span<const TPropertyValue> V)
			{
				TWrite W(Detail::DescriptorReceiver<TDataGrid>(O), V);
				W.Publish();
				W.Complete();
			},
			[](TComponent& O)
			{
				(void)Detail::DescriptorReceiver<TDataGrid>(O);
			},
			[](std::span<const TPropertyValue> Old, std::span<TPropertyValue> V, std::span<const std::string_view> Keys)
			{
				if (Keys.empty())
					return;
				const auto& Schema = std::get<TDataGridColumns>(V[0]);
				if (std::ranges::find(Keys, "Rows") != Keys.end())
				{
					V[1] = EncodeRows(DecodeRows(Schema, std::get<TStringList>(V[1])));
					return;
				}
				if (!std::get<TStringList>(Old[1]).GetCount())
					return;
				auto Rows = DecodeRows(std::get<TDataGridColumns>(Old[0]), std::get<TStringList>(Old[1]));
				Rows->Data_->SetFields(Schema);
				V[1] = EncodeRows(Rows);
			},
			TPropertyGroupLoadPhase::Ordinary,
			[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				return std::make_unique<TWrite>(Detail::DescriptorReceiver<TDataGrid>(O), V);
			});
	}

	static void HeaderChanged(TComponent& O)
	{
		static_cast<TDataGrid&>(O).HeaderOptionsChanged();
	}

	static void HintWidthChanged(TComponent& O)
	{
		static_cast<TDataGrid&>(O).RefreshHint();
	}

	static void SearchChanged(TComponent& O)
	{
		static_cast<TDataGrid&>(O).Data_->Prefix.clear();
	}

	static void ModeChanged(TComponent& O)
	{
		static_cast<TDataGrid&>(O).SelectionModeChanged();
	}

	static void FilterButtons(TComponent& O)
	{
		static_cast<TDataGrid&>(O).FilterButtonsChanged();
	}

	static void ScrollModeChanged(TComponent& O)
	{
		static_cast<TDataGrid&>(O).ScrollModeChanged();
	}

	static void LayoutChanged(TComponent& O)
	{
		static_cast<TDataGrid&>(O).UpdateLayout();
	}

	static void RowsChanged(TComponent& O)
	{
		auto& G = static_cast<TDataGrid&>(O);
		auto& S = *G.Data_;
		G.ApplyRows(S.Source, S.SourceCount, S.Base, S.Keys, S.Filters, false);
	}

	static void Repaint(TComponent& O)
	{
		static_cast<TDataGrid&>(O).Invalidate();
	}

	static void HeightChanged(TComponent& O)
	{
		auto& G = static_cast<TDataGrid&>(O);
		G.Data_->Heights.clear();
		G.Data_->Y.SetSizes();
		G.UpdateLayout();
	}

	template<auto Field, auto Changed>
	static std::unique_ptr<TPreparedPropertyWrite> Prepare(TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		auto& G = Detail::DescriptorReceiver<TDataGrid>(O);
		auto& Slot = (*G.Data_).*Field;
		using T = std::remove_cvref_t<decltype(Slot)>;
		if constexpr (std::is_enum_v<T> || std::is_same_v<T, int>)
			return std::make_unique<Detail::TPreparedStoredField<T, Changed>>(G, Slot, static_cast<T>(std::get<std::int64_t>(V.front())));
		else
			return std::make_unique<Detail::TPreparedStoredField<T, Changed>>(G, Slot, std::get<T>(V.front()));
	}
};

const TClassDescriptor& TDataGrid::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TDataGrid;
		using M = TMetadata;
		const auto& Layout = GetCustomControlLayoutMetadata();
		auto Colors = MakeContentColorMetadata(GridColors);
		auto Props = Layout.Properties;
		for (const auto& Color : Colors.Properties)
			Props.push_back(Color);
		auto Defaults = Layout.Defaults;
		Defaults.insert(Defaults.end(), Colors.Defaults.begin(), Colors.Defaults.end());
		Colors.Groups.push_back(M::Records());
		Props.push_back(ImagesProperty());
		Defaults.emplace_back("Images", TComponentRef<TComponent>{});
		constexpr auto Persistent = TPropertyRole::PersistentValue;
		Props.push_back(MakeProperty<C, TDataGridColumns, &C::GetColumns, &C::SetColumns>(
			"Columns", nullptr, Persistent, nullptr, L"Source fields, kinds, display formats, order, widths and alignment.")
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::DataGridColumns)));
		Props.push_back(MakeProperty<C, TStringList, &C::GetRows, &C::SetRows>(
			"Rows", nullptr, Persistent, nullptr, L"Stored records in source order, one value per field.")
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::DataGridRows)));
		Defaults.emplace_back("Rows", TStringList{});
		const std::array CopyModes{ TPropertyChoice{ std::int64_t{ 0 }, L"None" }, TPropertyChoice{ std::int64_t{ 1 }, L"Cells" },
			TPropertyChoice{ std::int64_t{ 2 }, L"CellsWithHeadings" } };
		Props.push_back(TPropertyDescriptor(
			"ClipboardCopy", TValueKind::Integer,
			[](const TComponent& O) -> TPropertyValue
			{
				return static_cast<std::int64_t>(Detail::DescriptorReceiver<C>(O).GetClipboardCopy());
			},
			[](TComponent& O, const TPropertyValue& V)
			{
				Detail::DescriptorReceiver<C>(O).SetClipboardCopy(static_cast<TDataGridClipboardCopy>(std::get<std::int64_t>(V)));
			},
			nullptr, Persistent, nullptr, nullptr,
			[](TComponent& O)
			{
				(void)Detail::DescriptorReceiver<C>(O);
			},
			L"Copy selected cells as text, optionally including column headings.", CopyModes, TReferenceLoadPhase::References, nullptr,
			M::Prepare<&TState::ClipboardCopy, nullptr>)
				.WithCategory(TPropertyCategory::Behavior));
		Defaults.emplace_back("ClipboardCopy", std::int64_t{ 1 });
		const std::array Modes{ TPropertyChoice{ std::int64_t{ 0 }, L"None" }, TPropertyChoice{ std::int64_t{ 1 }, L"Horizontal" },
			TPropertyChoice{ std::int64_t{ 2 }, L"Vertical" }, TPropertyChoice{ std::int64_t{ 3 }, L"Both" } };
		Props.push_back(TPropertyDescriptor(
			"SmoothScroll", TValueKind::Integer,
			[](const TComponent& O) -> TPropertyValue
			{
				return static_cast<std::int64_t>(Detail::DescriptorReceiver<C>(O).GetSmoothScroll());
			},
			[](TComponent& O, const TPropertyValue& V)
			{
				Detail::DescriptorReceiver<C>(O).SetSmoothScroll(static_cast<TDataGridScrollMode>(std::get<std::int64_t>(V)));
			},
			nullptr, Persistent, nullptr, nullptr,
			[](TComponent& O)
			{
				(void)Detail::DescriptorReceiver<C>(O);
			},
			L"Choose which axes scroll by pixels.", Modes, TReferenceLoadPhase::References, nullptr,
			M::Prepare<&TState::SmoothScroll, M::ScrollModeChanged>)
				.WithCategory(TPropertyCategory::Behavior));
		Defaults.emplace_back("SmoothScroll", std::int64_t{ 0 });
		Props.push_back(MakeProperty<C, bool, &C::GetShowIndicator, &C::SetShowIndicator>("ShowIndicator", nullptr, Persistent, nullptr,
			L"Show a fixed row header with the current record indicator.", {}, M::Prepare<&TState::ShowIndicator, M::LayoutChanged>));
		Defaults.emplace_back("ShowIndicator", false);
		Props.push_back(MakeProperty<C, bool, &C::GetAllowUserToAddRows, &C::SetAllowUserToAddRows>("AllowUserToAddRows", nullptr, Persistent,
			nullptr, L"Offer a new record when the source supports appending.", {}, M::Prepare<&TState::AllowUserToAddRows, M::RowsChanged>));
		Defaults.emplace_back("AllowUserToAddRows", false);
		Props.push_back(MakeProperty<C, bool, &C::GetHorizontalLines, &C::SetHorizontalLines>("HorizontalLines", nullptr, Persistent, nullptr,
			L"Draw horizontal separators when grid lines are enabled.", {}, M::Prepare<&TState::HorizontalLines, M::Repaint>));
		Defaults.emplace_back("HorizontalLines", true);
		Props.push_back(MakeProperty<C, bool, &C::GetVerticalLines, &C::SetVerticalLines>("VerticalLines", nullptr, Persistent, nullptr,
			L"Draw vertical separators when grid lines are enabled.", {}, M::Prepare<&TState::VerticalLines, M::Repaint>));
		Defaults.emplace_back("VerticalLines", true);
		Props.push_back(MakeProperty<C, bool, &C::GetGridLines, &C::SetGridLines>(
			"GridLines", nullptr, Persistent, nullptr, L"Draw lines between cells.", {}, M::Prepare<&TState::GridLines, M::Repaint>));
		Props.push_back(MakeProperty<C, bool, &C::GetAlternatingRows, &C::SetAlternatingRows>(
			"AlternatingRows", nullptr, Persistent, nullptr, L"Tint every other row.", {}, M::Prepare<&TState::AlternatingRows, M::Repaint>));
		Props.push_back(MakeProperty<C, bool, &C::GetAllowRowResize, &C::SetAllowRowResize>("AllowRowResize", nullptr, Persistent, nullptr,
			L"Drag a row edge to set its height.", {}, M::Prepare<&TState::AllowRowResize, M::Repaint>));
		Defaults.emplace_back("AllowRowResize", false);
		Props.push_back(MakeProperty<C, bool, &C::GetAllowFiltering, &C::SetAllowFiltering>("AllowFiltering", nullptr, Persistent, nullptr,
			L"Allow users to filter through column headings.", {}, M::Prepare<&TState::AllowFiltering, M::FilterButtons>));
		Defaults.emplace_back("AllowFiltering", false);
		Props.push_back(MakeProperty<C, bool, &C::GetTreeLines, &C::SetTreeLines>(
			"TreeLines", nullptr, Persistent, nullptr, L"Connect tree rows with lines.", {}, M::Prepare<&TState::TreeLines, M::Repaint>));
		Defaults.emplace_back("TreeLines", false);
		Defaults.emplace_back("GridLines", false);
		Defaults.emplace_back("AlternatingRows", false);
		Props.push_back(MakeProperty<C, bool, &C::GetRowSelect, &C::SetRowSelect>(
			"RowSelect", nullptr, Persistent, nullptr, L"Select complete rows.", {}, M::Prepare<&TState::RowSelect, M::ModeChanged>));
		Props.push_back(MakeProperty<C, bool, &C::GetMultiSelect, &C::SetMultiSelect>("MultiSelect", nullptr, Persistent, nullptr,
			L"Allow selection of multiple rows or cells.", {}, M::Prepare<&TState::MultiSelect, M::ModeChanged>));
		Props.push_back(MakeProperty<C, bool, &C::GetHeaderTabStop, &C::SetHeaderTabStop>("HeaderTabStop", nullptr, Persistent, nullptr,
			L"Include headings in keyboard navigation.", {}, M::Prepare<&TState::HeaderTabStop, M::HeaderChanged>));
		Defaults.emplace_back("HeaderTabStop", false);
		Props.push_back(MakeProperty<C, bool, &C::GetLockFrozenColumns, &C::SetLockFrozenColumns>("LockFrozenColumns", nullptr, Persistent, nullptr,
			L"Prevent users from dragging frozen columns to reorder them.", {}, M::Prepare<&TState::LockFrozenColumns, M::HeaderChanged>));
		Defaults.emplace_back("LockFrozenColumns", false);
		Props.push_back(MakeProperty<C, bool, &C::GetLabelTips, &C::SetLabelTips>("LabelTips", nullptr, Persistent, nullptr,
			L"Show clipped cell text in place on hover.", {}, M::Prepare<&TState::LabelTips, M::HeaderChanged>));
		Defaults.emplace_back("LabelTips", true);
		Props.push_back(MakeProperty<C, std::int64_t, &C::GetHeaderHintWidth, &C::SetHeaderHintWidth>(
			"HeaderHintWidth", nullptr, Persistent,
			[](const TPropertyValue& V)
			{
				const auto Width = std::get<std::int64_t>(V);
				if (Width <= 0 || Width > INT_MAX)
					throw std::invalid_argument("Invalid heading hint width.");
			},
			L"Maximum width of heading hints in logical pixels.", {}, M::Prepare<&TState::HeaderHintWidth, M::HintWidthChanged>));
		Defaults.emplace_back("HeaderHintWidth", std::int64_t{ TControlHint::DefaultMaxWidth });
		Props.push_back(MakeProperty<C, std::int64_t, &C::GetSearchColumn, &C::SetSearchColumn>(
			"SearchColumn", nullptr, Persistent,
			[](const TPropertyValue& V)
			{
				auto N = std::get<std::int64_t>(V);
				if (N < -1 || N > INT_MAX)
					throw std::invalid_argument("Invalid search column.");
			},
			L"Visible column searched by typing. Use -1 for the tree or first column.", {},
			[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				auto& G = Detail::DescriptorReceiver<C>(O);
				return std::make_unique<Detail::TPreparedStoredField<int, M::SearchChanged>>(
					G, G.Data_->SearchColumn, static_cast<int>(std::get<std::int64_t>(V.front())));
			}));
		Defaults.emplace_back("SearchColumn", std::int64_t{ -1 });
		Props.push_back(MakeProperty<C, std::int64_t, &C::GetTreeColumn, &C::SetTreeColumn>(
			"TreeColumn", nullptr, Persistent,
			[](const TPropertyValue& V)
			{
				auto N = std::get<std::int64_t>(V);
				if (N < 0 || N > INT_MAX)
					throw std::invalid_argument("Invalid tree column.");
			},
			L"Visible column for tree indentation and expansion.", {},
			[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				auto& G = Detail::DescriptorReceiver<C>(O);
				return std::make_unique<Detail::TPreparedStoredField<int, M::Repaint>>(
					G, G.Data_->TreeColumn, static_cast<int>(std::get<std::int64_t>(V.front())));
			}));
		Defaults.emplace_back("TreeColumn", std::int64_t{ 0 });
		Props.push_back(MakeProperty<C, std::int64_t, &C::GetDefaultRowHeight, &C::SetDefaultRowHeight>(
			"DefaultRowHeight", nullptr, Persistent,
			[](const TPropertyValue& V)
			{
				auto N = std::get<std::int64_t>(V);
				if (N < 0 || N > INT_MAX)
					throw std::invalid_argument("Invalid default row height.");
			},
			L"Logical row height, or zero to size rows to the font.", {},
			[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				auto& G = Detail::DescriptorReceiver<C>(O);
				return std::make_unique<Detail::TPreparedStoredField<int, M::HeightChanged>>(
					G, G.Data_->Y.DefaultSize, static_cast<int>(std::get<std::int64_t>(V.front())));
			}));
		Defaults.emplace_back("TabStop", true);
		Defaults.emplace_back("Columns", TDataGridColumns{});
		Defaults.emplace_back("RowSelect", false);
		Defaults.emplace_back("MultiSelect", true);
		Defaults.emplace_back("DefaultRowHeight", std::int64_t{ 0 });
		Defaults.emplace_back("Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 360, 180 } });
		return TClassDescriptor(StaticIdentity(), &TCustomControl::StaticClass(), std::move(Props),
			{ MakeEvent<C, &C::GetOnSelectionChange>("OnSelectionChange", L"User input changed the selection."),
				MakeEvent<C, &C::GetOnBeginEdit>("OnBeginEdit", L"Configure or veto a cell editor before it opens."),
				MakeEvent<C, &C::GetOnValidateEdit>("OnValidateEdit", L"Validate or replace a proposed value before write-back."),
				MakeEvent<C, &C::GetOnCellSpan>("OnCellSpan", L"Describe the merged rectangle containing this coordinate."),
				MakeEvent<C, &C::GetOnCellState>("OnCellState", L"Set whether the cell is enabled, selectable or empty."),
				MakeEvent<C, &C::GetOnCellStyle>("OnCellStyle", L"Adjust colors, font and borders for a visible cell."),
				MakeEvent<C, &C::GetOnDrawCell>("OnDrawCell", L"Paint a visible cell background or its content."),
				MakeEvent<C, &C::GetOnScroll>("OnScroll", L"User input moved the viewport. The argument identifies the axes that moved."),
				MakeEvent<C, &C::GetOnRowActivate>("OnRowActivate", L"Enter or a double-click activated a read-only row."),
				MakeEvent<C, &C::GetOnCellClick>("OnCellClick", L"A button or hyperlink cell was invoked."),
				MakeEvent<C, &C::GetOnEndEdit>("OnEndEdit", L"A cell edit ended or was cancelled."),
				MakeEvent<C, &C::GetOnMeasureRow>("OnMeasureRow", L"Adjust the measured row height in logical pixels."),
				MakeEvent<C, &C::GetOnHeaderButtonClick>("OnHeaderButtonClick", L"Open a custom filter or allow the value list to open."),
				MakeEvent<C, &C::GetOnFilterChange>("OnFilterChange", L"User input changed a column filter."),
				MakeEvent<C, &C::GetOnExpanding>("OnExpanding", L"Set Allow to false to keep a branch closed."),
				MakeEvent<C, &C::GetOnExpanded>("OnExpanded", L"A branch opened and its children are visible."),
				MakeEvent<C, &C::GetOnCollapsing>("OnCollapsing", L"Set Allow to false to keep a branch open."),
				MakeEvent<C, &C::GetOnCollapsed>("OnCollapsed", L"A branch closed."),
				MakeEvent<C, &C::GetOnSortChange>("OnSortChange", L"User input changed the sort order."),
				MakeEvent<C, &C::GetOnSortCompare>("OnSortCompare", L"Compare two values in a sort column."),
				MakeEvent<C, &C::GetOnColumnClick>("OnColumnClick", L"Handle a column click before sorting."),
				MakeEvent<C, &C::GetOnColumnRightClick>("OnColumnRightClick", L"A column context menu was requested at a screen position."),
				MakeEvent<C, &C::GetOnColumnResized>("OnColumnResized", L"A column finished resizing. Width is in logical units at 96 DPI."),
				MakeEvent<C, &C::GetOnColumnMoved>("OnColumnMoved", L"The user moved a displayed column.") },
			TClassConstruction::Concrete, std::move(Defaults), std::move(Colors.Groups), TVisualCapabilities{ true, false, false }, nullptr, nullptr,
			nullptr, std::array<std::string_view, 1>{ "Caption" }, Layout.Capabilities);
	}();
	return Type;
}
