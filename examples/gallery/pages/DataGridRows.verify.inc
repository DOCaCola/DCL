class TDataGridRowsPageCheck final : public TDataGridRowsPage
{
public:
	using TDataGridRowsPage::TDataGridRowsPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TDataGrid>("Readings").RowSelect;
	}

	// Switches the row count with the radio buttons, types a reading number and jumps to it, pages down with the keyboard,
	// turns the wheel, finds stations by typing their names, activates readings with Enter and a double-click, and reverses
	// the source order with heading clicks, as a user does.
	void VerifyExample() override
	{
		const auto expect = [](bool ok, const char* failure)
		{
			if (!ok)
				throw std::logic_error(failure);
		};
		auto& grid = Demo<TDataGrid>("Readings");
		auto& jump = Demo<TNumericUpDown>("JumpRow");
		const auto window = grid.GetHandle();
		TApplication app(GetContext());
		const auto choose = [this](const char* name)
		{
			SendMessageW(Control<TRadioButton>(std::string("Views.Example.Options.") + name).GetHandle(), BM_CLICK, 0, 0);
		};
		expect(grid.RowCount == 1'000'000 && grid.ColCount == 11, "The grid does not show a million readings");

		// The sky picture, the warmth swatch and the humidity bar read their integers from the same computed source, and the
		// station name shows the icon of its place. The first day of the year shows the moon at night and the sun in the
		// afternoon somewhere.
		const auto columns = grid.Columns;
		expect(columns.Get(3).Presentation == TDataGridPresentation::Image && columns.Get(5).Presentation == TDataGridPresentation::Color &&
				columns.Get(6).Presentation == TDataGridPresentation::Progress && Demo<TImageList>("ReadingIcons").GetCount() == 11,
			"The sky, warmth and humidity columns are not graphical");
		TDataGridValue zugspitze;
		readings->GetValue(2, TWeatherReadings::PlaceField, zugspitze);
		expect(columns.Get(1).ImageField == TWeatherReadings::PlaceField && zugspitze.Integer == static_cast<int>(TWeatherReadings::TPlace::Mountain),
			"The station column does not show the place icons");
		const auto skies = [&](int firstHour, int lastHour, TWeatherReadings::TSky wanted)
		{
			int count = 0;
			for (int row = firstHour * 12; row < lastHour * 12; ++row)
			{
				TDataGridValue sky;
				readings->GetValue(row, TWeatherReadings::SkyField, sky);
				if (sky.Integer == static_cast<int>(wanted))
					++count;
			}
			return count;
		};
		expect(skies(0, 7, TWeatherReadings::TSky::ClearNight) > 0 && skies(7, 19, TWeatherReadings::TSky::ClearNight) == 0 &&
				skies(12, 17, TWeatherReadings::TSky::Clear) + skies(12, 17, TWeatherReadings::TSky::PartlyCloudy) > 0,
			"The sky pictures do not follow day and night");
		choose("Rows10k");
		expect(grid.RowCount == 10'000 && LoggedDetails == L"10,000 readings" && jump.Value.GetCoefficient() == 10'000,
			"Choosing 10,000 readings did not shorten the grid and the jump range");
		choose("Rows1M");
		expect(grid.RowCount == 1'000'000 && LoggedDetails == L"1,000,000 readings", "Choosing a million readings did not restore the grid");

		SetFocus(jump.GetHandle());
		const auto editor = GetFocus();
		SendMessageW(editor, EM_SETSEL, 0, -1);
		for (const wchar_t digit : std::wstring_view(L"123456"))
			SendMessageW(editor, WM_CHAR, digit, 1);
		// The field takes the typed number when Enter is pressed or the focus moves on, as a click on Jump does.
		SendMessageW(editor, WM_CHAR, VK_RETURN, 1);
		expect(jump.Value.GetCoefficient() == 123'456, "Typing a reading number did not set the jump field");
		SendMessageW(Demo<TButton>("Jump").GetHandle(), BM_CLICK, 0, 0);
		expect(grid.TopRow == 123'455 && grid.GetCurrentCell().Row == 123'455, "Jump did not scroll to the reading and select it");
		expect(LoggedDetails == Describe(123'455) && Demo<TLabel>("JumpTime").GetCaption().ends_with(L" ms"),
			"Jump did not log the reading or show its time");

		SetFocus(window);
		SendMessageW(window, WM_KEYDOWN, VK_NEXT, 0);
		const int paged = grid.GetCurrentCell().Row;
		expect(paged > 123'456 && LoggedDetails == Describe(paged), "Page Down did not move the selection by a page and log it");
		const int top = grid.TopRow;
		TurnWheel(window, 1);
		expect(grid.TopRow == top + 3, "The mouse wheel did not scroll three readings");

		SendMessageW(Demo<TButton>("Repaint").GetHandle(), BM_CLICK, 0, 0);
		expect(Demo<TLabel>("RepaintTime").GetCaption().ends_with(L" ms") && LoggedDetails.starts_with(L"Repainted in "),
			"Repaint did not show its time");
		expect(Demo<TLabel>("Memory").GetCaption().ends_with(L" MiB"), "The memory readout is empty");

		// Typed letters search the Station column from the next row. K finds Kap Arkona, and K\u00f6 refines the search to
		// K\u00f6ln/Bonn. Keys go through the message loop, so the form sees them before the grid does.
		const auto station = [&]
		{
			return grid.GetDisplayText({ 1, grid.GetCurrentCell().Row });
		};
		const auto post = [&](UINT message, WPARAM key)
		{
			PostMessageW(window, message, key, 1);
			app.ProcessMessages();
		};
		grid.SelectCell({ 0, 0 });
		grid.TopRow = 0;
		SetFocus(window);
		post(WM_CHAR, L'K');
		expect(station() == L"Kap Arkona" && LoggedDetails == Describe(3), "Typing K did not find Kap Arkona");
		post(WM_CHAR, L'\u00f6');
		expect(station() == L"K\u00f6ln/Bonn" && grid.GetCurrentCell().Row == 10 && LoggedDetails == Describe(10),
			"Typing K\u00f6 did not find K\u00f6ln/Bonn");
		std::size_t logged = LoggedCount;
		post(WM_KEYDOWN, VK_RETURN);
		expect(LoggedCount == logged + 1 && LoggedDetails == Describe(10), "Enter did not activate the found reading");

		const auto cell = grid.CellRect({ 2, 7 });
		const auto point = MAKELPARAM((cell.left + cell.right) / 2, (cell.top + cell.bottom) / 2);
		SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, point);
		SendMessageW(window, WM_LBUTTONUP, 0, point);
		logged = LoggedCount;
		SendMessageW(window, WM_LBUTTONDBLCLK, MK_LBUTTON, point);
		SendMessageW(window, WM_LBUTTONUP, 0, point);
		expect(station() == L"Helgoland" && LoggedCount == logged + 1 && LoggedDetails == Describe(7), "A double-click did not activate Helgoland");

		// The # heading reverses the source order instead of sorting a million rows. The first click marks the current
		// order, the second puts the newest reading on top, and Helgoland's reading stays selected by its row ID.
		const auto clickHeading = [&](int col)
		{
			const auto heading = grid.CellRect({ col, -1 });
			const auto center = MAKELPARAM((heading.left + heading.right) / 2, (heading.top + heading.bottom) / 2);
			SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, center);
			SendMessageW(window, WM_LBUTTONUP, 0, center);
		};
		clickHeading(0);
		expect(grid.GetSortIndicator(0) == TListSortIndicator::Ascending && grid.GetCurrentCell().Row == 7 &&
				LoggedDetails == L"Oldest readings first, in source order",
			"The first click on # did not mark the source order");
		clickHeading(0);
		expect(grid.GetSortIndicator(0) == TListSortIndicator::Descending && grid.GetSortKeys().empty() && grid.GetRowId(0) == 999'999 &&
				grid.GetCurrentCell().Row == 999'992 && grid.GetRowId(999'992) == 7 && LoggedDetails == L"Newest readings first, in source order",
			"The second click on # did not put the newest reading on top and keep Helgoland selected");
		clickHeading(2);
		expect(grid.GetSortIndicator(2) == TListSortIndicator::Ascending && grid.GetSortIndicator(0) == TListSortIndicator::None &&
				grid.GetRowId(0) == 0 && grid.GetCurrentCell().Row == 7,
			"Clicking Time did not restore the oldest reading on top");
		grid.SetSortIndicator(2, TListSortIndicator::None);

		grid.SelectCell({ 0, 0 });
		grid.TopRow = 0;
		jump.Value = TDecimal(750'000);
	}
};
