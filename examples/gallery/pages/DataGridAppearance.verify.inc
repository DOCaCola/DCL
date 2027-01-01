class TDataGridAppearancePageCheck final : public TDataGridAppearancePage
{
public:
	using TDataGridAppearancePage::TDataGridAppearancePage;

protected:
	bool OptionApplied() override
	{
		return lateOnly;
	}

	// Clicks, arrow keys, F2 and typing as a user does, then reads the painted colors of the badges and the status cells.
	void VerifyExample() override
	{
		const auto expect = [](bool ok, const char* failure)
		{
			if (!ok)
				throw std::logic_error(failure);
		};
		using T = TTrainTimetable;
		auto& grid = Demo<TDataGrid>("Timetable");
		const auto window = grid.GetHandle();
		TApplication app(GetContext());
		const auto press = [&](UINT key)
		{
			PostMessageW(GetFocus(), WM_KEYDOWN, key, 1);
			app.ProcessMessages();
		};
		// Replaces the focused field's text by typing.
		const auto type = [&](std::wstring_view text)
		{
			SendMessageW(GetFocus(), EM_SETSEL, 0, -1);
			PostMessageW(GetFocus(), WM_CHAR, VK_BACK, 1);
			for (const auto character : text)
				PostMessageW(GetFocus(), WM_CHAR, character, 1);
			app.ProcessMessages();
		};
		const auto center = [](const RECT& area)
		{
			return POINT{ (area.left + area.right) / 2, (area.top + area.bottom) / 2 };
		};
		const auto clickAt = [window](POINT point)
		{
			SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(point.x, point.y));
			SendMessageW(window, WM_LBUTTONUP, 0, MAKELPARAM(point.x, point.y));
		};
		const auto clickCell = [&](int col, int row)
		{
			clickAt(center(grid.CellRect({ col, row })));
		};
		const auto clickOption = [this](const char* name)
		{
			SendMessageW(Control<TWinControl>(std::string("Views.Example.Options.") + name).GetHandle(), BM_CLICK, 0, 0);
		};
		const auto current = [&grid](int col, int row)
		{
			return grid.GetCurrentCell() == TGridCoord{ col, row };
		};
		const auto colorAt = [window](POINT point)
		{
			return PaintedColor(window, point);
		};
		const auto dpi = *grid.GetWindowDpi();
		// A point inside the badge of a train, near its left end.
		const auto badgePoint = [&](int row)
		{
			const auto area = grid.CellRect({ 0, row });
			return POINT{ area.left + LogicalToPixels(TLogicalSize{ 8, 0 }, dpi).Width, center(area).y };
		};
		// A point in a cell's background to the right of its text.
		const auto fillPoint = [&](int col, int row)
		{
			const auto area = grid.CellRect({ col, row });
			return POINT{ area.right - LogicalToPixels(TLogicalSize{ 5, 0 }, dpi).Width, center(area).y };
		};
		// Each note row lies directly below its train.
		const auto notesFollowTrains = [&]
		{
			for (int row = 1; row < grid.RowCount; ++row)
			{
				const int source = grid.GetSourceRow(row);
				if (timetable->IsNote(source) && timetable->TrainRow(source) != grid.GetSourceRow(row - 1))
					return false;
			}
			return !timetable->IsNote(grid.GetSourceRow(0));
		};
		// Display rows in timetable order: 0 IC 2213 and 1 its note, 2 ICE 1007 and 3 its note, 4 RE 4421, 5 EC 7,
		// 6 ICE 1029 (cancelled) and 7 its note, 8 IC 2025.
		constexpr int Destination = 1, Hamburg = 2, Bremen = 3, Osnabrueck = 4, Muenster = 5, Koeln = 8, Platform = 9, Status = 10;

		// The page may come back with another train selected and scrolled into view.
		clickOption("Reset");
		grid.SelectCell({ 1, 0 });
		grid.TopRow = 0;
		const auto height = [](const RECT& area)
		{
			return area.bottom - area.top;
		};
		const int headerHeight = height(grid.CellRect({ 1, -1 }));
		expect(grid.RowCount == T::RowCount && LoggedDetails == L"Timetable reset", "The timetable did not load");
		expect(headerHeight > 2 * height(grid.CellRect({ 1, 0 })), "The vertical station names did not make the header taller");

		expect(colorAt(badgePoint(0)) == BadgeColor(L"IC 2213") && colorAt(badgePoint(2)) == BadgeColor(L"ICE 1007"),
			"OnDrawCell did not paint the train badges");
		// The status column is the last one, and in a narrow grid part of it lies beyond the right edge. Selecting the first
		// train's status reveals the column, as the arrow keys would.
		grid.SelectCell({ Status, 0 });
		expect(colorAt(fillPoint(Status, 2)) == DelayFill && colorAt(fillPoint(Status, 5)) == SlightDelayFill &&
				colorAt(fillPoint(Status, 6)) == CancelledFill,
			"OnCellStyle did not color the delays and the cancellation");
		grid.SelectCell({ 1, 0 });
		grid.LeftCol = 0;

		// The Train column is not selectable, by click or by key.
		clickCell(1, 2);
		expect(current(1, 2) && LoggedDetails == L"ICE 1007 to Frankfurt (M) Hbf, Destination Frankfurt (M) Hbf",
			"Clicking a destination did not select it");
		clickCell(0, 4);
		press(VK_LEFT);
		expect(current(1, 2) && !grid.GetCellState({ 0, 0 }).Selectable, "The Train column took the selection");

		// RE 4421 stops only in Bremen and Osnabrück, so the arrow keys pass over the empty stations.
		clickCell(1, 4);
		press(VK_RIGHT);
		expect(current(Bremen, 4) && grid.GetCellState({ Hamburg, 4 }).Empty && LoggedDetails == L"RE 4421 to Osnabrück Hbf, Bremen Hbf 07:35",
			"Right did not skip the station RE 4421 passes");
		press(VK_RIGHT);
		press(VK_RIGHT);
		expect(current(Platform, 4) && LoggedDetails == L"RE 4421 to Osnabrück Hbf, Platform 3", "Right did not skip the stations after Osnabrück");

		// A platform change is typed with F2 and painted in its own color. Enter logs the edit, then moves down and logs
		// the next train. An empty platform keeps the editor open.
		press(VK_F2);
		type(L"5");
		auto logged = LoggedCount;
		press(VK_RETURN);
		expect(timetable->Platform(4) == L"5" && LoggedCount == logged + 2 && current(Platform, 5) && LoggedDetails == L"EC 7 to Chur, Platform 13",
			"Typing a platform did not change it");
		clickCell(Osnabrueck, 4);
		expect(current(Osnabrueck, 4) && colorAt(fillPoint(Platform, 4)) == PlatformChangeFill, "The changed platform has no color of its own");
		clickCell(Platform, 4);
		press(VK_F2);
		type(L"");
		press(VK_RETURN);
		expect(grid.GetEditor() != nullptr && timetable->Platform(4) == L"5", "An empty platform was accepted");
		press(VK_ESCAPE);
		expect(grid.GetEditor() == nullptr, "Escape did not close the platform editor");

		// ICE 1029 is cancelled. Its cells ignore clicks and keys, except its status.
		clickCell(Platform, 6);
		expect(current(Platform, 4) && !grid.GetCellState({ Platform, 6 }).Enabled && !grid.CanEdit({ Platform, 6 }),
			"Clicking the cancelled train's platform selected it");
		clickCell(Status, 6);
		expect(current(Status, 6) && LoggedDetails == L"ICE 1029 to München Hbf, Status Cancelled",
			"Clicking the cancelled train's status did not select it");
		clickCell(Bremen, 5);
		press(VK_DOWN);
		expect(grid.GetCurrentCell().Row > 6, "Down stopped on the cancelled train");

		// The note below IC 2213 is one cell across the row. A click anywhere on it selects it, and F2 edits the whole note.
		const auto span = grid.GetCellSpan({ Muenster, 1 });
		const auto noteArea = grid.CellRect({ Muenster, 1 });
		expect(span.Origin == TGridCoord{ 0, 1 } && span.ColumnSpan == grid.ColCount && noteArea.left == grid.CellRect({ 0, 0 }).left &&
				noteArea.right == grid.CellRect({ Status, 0 }).right,
			"The note is not merged across the row");
		clickAt(center(noteArea));
		expect(current(0, 1) && LoggedDetails.starts_with(L"Note on IC 2213: Through train"), "Clicking the note did not select it");
		press(VK_F2);
		RECT editor{};
		expect(grid.GetEditor() != nullptr && GetWindowRect(grid.GetEditor()->GetHandle(), &editor) &&
				editor.right - editor.left > (noteArea.right - noteArea.left) / 2,
			"F2 did not open an editor across the note");
		type(L"Through train to Koblenz Hbf as IC 2013.");
		logged = LoggedCount;
		press(VK_RETURN);
		expect(timetable->Note(1) == L"Through train to Koblenz Hbf as IC 2013." && LoggedCount == logged + 2, "Typing did not change the note");

		// The selected train gets five more minutes of delay, from its status or from its note.
		clickCell(Status, 2);
		clickOption("DelayTrain");
		expect(grid.GetDisplayText({ Status, 2 }) == L"+12 min" && LoggedDetails == L"ICE 1007 is now 12 minutes late",
			"Delay did not reach the status");
		clickAt(center(grid.CellRect({ Muenster, 3 })));
		clickOption("DelayTrain");
		expect(current(0, 3) && grid.GetDisplayText({ Status, 2 }) == L"+17 min", "Delay on a note did not reach its train");

		// Cancelling IC 2025 disables its times and moves the current cell to one that can be selected.
		clickCell(Bremen, 8);
		clickOption("CancelTrain");
		expect(!grid.GetCellState({ Bremen, 8 }).Enabled && grid.GetDisplayText({ Status, 8 }) == L"Cancelled" &&
				grid.GetCellState(grid.GetCurrentCell()).CanSelect() && LoggedDetails == L"IC 2025 is cancelled. Its times and platform are disabled",
			"Cancel did not disable the train");

		// Late trains only keeps six trains and the notes of two of them.
		clickOption("Option");
		expect(
			lateOnly && grid.RowCount == 8 && notesFollowTrains() && LoggedDetails == L"Late trains only: 8 rows", "The late filter did not apply");
		clickOption("Option");
		expect(!lateOnly && grid.RowCount == T::RowCount && LoggedDetails == L"All trains: 16 rows", "The late filter did not clear");

		// Sorting by the time in Köln keeps each note below its train.
		clickAt(center(grid.CellRect({ Koeln, -1 })));
		expect(grid.GetSortKeys().size() == 1 && notesFollowTrains(), "Sorting separated a note from its train");
		grid.ClearSort();

		clickOption("VerticalNames");
		expect(height(grid.CellRect({ 1, -1 })) < headerHeight && !grid.Columns.Get(Hamburg).VerticalHeader &&
				LoggedDetails == L"Station names across, cut to the column width",
			"Turning the vertical names off kept the tall header");
		clickOption("VerticalNames");
		expect(height(grid.CellRect({ 1, -1 })) == headerHeight && LoggedDetails == L"Station names read upward",
			"The vertical names did not come back");

		// The badge of the first train must be in view.
		grid.TopRow = 0;
		clickOption("DrawBadges");
		expect(colorAt(badgePoint(0)) != BadgeColor(L"IC 2213") && LoggedDetails == L"Train names as plain text", "The badges stayed");
		clickOption("DrawBadges");
		expect(colorAt(badgePoint(0)) == BadgeColor(L"IC 2213"), "The badges did not come back");

		clickOption("MergeNotes");
		expect(grid.GetCellSpan({ Muenster, 1 }).ColumnSpan == 1 && grid.GetCellState({ Muenster, 1 }).Empty &&
				grid.GetDisplayText({ 0, 1 }).starts_with(L"Through train") && LoggedDetails == L"Notes in the Train column only",
			"Unmerged notes did not stay in the Train column");
		clickOption("MergeNotes");
		expect(grid.GetCellSpan({ Muenster, 1 }).ColumnSpan == grid.ColCount, "The notes were not merged again");

		clickOption("Reset");
		expect(timetable->Platform(4) == L"3" && !timetable->IsCancelled(8) && timetable->Delay(2) == 7, "Reset did not restore the timetable");

		// Up and Down pass through a merged note and come out in the Destination column the note was entered from.
		grid.TopRow = 0;
		clickCell(Destination, 0);
		press(VK_DOWN);
		expect(current(0, 1) && grid.GetCellSpan({ Destination, 1 }).ColumnSpan == grid.ColCount, "Down from a train did not select its note");
		press(VK_DOWN);
		expect(current(Destination, 2), "Down from a note did not reach the next train's destination");
		press(VK_UP);
		expect(current(0, 1), "Up from a train did not return to the note above");
		press(VK_UP);
		expect(current(Destination, 0), "Up from a note did not return to the first train's destination");

		// Right within the first train reveals the whole row.
		VerifySmoothScroll(grid, { Destination, 0 }, VK_RIGHT);
		grid.SelectCell({ 1, 0 });
		grid.TopRow = 0;
	}
};
