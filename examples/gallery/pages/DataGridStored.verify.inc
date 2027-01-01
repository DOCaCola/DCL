class TDataGridStoredPageCheck final : public TDataGridStoredPage
{
public:
	using TDataGridStoredPage::TDataGridStoredPage;

protected:
	bool OptionApplied() override
	{
		return !Demo<TDataGrid>("League").GetSortKeys().empty();
	}

	// Sorts, ranks, edits, filters, adds and removes clubs as a user does, and checks after each step that the stored
	// records and their form snapshot follow.
	void VerifyExample() override
	{
		const auto expect = [](bool ok, const char* failure)
		{
			if (!ok)
				throw std::logic_error(failure);
		};
		auto& grid = Demo<TDataGrid>("League");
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
		const auto clickAt = [window](const RECT& area)
		{
			const auto point = MAKELPARAM((area.left + area.right) / 2, (area.top + area.bottom) / 2);
			SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, point);
			SendMessageW(window, WM_LBUTTONUP, 0, point);
		};
		const auto clickCell = [&](int col, int row)
		{
			clickAt(grid.CellRect({ col, row }));
		};
		const auto clickOption = [this](const char* name)
		{
			SendMessageW(Control<TWinControl>(std::string("Views.Example.Options.") + name).GetHandle(), BM_CLICK, 0, 0);
		};
		const auto club = [&grid](int row)
		{
			return grid.GetDisplayText({ ClubColumn, row });
		};
		// The display row of a club, scrolled into view.
		const auto rowOf = [&](std::wstring_view name)
		{
			for (int row = 0; row < grid.RowCount; ++row)
			{
				if (club(row) == name)
				{
					grid.TopRow = std::max(0, row - 2);
					return row;
				}
			}
			throw std::logic_error("A club is missing from the table");
		};
		const auto storedCount = [&grid]
		{
			return grid.GetStoredRows()->GetRowCount();
		};
		const auto colorAt = [window](POINT point)
		{
			return PaintedColor(window, point);
		};
		const auto centerOf = [](const RECT& area)
		{
			return POINT{ (area.left + area.right) / 2, (area.top + area.bottom) / 2 };
		};

		// The page may come back with another club selected and scrolled into view.
		clickOption("Reset");
		grid.SelectCell({ ClubColumn, 0 });
		grid.TopRow = 0;
		expect(storedCount() == 18 && grid.Rows.GetCount() == 18 * FieldCount && grid.Rows.GetItem(0) == L"Ashford Rovers" &&
				club(0) == L"Ashford Rovers" && LoggedDetails == L"Table reset from the form: 18 clubs stored",
			"The clubs did not load from the form");

		// The Colors column shows the stored club color as a swatch, and the Last five cell of Ashford Rovers ("L W W D W")
		// starts with a red and a green dot. Plain letters return when the option is off.
		const auto firstColor = static_cast<COLORREF>(Number(0, ColorsField));
		expect(grid.Rows.GetItem(ColorsField) == std::to_wstring(firstColor) && colorAt(centerOf(grid.CellRect({ 1, 0 }))) == firstColor,
			"The Colors column did not show the stored club color");
		const auto formCell = grid.CellRect({ FormColumn, 0 });
		const auto dotColor = [&](int index)
		{
			return colorAt(centerOf(FormDot(formCell, index)));
		};
		expect(dotColor(0) == ResultColor(L'L') && dotColor(1) == ResultColor(L'W') && dotColor(3) == ResultColor(L'D'),
			"The recent form was not drawn as colored dots");
		clickOption("FormDots");
		expect(dotColor(0) != ResultColor(L'L') && dotColor(1) != ResultColor(L'W') && LoggedDetails == L"Recent form as letters",
			"Turning the dots off still drew them");
		clickOption("FormDots");
		expect(
			dotColor(1) == ResultColor(L'W') && LoggedDetails == L"Recent form drawn as colored dots", "Turning the dots on again did not draw them");

		// Heading clicks sort the view in both directions. The stored order stays alphabetical.
		clickAt(grid.CellRect({ ClubColumn, -1 }));
		clickAt(grid.CellRect({ ClubColumn, -1 }));
		expect(club(0) == L"Westbridge City" && ClubName(0) == L"Ashford Rovers" &&
				LoggedDetails == L"Sorted by Club, descending. The first stored club is still Ashford Rovers",
			"Clicking the Club heading twice did not sort the clubs in descending order");
		grid.ClearSort();

		clickOption("Option");
		expect(club(0) == L"Harbour City FC" && club(1) == L"Northgate United" && club(3) == L"Kingsbridge Town" &&
				LoggedDetails == L"Ranked by points, then wins",
			"Ranking did not put the leaders first");

		// Two more wins for Kingsbridge Town: played and points follow, and the club moves up to second.
		clickCell(WonColumn, rowOf(L"Kingsbridge Town"));
		press(VK_F2);
		type(L"10");
		const auto logged = LoggedCount;
		press(VK_RETURN);
		const int kingsbridge = grid.GetSourceRow(rowOf(L"Kingsbridge Town"));
		expect(Number(kingsbridge, WonField) == 10 && Number(kingsbridge, PlayedField) == 17 && Number(kingsbridge, PointsField) == 35 &&
				club(1) == L"Kingsbridge Town" && grid.Rows.GetItem(kingsbridge * FieldCount + PointsField) == L"35" && LoggedCount > logged,
			"Editing the wins did not update played, points and the ranking");

		// Points open no editor.
		clickCell(PointsColumn, rowOf(L"Harbour City FC"));
		press(VK_F2);
		expect(grid.GetEditor() == nullptr && LoggedDetails == L"Played and points follow the results", "Points opened an editor");

		// An empty result keeps the editor open.
		clickCell(GoalsForColumn, rowOf(L"Harbour City FC"));
		press(VK_F2);
		type(L"");
		press(VK_RETURN);
		expect(
			grid.GetEditor() != nullptr && Number(grid.GetSourceRow(rowOf(L"Harbour City FC")), GoalsForField) == 34, "An empty result was accepted");
		press(VK_ESCAPE);

		int unbeaten = 0;
		for (int row = 0; row < storedCount(); ++row)
		{
			TDataGridValue form;
			grid.GetStoredRows()->GetValue(row, FormField, form);
			unbeaten += form.Text.find(L'L') == std::wstring_view::npos;
		}
		clickOption("Unbeaten");
		expect(grid.RowCount == unbeaten && storedCount() == 18 && LoggedDetails == std::format(L"{} clubs unbeaten in their last five", unbeaten),
			"The unbeaten filter did not apply to the stored clubs");
		clickOption("Unbeaten");
		expect(grid.RowCount == 18 && LoggedDetails == L"All 18 clubs", "The unbeaten filter did not clear");

		// A club added from code joins the stored records and the form snapshot with its color. Removing it and one stored
		// club keeps the remaining records.
		clickOption("AddClub");
		expect(storedCount() == 19 && grid.RowCount == 19 && grid.Rows.GetCount() == 19 * FieldCount &&
				club(grid.GetCurrentCell().Row) == L"Redcliffe Town" && Number(18, ColorsField) == RGB(180, 40, 30) &&
				LoggedDetails == L"Added Redcliffe Town: 19 clubs stored",
			"Adding a club did not store it");
		clickOption("RemoveClub");
		expect(storedCount() == 18 && LoggedDetails == L"Removed Redcliffe Town: 18 clubs stored", "Removing the new club failed");
		clickCell(ClubColumn, rowOf(L"Saltcombe Athletic"));
		clickOption("RemoveClub");
		expect(storedCount() == 17 && grid.RowCount == 17 && grid.Rows.GetCount() == 17 * FieldCount &&
				LoggedDetails == L"Removed Saltcombe Athletic: 17 clubs stored",
			"Removing a stored club failed");

		clickOption("Option");
		expect(club(0) == L"Ashford Rovers" && LoggedDetails == L"Stored order", "Ranking off did not return to the stored order");
		clickOption("Reset");
		expect(storedCount() == 18 && grid.Rows == formTable && Number(grid.GetSourceRow(rowOf(L"Kingsbridge Town")), PointsField) == 29,
			"Reset did not restore the stored clubs");
		grid.SelectCell({ ClubColumn, 0 });
		grid.TopRow = 0;
	}
};
