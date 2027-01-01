class TDataGridColumnsPageCheck final : public TDataGridColumnsPage
{
public:
	using TDataGridColumnsPage::TDataGridColumnsPage;

protected:
	// The column menu as it opened. The posted keys then choose the item MenuSteps down the menu.
	static inline std::vector<std::wstring> OpenedColumns;
	static inline std::vector<bool> CheckedColumns;
	static inline int MenuSteps = 0;

	static void CALLBACK ColumnMenuOpened(HWINEVENTHOOK, DWORD, HWND window, LONG, LONG, DWORD, DWORD)
	{
		const auto menu = reinterpret_cast<HMENU>(SendMessageW(window, MN_GETHMENU, 0, 0));
		OpenedColumns.clear();
		CheckedColumns.clear();
		for (int index = 0; index < GetMenuItemCount(menu); ++index)
		{
			wchar_t caption[40]{};
			MENUITEMINFOW item{ sizeof(item) };
			item.fMask = MIIM_STATE | MIIM_STRING;
			item.dwTypeData = caption;
			item.cch = 40;
			GetMenuItemInfoW(menu, index, TRUE, &item);
			OpenedColumns.emplace_back(caption);
			CheckedColumns.push_back(item.fState & MFS_CHECKED);
		}
		for (int step = 0; step < MenuSteps; ++step)
			PostMessageW(window, WM_KEYDOWN, VK_DOWN, 0);
		PostMessageW(window, WM_KEYDOWN, VK_RETURN, 0);
	}

	bool OptionApplied() override
	{
		return Demo<TDataGrid>("Departures").RowSelect;
	}

	// Resizes and moves headings with the mouse, hides a column from the list with the keyboard, selects ranges with plain,
	// Shift and Ctrl clicks, switches the formats with the options and compares the displayed cells with the typed values,
	// books flights with the mouse and Enter, and watches the boarding bars move. Hides and shows a column from the heading
	// menu opened with the mouse and the keyboard, tabs to the headings and sorts with Enter, and selects the long delays.
	void VerifyExample() override
	{
		const auto expect = [](bool ok, const char* failure)
		{
			if (!ok)
				throw std::logic_error(failure);
		};
		auto& grid = Demo<TDataGrid>("Departures");
		const auto window = grid.GetHandle();
		TApplication app(GetContext());
		static constexpr int AirlineCol = 2, DestinationCol = 3, GateCol = 4, DateCol = 5, ScheduledCol = 6, ActualCol = 7, DelayCol = 8, FareCol = 9,
							 BookCol = 11;
		// Keys go through the message loop, so the form sees them before the grid does, as when the user types.
		const auto press = [&](UINT key)
		{
			PostMessageW(window, WM_KEYDOWN, key, 1);
			app.ProcessMessages();
		};
		const auto drag = [window](int from, int to, int y)
		{
			SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(from, y));
			SendMessageW(window, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(to, y));
			SendMessageW(window, WM_LBUTTONUP, 0, MAKELPARAM(to, y));
		};
		const auto heading = [&grid](int col)
		{
			return grid.CellRect({ col, -1 });
		};
		const auto caption = [&grid](int record)
		{
			return grid.Columns.Get(record).Caption;
		};
		const auto option = [this](const char* name)
		{
			return Control<TWinControl>(std::string("Views.Example.Options.") + name).GetHandle();
		};
		const auto click = [&grid, window](int col, int row, WPARAM keys)
		{
			const auto cell = grid.CellRect({ col, row });
			const auto point = MAKELPARAM((cell.left + cell.right) / 2, (cell.top + cell.bottom) / 2);
			SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON | keys, point);
			SendMessageW(window, WM_LBUTTONUP, keys, point);
		};
		const auto ranges = [this](std::wstring_view count)
		{
			return LoggedDetails.ends_with(std::format(L"({})", count));
		};
		expect(grid.RowCount == TDepartures::FlightCount && grid.ColCount == 12, "The board does not show every departure and column");
		expect(grid.Columns.Get(DelayCol).GetAlignment() == THeaderAlignment::Right &&
				grid.Columns.Get(DateCol).GetAlignment() == THeaderAlignment::Left &&
				grid.Columns.Get(1).Presentation == TDataGridPresentation::Image && Demo<TImageList>("TailIcons").GetCount() == 13,
			"Numbers are not aligned right, dates left, or the tails are missing");

		const int width = grid.GetColWidth(AirlineCol);
		const auto airline = heading(AirlineCol);
		drag(airline.right - 1, airline.right + MulDiv(30, GetDpiForWindow(window), 96), (airline.top + airline.bottom) / 2);
		expect(grid.GetColWidth(AirlineCol) > width && LoggedDetails.starts_with(L"Airline resized to ") && LoggedDetails.ends_with(L" px"),
			"Dragging the edge of Airline did not widen it and log the new width");
		grid.SetColWidth(AirlineCol, width);

		grid.LeftCol = DestinationCol;
		auto destination = heading(DestinationCol), gate = heading(DestinationCol + 1);
		drag(destination.left + 5, gate.right - 5, (destination.top + destination.bottom) / 2);
		expect(caption(DestinationCol) == L"Gate" && caption(DestinationCol + 1) == L"Destination" &&
				LoggedDetails == L"Destination moved from column 4 to 5",
			"Dragging Destination onto Gate did not move it");
		destination = heading(DestinationCol + 1);
		gate = heading(DestinationCol);
		drag(destination.left + 5, gate.left + 5, (destination.top + destination.bottom) / 2);
		expect(caption(DestinationCol) == L"Destination" && caption(DestinationCol + 1) == L"Gate",
			"Dragging Destination back did not restore the order");
		grid.LeftCol = AirlineCol;

		const auto shown = Demo<TCheckListBox>("ColumnsShown").GetHandle();
		SetFocus(shown);
		SendMessageW(shown, WM_KEYDOWN, VK_END, 0);
		SendMessageW(shown, WM_KEYDOWN, VK_SPACE, 0);
		SendMessageW(shown, WM_KEYUP, VK_SPACE, 0);
		expect(grid.ColCount == 11 && LoggedDetails == L"Book hidden", "Clearing Book in the list did not hide its column");
		SendMessageW(shown, WM_KEYDOWN, VK_SPACE, 0);
		SendMessageW(shown, WM_KEYUP, VK_SPACE, 0);
		expect(grid.ColCount == 12 && LoggedDetails == L"Book shown", "Checking Book again did not show its column");

		SendMessageW(option("Freeze"), BM_CLICK, 0, 0);
		expect(!grid.Columns.Get(0).Frozen && !grid.Columns.Get(1).Frozen && LoggedDetails == L"All columns scroll",
			"Freeze did not release the columns");
		SendMessageW(option("Freeze"), BM_CLICK, 0, 0);
		expect(grid.Columns.Get(0).Frozen && grid.Columns.Get(1).Frozen, "Freeze did not hold flight and tail again");

		// A heading drops at the edge nearest the pointer, so each drag aims at the far edge of the target heading. With Lock
		// frozen columns on, Flight and Tail keep their places when either heading is dragged past the other, while a scrolling
		// column still moves. With the lock off, Flight and Tail trade places again.
		const auto dragHeading = [&](int from, int to)
		{
			const auto source = heading(from), target = heading(to);
			drag((source.left + source.right) / 2, from < to ? target.right - 5 : target.left + 5, (source.top + source.bottom) / 2);
		};
		grid.LeftCol = DestinationCol;
		SendMessageW(option("LockFrozen"), BM_CLICK, 0, 0);
		expect(grid.LockFrozenColumns && LoggedDetails == L"Frozen columns locked in place", "Lock frozen columns did not lock the frozen block");
		const auto lockedCount = LoggedCount;
		dragHeading(0, 1);
		dragHeading(1, 0);
		expect(caption(0) == L"Flight" && caption(1) == L"Tail" && LoggedCount == lockedCount, "A locked frozen column moved");
		dragHeading(DestinationCol, GateCol);
		expect(caption(DestinationCol) == L"Gate" && LoggedDetails == L"Destination moved from column 4 to 5",
			"The lock stopped a scrolling column from moving");
		dragHeading(DestinationCol + 1, DestinationCol);
		expect(caption(DestinationCol) == L"Destination", "Dragging Destination back did not restore the order");
		SendMessageW(option("LockFrozen"), BM_CLICK, 0, 0);
		expect(!grid.LockFrozenColumns && LoggedDetails == L"Frozen columns can be reordered", "Lock frozen columns did not release the block");
		dragHeading(0, 1);
		expect(caption(0) == L"Tail" && caption(1) == L"Flight" && LoggedDetails == L"Flight moved from column 1 to 2",
			"Without the lock, Flight did not move onto Tail");
		dragHeading(1, 0);
		expect(caption(0) == L"Flight" && caption(1) == L"Tail", "Dragging Flight back did not restore the order");

		// While the scrolling columns sit behind Flight and Tail, a stronger line marks the frozen edge. Scrolled fully left,
		// the edge looks like any other column edge.
		const auto strong = SystemColor(IsDarkModeEnabled() ? COLOR_3DHIGHLIGHT : COLOR_3DDKSHADOW);
		grid.SelectCell({ AirlineCol, 0 });
		grid.TopRow = 0;
		grid.LeftCol = AirlineCol;
		const auto airlineCell = grid.CellRect({ AirlineCol, 1 });
		const POINT frozenEdge{ airlineCell.left - 1, (airlineCell.top + airlineCell.bottom) / 2 },
			gateEdge{ grid.CellRect({ GateCol, 1 }).left - 1, frozenEdge.y };
		const auto ordinaryEdge = [&]
		{
			const auto color = PaintedColor(window, frozenEdge);
			return color != strong && color == PaintedColor(window, gateEdge);
		};
		expect(ordinaryEdge(), "The frozen edge is not an ordinary column edge while the board is scrolled fully left");
		SendMessageW(window, WM_HSCROLL, SB_LINERIGHT, 0);
		expect(grid.LeftCol == DestinationCol && PaintedColor(window, frozenEdge) == strong &&
				PaintedColor(window, { airlineCell.left - MulDiv(2, GetDpiForWindow(window), 96), frozenEdge.y }) == strong,
			"Scrolling right did not mark the frozen edge");
		SendMessageW(window, WM_HSCROLL, SB_LEFT, 0);
		expect(grid.LeftCol == AirlineCol && ordinaryEdge(), "Scrolling back did not restore the ordinary frozen edge");

		int delayed = 0;
		while (!IsLongDelay(delayed))
			++delayed;
		const int normal = grid.GetRowHeight(0);
		SendMessageW(option("TallDelays"), BM_CLICK, 0, 0);
		expect(grid.GetRowHeight(delayed) > normal && grid.GetRowHeight(0) == normal, "Long delays did not get taller rows");
		SendMessageW(option("TallDelays"), BM_CLICK, 0, 0);
		expect(grid.GetRowHeight(delayed) == normal, "Turning off long delays did not restore the row height");

		grid.TopRow = 0;
		click(0, 1, 0);
		expect(ranges(L"1 cell in 1 range"), "A click did not select one cell");
		click(1, 3, MK_SHIFT);
		expect(ranges(L"6 cells in 1 range"), "Shift+click did not extend the range");
		click(0, 5, MK_CONTROL);
		expect(ranges(L"7 cells in 2 ranges") && grid.GetSelection().size() == 2, "Ctrl+click did not add a second range");
		SendMessageW(option("MultiSelect"), BM_CLICK, 0, 0);
		click(1, 6, MK_CONTROL);
		expect(ranges(L"1 cell in 1 range"), "Ctrl+click added a range with several ranges off");
		SendMessageW(option("MultiSelect"), BM_CLICK, 0, 0);

		// The log lists the typed values of the current flight.
		click(AirlineCol, 2, 0);
		expect(LoggedDetails.starts_with(Describe(2)) && LoggedDetails.starts_with(L"SK 636 to Copenhagen: date 2026-12-15, scheduled 06:30"),
			"Clicking a flight did not log its typed values");
		SendMessageW(window, WM_KEYDOWN, VK_DOWN, 0);
		expect(grid.GetCurrentCell().Row == 3 && LoggedDetails.starts_with(Describe(3)), "Down did not select and log the next flight");

		int cancelled = 0;
		while (!departures->IsCancelled(cancelled))
			++cancelled;
		expect(grid.GetDisplayText({ ActualCol, cancelled }).empty() && grid.GetDisplayText({ DelayCol, cancelled }).empty() &&
				!grid.GetDisplayText({ ScheduledCol, cancelled }).empty() && departures->Boarded(cancelled) < 0,
			"A cancelled flight does not show blank cells");

		// Page Down moves the current flight and scrolls the board, and a format switch keeps both.
		SetFocus(window);
		SendMessageW(window, WM_KEYDOWN, VK_NEXT, 0);
		SendMessageW(window, WM_KEYDOWN, VK_NEXT, 0);
		const auto current = grid.GetCurrentCell();
		const int top = grid.TopRow;
		expect(current.Row > 3 && top > 0, "Page Down did not move down the board");
		const auto kept = [&]
		{
			return grid.GetCurrentCell() == current && grid.TopRow == top && grid.IsSelected(current);
		};
		SendMessageW(option("Iso"), BM_CLICK, 0, 0);
		expect(grid.GetDisplayText({ DateCol, 0 }) == L"2026-12-15" && grid.GetDisplayText({ ScheduledCol, 1 }) == L"06:15:00" &&
				LoggedDetails == L"Dates and times: ISO 8601" && kept(),
			"ISO 8601 did not reformat the dates and times or lost the selected flight");
		SendMessageW(option("Cents"), BM_CLICK, 0, 0);
		expect(grid.GetDisplayText({ FareCol, current.Row }).find_first_of(L".,") != std::wstring::npos && kept(),
			"Fares with cents lost the selected flight or the scroll position");
		SendMessageW(option("Cents"), BM_CLICK, 0, 0);
		expect(kept(), "Fares in whole units lost the selected flight or the scroll position");
		SendMessageW(option("Regional"), BM_CLICK, 0, 0);
		SYSTEMTIME day{ .wYear = 2026, .wMonth = 12, .wDay = 15 };
		wchar_t shortDate[80]{};
		GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, DATE_SHORTDATE, &day, nullptr, shortDate, 80, nullptr);
		expect(grid.GetDisplayText({ DateCol, 0 }) == shortDate, "Regional settings did not show the short date");
		SendMessageW(option("DayMonth"), BM_CLICK, 0, 0);
		expect(grid.Columns.Get(DateCol).Format == L"ddd d MMM" && grid.Columns.Get(ScheduledCol).Format == L"HH:mm",
			"Weekday and month did not restore the pictures");

		// A click on a Book button raises OnCellClick with the flight's fare as shown. Enter on the next one, a cancelled flight,
		// is refused, and Enter on the one after it books.
		grid.TopRow = 0;
		grid.LeftCol = BookCol;
		click(BookCol, 2, 0);
		expect(LoggedDetails == std::format(L"Book SK 636 to Copenhagen at {}", grid.GetDisplayText({ FareCol, 2 })),
			"The Book button did not raise OnCellClick");
		press(VK_DOWN);
		press(VK_RETURN);
		expect(cancelled == 3 && grid.GetCurrentCell().Row == 3 && LoggedDetails == L"LH 232 to Rome is cancelled",
			"Booking a cancelled flight was not refused");
		press(VK_DOWN);
		press(VK_RETURN);
		expect(LoggedDetails.starts_with(L"Book ") && LoggedDetails.ends_with(grid.GetDisplayText({ FareCol, 4 })) && grid.GetCurrentCell().Row == 4,
			"Enter on a Book button did not raise OnCellClick");

		// The boarding timer moves the three boarding flights on and starts the next when one is complete.
		const int boarding = departures->Boarded(8);
		for (int wait = 0; wait < 40 && departures->Boarded(8) == boarding; ++wait)
		{
			Sleep(50);
			app.ProcessMessages();
		}
		expect(departures->Boarded(8) > boarding, "The boarding timer did not move the boarding bar");
		SendMessageW(option("LiveBoarding"), BM_CLICK, 0, 0);
		expect(!Demo<TTimer>("Boarding").Enabled && LoggedDetails == L"Boarding paused", "Live boarding did not pause the timer");
		SendMessageW(option("LiveBoarding"), BM_CLICK, 0, 0);
		expect(Demo<TTimer>("Boarding").Enabled && LoggedDetails == L"Boarding goes on", "Live boarding did not restart the timer");

		// A right-click on the Gate heading opens the column menu with every column checked, and choosing Gate hides it in
		// the board and in the list.
		const auto openMenu = [&](int item, auto open)
		{
			MenuSteps = item + 1;
			const auto hook = SetWinEventHook(EVENT_SYSTEM_MENUPOPUPSTART, EVENT_SYSTEM_MENUPOPUPSTART, nullptr, ColumnMenuOpened,
				GetCurrentProcessId(), GetCurrentThreadId(), WINEVENT_OUTOFCONTEXT);
			open();
			UnhookWinEvent(hook);
		};
		const auto& list = Demo<TCheckListBox>("ColumnsShown");
		grid.TopRow = 0;
		grid.LeftCol = AirlineCol;
		const auto gateHeading = heading(GateCol);
		const auto onGate = MAKELPARAM((gateHeading.left + gateHeading.right) / 2, (gateHeading.top + gateHeading.bottom) / 2);
		openMenu(GateCol,
			[&]
			{
				SendMessageW(window, WM_RBUTTONDOWN, MK_RBUTTON, onGate);
				SendMessageW(window, WM_RBUTTONUP, 0, onGate);
			});
		expect(OpenedColumns ==
					std::vector<std::wstring>{ L"Flight", L"Tail", L"Airline", L"Destination", L"Gate", L"Date", L"Scheduled", L"Actual",
						L"Delay (min)", L"Fare", L"Boarding", L"Book" } &&
				std::ranges::count(CheckedColumns, true) == 12,
			"A right-click on a heading did not open the column menu");
		expect(grid.ColCount == 11 && caption(GateCol) == L"Gate" && !grid.Columns.Get(GateCol).Visible && !list.CheckedIndices.Contains(GateCol) &&
				LoggedDetails == L"Gate hidden",
			"Choosing Gate in the column menu did not hide it");

		// Tab moves from a flight to the Airline heading and keeps the selection. Right moves to the Destination heading, and
		// Enter sorts by it with the chosen flight kept. Shift+Tab returns to the rows, where Down moves to the next flight.
		BYTE keys[256]{};
		GetKeyboardState(keys);
		const auto withShift = [&](auto send)
		{
			const auto shift = keys[VK_SHIFT];
			keys[VK_SHIFT] = 0x80;
			SetKeyboardState(keys);
			send();
			keys[VK_SHIFT] = shift;
			SetKeyboardState(keys);
		};
		click(AirlineCol, 1, 0);
		const auto chosen = grid.GetCurrentCell();
		press(VK_TAB);
		expect(GetFocus() == window && grid.GetCurrentCell() == chosen, "Tab did not move from the flight to its heading");
		const auto flight = grid.GetRowId(chosen.Row);
		press(VK_RIGHT);
		press(VK_RETURN);
		expect(grid.GetSortIndicator(DestinationCol) == TListSortIndicator::Ascending && grid.GetRowId(grid.GetCurrentCell().Row) == flight,
			"Enter on the Destination heading did not sort the board");
		withShift(
			[&]
			{
				press(VK_TAB);
			});
		const int sortedRow = grid.GetCurrentCell().Row;
		press(VK_DOWN);
		expect(GetFocus() == window && grid.GetCurrentCell().Row == sortedRow + 1, "Shift+Tab did not return from the headings to the rows");
		grid.ClearSort();

		// Shift+F10 on a heading reached with Tab opens the same menu, now with Gate unchecked, and choosing Gate shows it again.
		press(VK_TAB);
		openMenu(GateCol,
			[&]
			{
				withShift(
					[&]
					{
						PostMessageW(window, WM_SYSKEYDOWN, VK_F10, 1);
						app.ProcessMessages();
					});
			});
		expect(!CheckedColumns[GateCol] && std::ranges::count(CheckedColumns, true) == 11 && grid.ColCount == 12 &&
				list.CheckedIndices.Contains(GateCol) && LoggedDetails == L"Gate shown",
			"Shift+F10 on a heading did not open the column menu and show Gate");

		SendMessageW(option("HeadingsTab"), BM_CLICK, 0, 0);
		expect(!grid.HeaderTabStop && LoggedDetails == L"Tab leaves the board", "The option did not take the headings out of the tab order");
		SetFocus(window);
		press(VK_TAB);
		expect(GetFocus() != window, "Tab did not leave the board without heading stops");
		SendMessageW(option("HeadingsTab"), BM_CLICK, 0, 0);
		expect(grid.HeaderTabStop, "The option did not put the headings back in the tab order");

		// Select long delays turns on whole-row selection and selects every flight 45 minutes or more late from code.
		SendMessageW(option("SelectDelays"), BM_CLICK, 0, 0);
		std::vector<int> late;
		for (int row = 0; row < grid.RowCount; ++row)
		{
			if (IsLongDelay(grid.GetSourceRow(row)))
				late.push_back(row);
		}
		expect(grid.RowSelect && Control<TCheckBox>("Views.Example.Options.Option").Checked && grid.GetSelectedRows() == late &&
				grid.GetFocusedRow() == late.front() && LoggedDetails == std::format(L"{} flights with long delays selected", late.size()),
			"Select long delays did not select the late flights");
		SendMessageW(option("Option"), BM_CLICK, 0, 0);

		// Ctrl+A selects every cell and Ctrl+C copies them, then Ctrl+Insert copies them again behind a heading line. In
		// whole-row mode Ctrl+Down moves the current row alone, Ctrl+Space adds it, and Ctrl+C copies the two rows. The
		// clipboard text from before the checks comes back at the end. Live boarding pauses, because its timer changes copied cells.
		SendMessageW(option("LiveBoarding"), BM_CLICK, 0, 0);
		const bool hadText = app.Clipboard.ContainsText();
		const std::wstring savedText = hadText ? app.Clipboard.GetText() : std::wstring();
		const auto withControl = [&](UINT key)
		{
			const auto control = keys[VK_CONTROL];
			keys[VK_CONTROL] = 0x80;
			SetKeyboardState(keys);
			PostMessageW(window, WM_KEYDOWN, key, 1);
			PostMessageW(window, WM_KEYUP, key, 0xC0000001);
			app.ProcessMessages();
			keys[VK_CONTROL] = control;
			SetKeyboardState(keys);
		};
		grid.TopRow = 0;
		click(AirlineCol, 0, 0);
		withControl('A');
		withControl('C');
		const auto cellsCopy = app.Clipboard.GetText();
		expect(grid.GetSelection().size() == 1 && LoggedDetails == std::format(L"Copied {} rows of 12 columns", TDepartures::FlightCount) &&
				!cellsCopy.starts_with(L"Flight\t"),
			"Ctrl+A and Ctrl+C did not copy every flight");

		SendMessageW(option("CopyHeadings"), BM_CLICK, 0, 0);
		expect(grid.ClipboardCopy == TDataGridClipboardCopy::CellsWithHeadings && LoggedDetails == L"Copies start with the headings",
			"Copy with headings did not switch ClipboardCopy");
		SetFocus(window);
		withControl(VK_INSERT);
		const auto headedCopy = app.Clipboard.GetText();
		expect(LoggedDetails == std::format(L"Copied {} rows of 12 columns with headings", TDepartures::FlightCount) &&
				headedCopy.starts_with(L"Flight\tTail\tAirline\t") && headedCopy.ends_with(cellsCopy),
			"Ctrl+Insert with headings did not put the heading line in front of the cells");
		SendMessageW(option("CopyHeadings"), BM_CLICK, 0, 0);
		expect(grid.ClipboardCopy == TDataGridClipboardCopy::Cells && LoggedDetails == L"Copies hold the cells only",
			"Copy with headings did not switch back to the cells");

		SendMessageW(option("Option"), BM_CLICK, 0, 0);
		SetFocus(window);
		click(AirlineCol, 1, 0);
		withControl(VK_DOWN);
		expect(grid.GetFocusedRow() == 2 && grid.GetSelectedRows() == std::vector<int>{ 1 }, "Ctrl+Down did not move the current row alone");
		withControl(VK_SPACE);
		expect(grid.GetSelectedRows() == std::vector<int>{ 1, 2 }, "Ctrl+Space did not add the current row");
		withControl('C');
		expect(LoggedDetails == L"Copied 2 rows of 12 columns", "Ctrl+C did not copy the two selected rows");
		SendMessageW(option("Option"), BM_CLICK, 0, 0);
		if (hadText)
			app.Clipboard.Text = savedText;
		else
			app.Clipboard.Clear();
		SendMessageW(option("LiveBoarding"), BM_CLICK, 0, 0);

		grid.SelectCell({ 0, 0 });
		grid.TopRow = 0;
		grid.LeftCol = AirlineCol;
	}
};
