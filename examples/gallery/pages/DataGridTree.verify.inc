class TDataGridTreePageCheck final : public TDataGridTreePage
{
public:
	using TDataGridTreePage::TDataGridTreePage;

	// Opens Cygnus down to its moons and selects a planet, so the capture shows every level and a selected row among them.
	void PrepareCapture() override
	{
		auto& grid = Demo<TDataGrid>("Sky");
		for (int row = 0; row < grid.RowCount; ++row)
		{
			const auto name = grid.GetDisplayText({ NameColumn, row });
			if (name == L"Cygnus")
				grid.TopRow = row;
			if (name == L"Cygnus" || name == L"Kepler-1625" || name == L"Kepler-1625 b")
				grid.SetExpanded(row, true);
			if (name == L"Kepler-1625 b")
				grid.SelectCell({ NameColumn, row });
		}
	}

protected:
	bool OptionApplied() override
	{
		return OptionChecked();
	}

	// Compares a short and a long note while wrapping and the measure rule change, resizes a row by dragging its edge and
	// double-clicking it as a user does, and sets and resets heights with the buttons. Opens and closes branches with the
	// keyboard and checks that each branch loads once. Then sorts with a heading click and filters with the buttons,
	// checking that both work within the levels.
	void VerifyExample() override
	{
		const auto expect = [](bool ok, const char* failure)
		{
			if (!ok)
				throw std::logic_error(failure);
		};
		auto& grid = Demo<TDataGrid>("Sky");
		const auto window = grid.GetHandle();
		const auto click = [window](const RECT& area, WPARAM keys)
		{
			const auto point = MAKELPARAM((area.left + area.right) / 2, (area.top + area.bottom) / 2);
			SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON | keys, point);
			SendMessageW(window, WM_LBUTTONUP, keys, point);
		};
		const auto press = [window](WPARAM key)
		{
			SendMessageW(window, WM_KEYDOWN, key, 0);
			SendMessageW(window, WM_KEYUP, key, 0xC0000001);
		};
		const auto clickOption = [this](const char* name)
		{
			SendMessageW(Control<TWinControl>(std::string("Views.Example.Options.") + name).GetHandle(), BM_CLICK, 0, 0);
		};
		const auto clickCommand = [this](const char* name)
		{
			SendMessageW(Demo<TWinControl>(name).GetHandle(), BM_CLICK, 0, 0);
		};
		const auto rowOf = [&grid](std::wstring_view body)
		{
			for (int row = 0; row < grid.RowCount; ++row)
			{
				if (grid.GetDisplayText({ NameColumn, row }) == body)
					return row;
			}
			return -1;
		};
		const auto countKind = [&grid](std::wstring_view kind)
		{
			int rows = 0;
			for (int row = 0; row < grid.RowCount; ++row)
			{
				if (grid.GetDisplayText({ KindColumn, row }) == kind)
					++rows;
			}
			return rows;
		};
		const auto loadedLabel = [this]
		{
			return Demo<TLabel>("Loaded").GetCaption();
		};

		clickCommand("Reload");
		expect(grid.RowCount == TStarCatalog::RootCount && LoggedDetails == L"Catalog reloaded, no branch loaded" &&
				loadedLabel() == L"No branch loaded yet",
			"Reloading did not show the closed constellations");
		static constexpr int ColorColumn = 2;
		expect(grid.Columns.Get(NameColumn).ImageField == TStarCatalog::PictureField && grid.TreeLines &&
				grid.Columns.Get(ColorColumn).Presentation == TDataGridPresentation::Color && Demo<TImageList>("BodyIcons").GetCount() == 4 &&
				grid.Columns.Get(NotesColumn).WordWrap && grid.AllowRowResize,
			"The catalog does not show pictures, tree lines, star colors and wrapped notes with resizable rows");

		// Reads the pixels across the middle of Aquarius, where the picture stands before the name.
		const auto paintedName = [&]
		{
			const auto cell = grid.CellRect({ NameColumn, rowOf(L"Aquarius") });
			std::vector<COLORREF> colors;
			for (int x = cell.left; x < (cell.left + cell.right) / 2; ++x)
				colors.push_back(PaintedColor(window, { x, (cell.top + cell.bottom) / 2 }));
			return colors;
		};
		const auto withPicture = paintedName();
		clickOption("NamePictures");
		expect(grid.Columns.Get(NameColumn).ImageField == -1 && LoggedDetails == L"Names without pictures" && paintedName() != withPicture,
			"Clearing the picture option did not remove the pictures");
		clickOption("NamePictures");
		expect(grid.Columns.Get(NameColumn).ImageField == TStarCatalog::PictureField && LoggedDetails == L"Names with pictures" &&
				paintedName() == withPicture,
			"Setting the picture option did not bring the pictures back");
		clickOption("TreeLines");
		expect(!grid.TreeLines && LoggedDetails == L"Tree lines off", "Draw tree lines did not turn the lines off");
		clickOption("TreeLines");
		expect(grid.TreeLines && LoggedDetails == L"Tree lines on", "Draw tree lines did not turn the lines on again");

		// Constellations differ in the length of their notes. Leo's is a few words, Pegasus has two sentences.
		const int leo = rowOf(L"Leo"), pegasus = rowOf(L"Pegasus");
		const int single = grid.GetRowHeight(leo), tall = grid.GetRowHeight(pegasus);
		expect(tall > single + single / 2, "The long note did not make its row taller");
		clickOption("WrapNotes");
		expect(grid.GetRowHeight(pegasus) == single && LoggedDetails == L"Notes on one line", "Turning wrapping off did not shrink the row");
		clickOption("WrapNotes");
		expect(grid.GetRowHeight(pegasus) == tall && LoggedDetails == L"Notes wrap", "Turning wrapping on did not restore the row height");
		clickOption("Roomy");
		expect(grid.GetRowHeight(leo) == single + RoomyExtra && grid.GetRowHeight(pegasus) == tall + RoomyExtra,
			"The OnMeasureRow rule did not give the constellations more room");
		clickOption("Roomy");
		expect(grid.GetRowHeight(leo) == single && LoggedDetails == L"Constellation rows as measured", "Clearing the rule did not restore the rows");

		// Drags Leo's lower edge 30 logical pixels down and releases it there.
		const auto send = [window](UINT message, WPARAM keys, int x, int y)
		{
			SendMessageW(window, message, keys, MAKELPARAM(x, y));
		};
		const auto leoName = grid.CellRect({ NameColumn, leo });
		const int x = (leoName.left + leoName.right) / 2;
		click(leoName, 0);
		const int drag = MulDiv(30, GetDpiForWindow(window), 96);
		const auto dragEdge = [&]
		{
			const int edge = grid.CellRect({ NameColumn, leo }).bottom - 1;
			send(WM_MOUSEMOVE, 0, x, edge);
			send(WM_LBUTTONDOWN, MK_LBUTTON, x, edge);
			send(WM_MOUSEMOVE, MK_LBUTTON, x, edge + drag);
			send(WM_LBUTTONUP, 0, x, edge + drag);
		};
		dragEdge();
		expect(std::abs(grid.GetRowHeight(leo) - (single + 30)) <= 1, "Dragging the row edge did not make the row 30 pixels taller");
		const int edge = grid.CellRect({ NameColumn, leo }).bottom - 1;
		send(WM_LBUTTONDBLCLK, MK_LBUTTON, x, edge);
		send(WM_LBUTTONUP, 0, x, edge);
		expect(grid.GetRowHeight(leo) == single, "Double-clicking the row edge did not return to the automatic height");
		clickOption("DragEdges");
		expect(!grid.AllowRowResize && LoggedDetails == L"Row edges are fixed", "Drag row edges did not turn resizing off");
		dragEdge();
		expect(grid.GetRowHeight(leo) == single, "A fixed row edge still resized the row");
		clickOption("DragEdges");

		// An explicit height follows Leo when a reversed sort moves it.
		grid.SelectCell({ NameColumn, leo });
		clickOption("Taller");
		expect(grid.GetRowHeight(leo) == 2 * single && LoggedDetails == std::format(L"Leo: {} pixels high", 2 * single),
			"Double did not double the row");
		clickOption("ResetSelected");
		expect(grid.GetRowHeight(leo) == single && LoggedDetails == std::format(L"Leo: {} pixels high", single), "Automatic did not reset the row");
		clickOption("Taller");
		click(grid.CellRect({ NameColumn, -1 }), 0);
		click(grid.CellRect({ NameColumn, -1 }), 0);
		expect(grid.GetSortIndicator(NameColumn) == TListSortIndicator::Descending && rowOf(L"Leo") != leo &&
				grid.GetRowHeight(rowOf(L"Leo")) == 2 * single,
			"The explicit height did not follow Leo through the sort");
		click(grid.CellRect({ NameColumn, -1 }), MK_CONTROL);
		clickOption("ResetAll");
		expect(grid.GetSortKeys().empty() && grid.GetRowHeight(leo) == single && LoggedDetails == L"Every row has its automatic height",
			"Reset all heights left an explicit height");

		const int orion = rowOf(L"Orion");
		click(grid.CellRect({ NameColumn, orion }), 0);
		expect(grid.GetCurrentCell().Row == orion, "Clicking Orion did not select it");
		const auto opened = LoggedCount;
		press(VK_RIGHT);
		expect(grid.GetExpanded(orion) && grid.RowCount == TStarCatalog::RootCount + 4 && LoggedCount == opened + 2 &&
				LoggedDetails == std::format(L"Opened Orion, {} rows shown", TStarCatalog::RootCount + 4) &&
				loadedLabel() == std::format(L"1 of {} branches loaded", catalog->BranchCount()),
			"Right did not open Orion, load its stars and log both");
		press(VK_RIGHT);
		expect(grid.GetCurrentCell().Row == orion + 1 && grid.GetLevel(orion + 1) == 1 && grid.GetParentRow(orion + 1) == orion &&
				grid.GetDisplayText({ NameColumn, orion + 1 }) == L"Rigel",
			"Right on the open branch did not enter its first star");
		press(VK_LEFT);
		expect(grid.GetCurrentCell().Row == orion, "Left on a star did not return to its constellation");
		press(VK_LEFT);
		expect(!grid.GetExpanded(orion) && grid.RowCount == TStarCatalog::RootCount &&
				LoggedDetails == std::format(L"Closed Orion, {} rows shown", TStarCatalog::RootCount),
			"Left did not close Orion and log it");
		const auto entries = LoggedCount;
		press(VK_ADD);
		expect(grid.GetExpanded(orion) && LoggedCount == entries + 1 && LoggedDetails.starts_with(L"Opened Orion"),
			"Opening Orion again loaded it again");
		press(VK_SUBTRACT);
		expect(!grid.GetExpanded(orion), "The keypad minus key did not close Orion");

		// The keypad multiply key opens the whole branch, down to the candidate moons.
		grid.TopRow = rowOf(L"Cygnus");
		click(grid.CellRect({ NameColumn, rowOf(L"Cygnus") }), 0);
		const auto beforeCygnus = LoggedCount;
		press(VK_MULTIPLY);
		const int moon = rowOf(L"Kepler-1625 b I");
		expect(grid.RowCount == TStarCatalog::RootCount + 11 && moon > 0 && grid.GetLevel(moon) == 3 &&
				grid.GetParentRow(moon) == rowOf(L"Kepler-1625 b") && grid.GetDisplayText({ KindColumn, moon }) == L"Moon candidate",
			"The keypad multiply key did not open Cygnus down to its moons");
		expect(catalog->LoadedCount() == 7 && loadedLabel() == std::format(L"7 of {} branches loaded", catalog->BranchCount()),
			"Opening Cygnus did not load its six branches");
		expect(LoggedCount == beforeCygnus + 12, "Opening Cygnus did not log each of its six branches once as loaded and once as opened");

		// The option refuses a planet in OnExpanding, so the branch stays closed until the option is cleared.
		const int kepler = rowOf(L"Kepler-1625 b");
		click(grid.CellRect({ NameColumn, kepler }), 0);
		press(VK_LEFT);
		expect(!grid.GetExpanded(kepler) && LoggedDetails == std::format(L"Closed Kepler-1625 b, {} rows shown", TStarCatalog::RootCount + 10),
			"Left did not close Kepler-1625 b");
		clickOption("Option");
		press(VK_RIGHT);
		expect(!grid.GetExpanded(kepler) && LoggedDetails == L"Kepler-1625 b kept closed, moon candidates are hidden",
			"Keep moons closed did not refuse the planet");
		clickOption("Option");
		press(VK_RIGHT);
		expect(grid.GetExpanded(kepler) && LoggedDetails == std::format(L"Opened Kepler-1625 b, {} rows shown", TStarCatalog::RootCount + 11),
			"Right did not open the planet once the option was cleared");
		const int cygnusRows = grid.RowCount;

		// Each star list sorts on its own, so every star follows its constellation in order of distance.
		grid.LeftCol = DistanceColumn;
		click(grid.CellRect({ DistanceColumn, -1 }), 0);
		expect(grid.GetSortIndicator(DistanceColumn) == TListSortIndicator::Ascending &&
				LoggedDetails == L"Sorted by Distance (ly) ascending within each level",
			"Clicking Distance did not sort and log the sort");
		std::vector<std::optional<double>> nearest(grid.RowCount);
		for (int row = 0; row < grid.RowCount; ++row)
		{
			if (grid.GetLevel(row) != 1)
				continue;
			TDataGridValue distance;
			catalog->GetValue(grid.GetSourceRow(row), TStarCatalog::DistanceField, distance);
			const int parent = grid.GetParentRow(row);
			expect(nearest[parent].value_or(distance.Float) <= distance.Float, "The stars of a constellation are not sorted by distance");
			nearest[parent] = distance.Float;
		}
		expect(grid.GetDisplayText({ NameColumn, rowOf(L"Cygnus") + 1 }) == L"61 Cygni A", "61 Cygni A is not the nearest star in Cygnus");
		click(grid.CellRect({ DistanceColumn, -1 }), MK_CONTROL);
		expect(grid.GetSortKeys().empty() && LoggedDetails == L"Catalog order", "Ctrl+click did not return to catalog order");
		grid.LeftCol = KindColumn;

		// The filter keeps each planet's star and constellation, and leaves out the moons.
		clickCommand("PlanetsOnly");
		const int planets = StarCatalog::CountAtDepth(2);
		expect(grid.HasColumnFilter(KindColumn) && countKind(TStarCatalog::Kinds[2]) == planets && countKind(TStarCatalog::Kinds[3]) == 0 &&
				LoggedDetails == std::format(L"Planets with their stars: {} rows shown", grid.RowCount),
			"Planets only did not show every planet without the moons");
		for (int row = 0; row < grid.RowCount; ++row)
			expect(grid.GetDisplayText({ KindColumn, row }) == TStarCatalog::Kinds[2] || grid.HasChildren(row),
				"Planets only kept a body without planets");
		clickCommand("ShowAll");
		expect(!grid.HasColumnFilter(KindColumn) && grid.RowCount == cygnusRows &&
				LoggedDetails == std::format(L"All bodies: {} rows shown", cygnusRows),
			"Show everything did not restore the open Cygnus branch");

		// The Kind heading has a filter arrow. The names are all different and have none.
		const auto kindHeading = grid.CellRect({ KindColumn, -1 });
		const auto kindArrow = MAKELPARAM(kindHeading.right - MulDiv(11, GetDpiForWindow(window), 96), (kindHeading.top + kindHeading.bottom) / 2);
		SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, kindArrow);
		SendMessageW(window, WM_LBUTTONUP, 0, kindArrow);
		expect(grid.GetOpenFilterColumn() == KindColumn, "Clicking the Kind arrow did not open its list");
		grid.CloseFilter();
		grid.OpenFilter(NameColumn);
		expect(grid.GetOpenFilterColumn() == -1, "The Name column opened a filter list");

		clickOption("TreeInKind");
		expect(grid.TreeColumn == KindColumn && LoggedDetails == L"Tree drawn in the Kind column", "The Kind option did not move the tree");
		clickOption("TreeInKind");
		expect(grid.TreeColumn == NameColumn && LoggedDetails == L"Tree drawn in the Name column",
			"Clearing the Kind option did not move the tree back");

		clickCommand("ExpandAll");
		expect(grid.RowCount == TStarCatalog::BodyCount && catalog->LoadedCount() == catalog->BranchCount() &&
				LoggedDetails == std::format(L"Expanded all: {} rows shown", TStarCatalog::BodyCount),
			"Expand all did not load and show every body");
		clickCommand("CollapseAll");
		expect(grid.RowCount == TStarCatalog::RootCount && LoggedDetails == std::format(L"Collapsed all: {} rows shown", TStarCatalog::RootCount),
			"Collapse all did not close every constellation");

		// Expand all asks for every branch, and the veto keeps both planets with moon candidates closed.
		clickOption("Option");
		clickCommand("ExpandAll");
		expect(grid.RowCount == TStarCatalog::BodyCount - StarCatalog::CountAtDepth(3), "Expand all opened a refused planet");
		clickCommand("CollapseAll");
		clickOption("Option");
		expect(!OptionChecked() && grid.RowCount == TStarCatalog::RootCount, "The moon option did not return to its stored state");
		VerifySmoothScroll(grid, { NameColumn, 1 }, VK_UP);
		grid.SelectCell({ 0, 0 });
		grid.TopRow = 0;
	}
};
