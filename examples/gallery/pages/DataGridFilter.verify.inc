class TDataGridFilterPageCheck final : public TDataGridFilterPage
{
public:
	using TDataGridFilterPage::TDataGridFilterPage;

protected:
	// The price menu as it opened. The posted keys then choose the item BandSteps down the menu.
	static inline std::vector<std::wstring> OpenedBands;
	static inline std::vector<bool> CheckedBands;
	static inline int BandSteps = 0;

	static void CALLBACK PriceBandsOpened(HWINEVENTHOOK, DWORD, HWND window, LONG, LONG, DWORD, DWORD)
	{
		const auto menu = reinterpret_cast<HMENU>(SendMessageW(window, MN_GETHMENU, 0, 0));
		OpenedBands.clear();
		CheckedBands.clear();
		for (int index = 0; index < GetMenuItemCount(menu); ++index)
		{
			wchar_t caption[40]{};
			MENUITEMINFOW item{ sizeof(item) };
			item.fMask = MIIM_STATE | MIIM_STRING;
			item.dwTypeData = caption;
			item.cch = 40;
			GetMenuItemInfoW(menu, index, TRUE, &item);
			OpenedBands.emplace_back(caption);
			CheckedBands.push_back(item.fState & MFS_CHECKED);
		}
		for (int step = 0; step < BandSteps; ++step)
			PostMessageW(window, WM_KEYDOWN, VK_DOWN, 0);
		PostMessageW(window, WM_KEYDOWN, VK_RETURN, 0);
	}

	bool OptionApplied() override
	{
		return Demo<TDataGrid>("Stock").RowCount < TNurseryStock::LotCount;
	}

	// Sorts with heading clicks, Shift+click and Ctrl+click and checks that the selected lot stays selected, filters the
	// stock through the heading lists, opened by a click on the arrow and by Alt+Down, compares the shown lots with the
	// source, and finds text by typing into the search box as a user does.
	void VerifyExample() override
	{
		const auto expect = [](bool ok, const char* failure)
		{
			if (!ok)
				throw std::logic_error(failure);
		};
		auto& grid = Demo<TDataGrid>("Stock");
		const auto window = grid.GetHandle();
		const auto value = [this](int row, int field)
		{
			TDataGridValue result;
			stock->GetValue(row, field, result);
			return result;
		};
		const auto countLots = [](auto accept)
		{
			int lots = 0;
			for (int row = 0; row < TNurseryStock::LotCount; ++row)
			{
				if (accept(row))
					++lots;
			}
			return lots;
		};
		const auto checkBox = [this](const char* name)
		{
			return Control<TCheckBox>(std::string("Views.Example.Options.") + name).GetHandle();
		};
		const auto searchOption = [this](const char* name)
		{
			return Demo<TCheckBox>(name).GetHandle();
		};
		const auto pushButton = [this](const char* name)
		{
			return Control<TButton>(std::string("Views.Example.Options.") + name).GetHandle();
		};
		const auto type = [](HWND editor, std::wstring_view text)
		{
			SendMessageW(editor, EM_SETSEL, 0, -1);
			SendMessageW(editor, WM_CHAR, VK_BACK, 0);
			for (const auto character : text)
				SendMessageW(editor, WM_CHAR, character, 0);
		};
		expect(grid.RowCount == TNurseryStock::LotCount && grid.ColCount == 15, "The stock list does not show every lot");

		// Plant pictures, flower colors, stock bars and organic marks come from the source as typed values.
		static constexpr int PictureColumn = 1, ColorColumn = 4, LevelColumn = 13, OrganicColumn = 14;
		expect(grid.Columns.Get(PictureColumn).Presentation == TDataGridPresentation::Image &&
				grid.Columns.Get(ColorColumn).Presentation == TDataGridPresentation::Color &&
				grid.Columns.Get(LevelColumn).Presentation == TDataGridPresentation::Progress &&
				grid.Columns.Get(OrganicColumn).Presentation == TDataGridPresentation::CheckBox && Demo<TImageList>("PlantIcons").GetCount() == 7,
			"The stock list does not show its graphical columns");

		TApplication app(GetContext());
		const auto click = [window](const RECT& area, WPARAM keys)
		{
			const auto point = MAKELPARAM((area.left + area.right) / 2, (area.top + area.bottom) / 2);
			SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON | keys, point);
			SendMessageW(window, WM_LBUTTONUP, keys, point);
		};
		// Scrolling columns are brought into view first. Lot, picture and species are frozen and always show.
		const auto clickHeading = [&](int col, WPARAM keys)
		{
			if (col > 2)
				grid.LeftCol = col;
			click(grid.CellRect({ col, -1 }), keys);
		};
		const auto selectedLot = [&grid]
		{
			return grid.GetRowId(grid.GetCurrentCell().Row);
		};
		const auto bed = [&grid](int row)
		{
			return grid.GetDisplayText({ BedColumn, row });
		};
		const auto priceAt = [&](int row)
		{
			return value(static_cast<int>(grid.GetRowId(row)), TNurseryStock::PriceField);
		};
		// Each user sort logs its keys and where the selected lot 10006, a clematis, now is.
		const auto loggedSort = [&](std::wstring_view keys)
		{
			return LoggedDetails == std::format(L"{}, lot 10006 Clematis still selected, now row {}", keys, grid.GetCurrentCell().Row + 1);
		};

		// The organic mark is read-only. A click selects its cell, and Space changes nothing.
		grid.TopRow = 0;
		grid.LeftCol = OrganicColumn;
		const auto entries = LoggedCount;
		click(grid.CellRect({ OrganicColumn, 1 }), 0);
		PostMessageW(window, WM_KEYDOWN, VK_SPACE, 1);
		app.ProcessMessages();
		expect(
			grid.GetCurrentCell() == TGridCoord{ OrganicColumn, 1 } && value(1, TNurseryStock::OrganicField).Integer == 1 && LoggedCount == entries,
			"A click and Space on a read-only organic mark changed something");

		grid.LeftCol = CommonNameColumn;
		click(grid.CellRect({ CommonNameColumn, 5 }), 0);
		expect(selectedLot() == 5, "Clicking a lot did not select it");
		clickHeading(PriceColumn, 0);
		expect(grid.GetSortIndicator(PriceColumn) == TListSortIndicator::Ascending && priceAt(0).Compare(priceAt(1)) <= 0 &&
				priceAt(1).Compare(priceAt(grid.RowCount - 1)) <= 0 && selectedLot() == 5,
			"Price did not sort the cheapest lots first and keep the selected lot");
		expect(loggedSort(L"Sorted by Price ascending"), "Sorting by Price did not log the selected lot's new row");
		clickHeading(PriceColumn, 0);
		expect(grid.GetSortIndicator(PriceColumn) == TListSortIndicator::Descending && priceAt(0).Compare(priceAt(grid.RowCount - 1)) > 0 &&
				selectedLot() == 5 && loggedSort(L"Sorted by Price descending"),
			"A second click on Price did not reverse the order");

		// Each bed holds 25 lots. Natural order puts A7 after A1, plain text puts A103 there.
		clickHeading(BedColumn, 0);
		expect(bed(0) == L"A1" && bed(25) == L"A7" && grid.GetSortKeys().size() == 1 && selectedLot() == 5, "Beds did not sort naturally");
		clickHeading(BedColumn, MK_CONTROL);
		SendMessageW(checkBox("PlainBeds"), BM_CLICK, 0, 0);
		expect(LoggedDetails == L"Beds sort as plain text", "Sort beds as plain text was not logged");
		clickHeading(BedColumn, 0);
		expect(bed(0) == L"A1" && bed(25) == L"A103", "Plain text did not sort A103 before A7");
		clickHeading(BedColumn, MK_CONTROL);
		SendMessageW(checkBox("PlainBeds"), BM_CLICK, 0, 0);
		clickHeading(TypeColumn, 0);
		clickHeading(PriceColumn, MK_SHIFT);
		const auto sortKeys = grid.GetSortKeys();
		expect(sortKeys.size() == 2 && sortKeys[0].Column == TypeColumn && sortKeys[1].Column == PriceColumn && selectedLot() == 5 &&
				loggedSort(L"Sorted by Type ascending, then Price ascending"),
			"Shift+click did not add Price as the second key");
		clickHeading(TypeColumn, MK_CONTROL);
		expect(grid.GetSortKeys().empty() && grid.GetDisplayText({ 0, 0 }) == L"10001" && loggedSort(L"Lot order") &&
				LoggedDetails.ends_with(L"now row 6"),
			"Ctrl+click did not return to lot order");

		// Sorting from code raises no OnSortChange, so each button logs only its own click.
		const auto sorts = LoggedCount;
		SendMessageW(pushButton("ByTypePrice"), BM_CLICK, 0, 0);
		expect(grid.GetSortKeys().size() == 2 && grid.GetSortIndicator(TypeColumn) == TListSortIndicator::Ascending &&
				LoggedDetails == L"Sorted by type, then price" && LoggedCount == sorts + 1,
			"Type, price did not set both keys");
		SendMessageW(pushButton("LotOrder"), BM_CLICK, 0, 0);
		expect(grid.GetSortKeys().empty() && grid.GetDisplayText({ 0, 0 }) == L"10001" && selectedLot() == 5 && LoggedDetails == L"Lot order" &&
				LoggedCount == sorts + 2,
			"Lot order did not clear the sort");

		SendMessageW(checkBox("Option"), BM_CLICK, 0, 0);
		const int inStock = countLots(
			[&](int row)
			{
				return value(row, TNurseryStock::StockField).Integer > 0;
			});
		expect(inStock < TNurseryStock::LotCount && grid.RowCount == inStock &&
				LoggedDetails == std::format(L"Only plants in stock: {} lots shown", inStock),
			"Only plants in stock did not hide the sold-out lots");
		SendMessageW(checkBox("Option"), BM_CLICK, 0, 0);
		expect(grid.RowCount == TNurseryStock::LotCount, "Clearing the option did not show the sold-out lots again");

		// A heading list is an owned popup. The search field has the focus, the list shows the values of the shown lots.
		const auto listOf = [](HWND search)
		{
			return FindWindowExW(GetAncestor(search, GA_ROOT), nullptr, L"ListBox", nullptr);
		};
		const auto buttonOf = [](HWND search, const wchar_t* caption)
		{
			return FindWindowExW(GetAncestor(search, GA_ROOT), nullptr, L"Button", caption);
		};
		// Types a value into the list's search field and toggles its check with the space bar.
		const auto toggle = [&](HWND search, std::wstring_view label)
		{
			type(search, label);
			const auto list = listOf(search);
			expect(SendMessageW(list, LB_GETCOUNT, 0, 0) == 1, "Searching the filter list did not narrow it to one value");
			SetFocus(list);
			SendMessageW(list, LB_SETCURSEL, 0, 0);
			SendMessageW(list, WM_KEYDOWN, VK_SPACE, 0);
			SendMessageW(list, WM_KEYUP, VK_SPACE, 0);
			SetFocus(search);
		};
		const auto typeIs = [&](int row)
		{
			const auto plantType = value(row, TNurseryStock::TypeField);
			const std::wstring_view name = plantType.Text;
			return name == L"Fern" || name == L"Grass";
		};

		grid.LeftCol = TypeColumn;
		const auto heading = grid.CellRect({ TypeColumn, -1 });
		const auto arrow = MAKELPARAM(heading.right - MulDiv(11, GetDpiForWindow(window), 96), (heading.top + heading.bottom) / 2);
		SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, arrow);
		SendMessageW(window, WM_LBUTTONUP, 0, arrow);
		const auto typeSearch = GetFocus();
		expect(grid.GetOpenFilterColumn() == TypeColumn && GetAncestor(typeSearch, GA_ROOT) != GetAncestor(window, GA_ROOT) &&
				SendMessageW(listOf(typeSearch), LB_GETCOUNT, 0, 0) == 7,
			"Clicking the Type arrow did not open a list of the seven plant types");
		SendMessageW(buttonOf(typeSearch, L"Select all"), BM_CLICK, 0, 0);
		toggle(typeSearch, L"Fern");
		toggle(typeSearch, L"Grass");
		SendMessageW(buttonOf(typeSearch, L"OK"), BM_CLICK, 0, 0);
		expect(grid.GetOpenFilterColumn() == -1 && grid.HasColumnFilter(TypeColumn) && grid.RowCount == countLots(typeIs),
			"OK in the Type list did not keep only ferns and grasses");
		expect(LoggedDetails == std::format(L"Filtered by Type: {} lots shown", countLots(typeIs)), "OnFilterChange did not log the Type filter");

		BYTE keys[256]{};
		GetKeyboardState(keys);
		const auto pressAltDown = [&]
		{
			const auto alt = keys[VK_MENU];
			keys[VK_MENU] = 0x80;
			SetKeyboardState(keys);
			SendMessageW(window, WM_SYSKEYDOWN, VK_DOWN, 1LL << 29);
			keys[VK_MENU] = alt;
			SetKeyboardState(keys);
		};
		grid.LeftCol = LocationColumn;
		const auto place = grid.CellRect({ LocationColumn, 0 });
		const auto inPlace = MAKELPARAM((place.left + place.right) / 2, (place.top + place.bottom) / 2);
		SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, inPlace);
		SendMessageW(window, WM_LBUTTONUP, 0, inPlace);
		SetFocus(window);
		pressAltDown();
		const auto placeSearch = GetFocus();
		expect(grid.GetOpenFilterColumn() == LocationColumn && SendMessageW(listOf(placeSearch), LB_GETCOUNT, 0, 0) == 3,
			"Alt+Down did not open the Location list with the places of ferns and grasses");
		toggle(placeSearch, L"Sales yard");
		SendMessageW(placeSearch, WM_KEYDOWN, VK_RETURN, 0);
		const int sheltered = countLots(
			[&](int row)
			{
				return typeIs(row) && value(row, TNurseryStock::LocationField).Text != L"Sales yard";
			});
		expect(grid.GetOpenFilterColumn() == -1 && grid.HasColumnFilter(LocationColumn) && grid.RowCount == sheltered,
			"Enter in the Location list did not leave out the sales yard");
		expect(
			LoggedDetails == std::format(L"Filtered by Type, Location: {} lots shown", sheltered), "OnFilterChange did not log the Location filter");
		const auto filterChanges = LoggedCount;
		pressAltDown();
		expect(grid.GetOpenFilterColumn() == LocationColumn, "Alt+Down did not open the Location list again");
		SendMessageW(GetFocus(), WM_KEYDOWN, VK_ESCAPE, 0);
		expect(grid.GetOpenFilterColumn() == -1 && grid.RowCount == sheltered && GetFocus() == window && LoggedCount == filterChanges,
			"Escape did not close the list without a change and return to the grid");

		SetFocus(Demo<TSearchBox>("Find").GetHandle());
		const auto findEditor = GetFocus();
		const auto search = [&](std::wstring_view text)
		{
			type(findEditor, text);
			SendMessageW(findEditor, WM_CHAR, VK_RETURN, 0);
		};
		grid.SelectCell({ 0, 0 });
		search(L"hart");
		const auto found = grid.GetCurrentCell();
		expect(found.Col == CommonNameColumn && grid.GetDisplayText(found) == L"Hart's-tongue fern" &&
				LoggedDetails.starts_with(L"\u201chart\u201d found in Common name: Hart's-tongue fern, lot "),
			"Enter in the search box did not find and log the fern");
		SendMessageW(Demo<TButton>("FindNext").GetHandle(), BM_CLICK, 0, 0);
		const auto next = grid.GetCurrentCell();
		expect(next.Row > found.Row && grid.GetDisplayText(next) == L"Hart's-tongue fern", "Find next did not move to the next fern");
		SendMessageW(Demo<TButton>("FindPrevious").GetHandle(), BM_CLICK, 0, 0);
		expect(grid.GetCurrentCell() == found, "Find previous did not return to the first fern");

		SendMessageW(searchOption("WholeCell"), BM_CLICK, 0, 0);
		search(L"fern");
		const auto whole = grid.GetCurrentCell();
		expect(whole.Col == TypeColumn && grid.GetDisplayText(whole) == L"Fern", "Whole cell did not skip the common names to the Fern type");
		SendMessageW(searchOption("MatchCase"), BM_CLICK, 0, 0);
		search(L"FERN");
		expect(grid.GetCurrentCell() == whole && LoggedDetails == L"\u201cFERN\u201d not found", "Match case found a cell in other capitals");
		SendMessageW(searchOption("WholeCell"), BM_CLICK, 0, 0);
		SendMessageW(searchOption("MatchCase"), BM_CLICK, 0, 0);

		SendMessageW(pushButton("ClearFilters"), BM_CLICK, 0, 0);
		expect(grid.RowCount == TNurseryStock::LotCount && !grid.HasColumnFilter(TypeColumn) && !grid.HasColumnFilter(LocationColumn),
			"Clear column filters did not show every lot");
		const auto beforeShade = LoggedCount;
		SendMessageW(pushButton("ShadePlants"), BM_CLICK, 0, 0);
		const int shaded = countLots(
			[&](int row)
			{
				return value(row, TNurseryStock::LocationField).Text == L"Shade house";
			});
		expect(grid.HasColumnFilter(LocationColumn) && grid.RowCount == shaded &&
				LoggedDetails == std::format(L"Shade house only: {} lots shown", shaded),
			"Shade house only did not filter the Location column");
		expect(LoggedCount == beforeShade + 1, "A filter set from code raised OnFilterChange");
		SendMessageW(pushButton("ClearFilters"), BM_CLICK, 0, 0);

		// Lot and Height have no heading list.
		grid.OpenFilter(0);
		grid.OpenFilter(HeightColumn);
		expect(grid.GetOpenFilterColumn() == -1, "A column without a filter opened its value list");

		// Each typed character sets a new text condition on the common name, in any capitals.
		SetFocus(Control<TWinControl>("Views.Example.Options.NameContains").GetHandle());
		const auto nameEditor = GetFocus();
		type(nameEditor, L"ROSE");
		const int roses = countLots(
			[&](int row)
			{
				std::wstring name(value(row, TNurseryStock::CommonNameField).Text);
				std::ranges::transform(name, name.begin(), towlower);
				return name.find(L"rose") != std::wstring::npos;
			});
		const auto nameCondition = grid.GetColumnCondition(CommonNameColumn);
		expect(roses > 0 && nameCondition && nameCondition->Op == TDataGridFilterOp::Contains && grid.RowCount == roses &&
				LoggedDetails == std::format(L"Common name contains \u201cROSE\u201d: {} lots shown", roses),
			"Typing a name did not keep the roses");
		type(nameEditor, L"");
		expect(!grid.HasColumnFilter(CommonNameColumn) && grid.RowCount == TNurseryStock::LotCount, "Clearing the name did not show every lot");

		// The height range takes typed numbers. A reversed range sets nothing.
		const auto setNumber = [&](const char* name, std::wstring_view digits)
		{
			SetFocus(Control<TWinControl>(std::string("Views.Example.Options.") + name).GetHandle());
			const auto editor = GetFocus();
			type(editor, digits);
			SendMessageW(editor, WM_CHAR, VK_RETURN, 1);
		};
		setNumber("HeightFrom", L"120");
		setNumber("HeightTo", L"100");
		SendMessageW(pushButton("HeightRange"), BM_CLICK, 0, 0);
		expect(
			!grid.HasColumnFilter(HeightColumn) && LoggedDetails == L"The first height is above the second", "A reversed height range was applied");
		setNumber("HeightTo", L"200");
		SendMessageW(pushButton("HeightRange"), BM_CLICK, 0, 0);
		const int medium = countLots(
			[&](int row)
			{
				const auto height = value(row, TNurseryStock::HeightField).Integer;
				return height >= 120 && height <= 200;
			});
		const auto heightCondition = grid.GetColumnCondition(HeightColumn);
		expect(heightCondition && heightCondition->Op == TDataGridFilterOp::Between && grid.RowCount == medium &&
				LoggedDetails == std::format(L"Height 120 to 200 cm: {} lots shown", medium),
			"The height range did not keep 120 to 200 cm");
		SendMessageW(pushButton("ClearFilters"), BM_CLICK, 0, 0);

		// The Price arrow opens the page's own menu instead of the value list. Under 10 is the first item.
		const auto priceIn = [&](int row, int low, int high)
		{
			TDataGridValue lowest, highest;
			lowest.Currency = TDecimal(low, 0);
			highest.Currency = TDecimal(high, 0);
			const auto price = value(row, TNurseryStock::PriceField);
			return price.Compare(lowest) >= 0 && price.Compare(highest) <= 0;
		};
		const auto openBands = [&](int steps, auto open)
		{
			BandSteps = steps;
			const auto hook = SetWinEventHook(EVENT_SYSTEM_MENUPOPUPSTART, EVENT_SYSTEM_MENUPOPUPSTART, nullptr, PriceBandsOpened,
				GetCurrentProcessId(), GetCurrentThreadId(), WINEVENT_OUTOFCONTEXT);
			open();
			UnhookWinEvent(hook);
		};
		grid.LeftCol = PriceColumn;
		const auto priceHeading = grid.CellRect({ PriceColumn, -1 });
		const auto priceArrow =
			MAKELPARAM(priceHeading.right - MulDiv(11, GetDpiForWindow(window), 96), (priceHeading.top + priceHeading.bottom) / 2);
		openBands(1,
			[&]
			{
				SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, priceArrow);
				SendMessageW(window, WM_LBUTTONUP, 0, priceArrow);
			});
		const int cheap = countLots(
			[&](int row)
			{
				TDataGridValue ten;
				ten.Currency = TDecimal(10, 0);
				return value(row, TNurseryStock::PriceField).Compare(ten) < 0;
			});
		const auto priceCondition = grid.GetColumnCondition(PriceColumn);
		expect(OpenedBands == std::vector<std::wstring>{ L"Under 10", L"10 to 25", L"25 to 50", L"Over 50", L"", L"All prices" } && CheckedBands[5] &&
				grid.GetOpenFilterColumn() == -1,
			"Clicking the Price arrow did not open the price ranges");
		expect(priceCondition && priceCondition->Op == TDataGridFilterOp::Less && grid.RowCount == cheap &&
				LoggedDetails == std::format(L"Price: Under 10, {} lots shown", cheap),
			"Under 10 did not keep the cheap lots");

		// Alt+Down on a Price cell opens the same menu. Two steps down choose 10 to 25. The filter kept the current lot, so the
		// grid scrolled to it. Back at the top the first Price cell is visible.
		grid.TopRow = 0;
		grid.LeftCol = PriceColumn;
		const auto priceCell = grid.CellRect({ PriceColumn, 0 });
		const auto inPrice = MAKELPARAM((priceCell.left + priceCell.right) / 2, (priceCell.top + priceCell.bottom) / 2);
		SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, inPrice);
		SendMessageW(window, WM_LBUTTONUP, 0, inPrice);
		SetFocus(window);
		openBands(2, pressAltDown);
		const int middle = countLots(
			[&](int row)
			{
				return priceIn(row, 10, 25);
			});
		expect(CheckedBands[0] && grid.GetColumnCondition(PriceColumn)->Op == TDataGridFilterOp::Between && grid.RowCount == middle &&
				LoggedDetails == std::format(L"Price: 10 to 25, {} lots shown", middle),
			"Alt+Down on Price did not choose 10 to 25");
		// All prices is below the separator, five steps down.
		openBands(5, pressAltDown);
		expect(!grid.HasColumnFilter(PriceColumn) && grid.RowCount == TNurseryStock::LotCount, "All prices did not clear the price range");

		SendMessageW(pushButton("ClearFilters"), BM_CLICK, 0, 0);
		type(findEditor, L"");
		grid.SelectCell({ 0, 0 });
		grid.TopRow = 0;
		grid.LeftCol = CommonNameColumn;
	}
};
