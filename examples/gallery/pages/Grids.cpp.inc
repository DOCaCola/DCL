class TGridsPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_Grids::Fields FormFields;

	void ConfigureExample() override
	{
		auto& grid = Demo<TStringGrid>("Schedule");
		const wchar_t* cells[][4] = { { L"Monday", L"Sketch", L"Proof", L"24" }, { L"Tuesday", L"Review", L"Prepare", L"8" },
			{ L"Wednesday", L"Approve", L"Print", L"32" }, { L"Thursday", L"Layout", L"Bind", L"16" } };
		for (int c = 0; c < 4; ++c)
			grid.SetCell(c, 0, std::wstring(Headings[c]));
		for (int r = 0; r < 4; ++r)
			for (int c = 0; c < 4; ++c)
				grid.SetCell(c, r + 1, cells[r][c]);
		Demo<TDrawGrid>("Capacity").SetColWidth(0, 104);
	}

	void Handle_OptionClick(TComponent& sender)
	{
		const bool enabled = OptionChecked();
		Demo<TStringGrid>("Schedule").DefaultRowHeight = enabled ? 30 : 22;
		Demo<TDrawGrid>("Capacity").DefaultRowHeight = enabled ? 30 : 22;
		Log(sender, L"OnClick", enabled ? L"Tall rows" : L"Compact rows");
	}

	void Handle_ScheduleEdited(TComponent& sender, TGridEditArgs& edit)
	{
		Log(sender, L"OnSetEditText", edit.Text);
	}

	// With FixedRowClick and FixedColClick, a click on a header cell raises OnFixedCellClick and leaves the selection alone.
	// A column header sorts by its column and a second click reverses the order. The corner returns to the order of the
	// week, and a day selects its row.
	void Handle_HeaderClicked(TComponent& sender, const TGridCoord& cell)
	{
		auto& grid = static_cast<TStringGrid&>(sender);
		if (cell.Row == 0 && cell.Col == 0)
		{
			SortSchedule(grid, 0, true);
			Log(sender, L"OnFixedCellClick", L"Sorted by day of the week");
		}
		else if (cell.Row == 0)
		{
			SortSchedule(grid, cell.Col, cell.Col != SortColumn || !Ascending);
			Log(sender, L"OnFixedCellClick", std::format(L"Sorted by {}, {}", Headings[cell.Col], Ascending ? L"ascending" : L"descending"));
		}
		else
		{
			grid.SelectCell({ 1, cell.Row });
			Log(sender, L"OnFixedCellClick", grid.GetCell(0, cell.Row) + L" selected");
		}
	}

	void Handle_HeaderSortClick(TComponent& sender)
	{
		const bool sortable = static_cast<TCheckBox&>(sender).Checked;
		auto& grid = Demo<TStringGrid>("Schedule");
		const TGridOptions headerClicks = TGridOption::FixedColClick | TGridOption::FixedRowClick;
		grid.Options = sortable ? grid.Options | headerClicks : grid.Options & ~headerClicks;
		Log(sender, L"OnClick", sortable ? L"Header clicks sort the schedule" : L"Header clicks do nothing");
	}

	void Handle_SelectCapacity(TComponent& sender, TGridSelectArgs& edit)
	{
		Log(sender, L"OnSelectCell", std::format(L"{}, {}", Teams[edit.Cell.Row - 1], DayHeading(edit.Cell.Col)));
	}

	// The chart draws every cell itself: team names down the fixed column, working days across the fixed row, and a bar for
	// each team's booked share of the day. The device context uses physical pixels, so the insets are logical sizes
	// converted at the grid's DPI.
	void Handle_DrawCapacity(TComponent&, TGridDrawArgs& draw)
	{
		const auto dpi = *Demo<TDrawGrid>("Capacity").GetWindowDpi();
		const int r = draw.Cell.Row, c = draw.Cell.Col;
		if (r == 0 || c == 0)
		{
			const std::wstring label = r > 0 ? std::wstring(Teams[r - 1]) : c > 0 ? DayHeading(c) : L"Team";
			RECT text = draw.Bounds;
			const auto padding = LogicalToPixels(TLogicalSize{ 6, 0 }, dpi);
			InflateRect(&text, -padding.Width, 0);
			DrawTextW(draw.Dc, label.c_str(), -1, &text, (c == 0 ? DT_LEFT : DT_CENTER) | DT_VCENTER | DT_SINGLELINE);
			return;
		}
		RECT bar = draw.Bounds;
		const auto inset = LogicalToPixels(TLogicalSize{ 5, 6 }, dpi);
		InflateRect(&bar, -inset.Width, -inset.Height);
		bar.right = bar.left + MulDiv(bar.right - bar.left, (r * 7 + c * 5) % 4 + 1, 4);
		FillRect(draw.Dc, &bar, SystemColorBrush(draw.Selected ? COLOR_HIGHLIGHTTEXT : COLOR_HIGHLIGHT));
	}

protected:
	static constexpr std::array<std::wstring_view, 4> Headings{ L"Day", L"Studio", L"Press", L"Pages" };
	static constexpr std::array<std::wstring_view, 16> Teams{ L"Studio", L"Press", L"Bindery", L"Prepress", L"Layout", L"Copy desk", L"Photo desk",
		L"Proofreading", L"Illustration", L"Maps", L"Translation", L"Production", L"Marketing", L"Distribution", L"Web", L"Archive" };
	int SortColumn = 0;
	bool Ascending = true;

	// The chart covers four working weeks from Monday 14 December, five columns per week.
	static std::wstring DayHeading(int column)
	{
		static constexpr std::array<std::wstring_view, 5> weekdays{ L"Mon", L"Tue", L"Wed", L"Thu", L"Fri" };
		const int week = (column - 1) / 5, weekday = (column - 1) % 5;
		const int date = 14 + week * 7 + weekday;
		return std::format(L"{} {}", weekdays[weekday], date > 31 ? date - 31 : date);
	}

	// Rows compare by weekday in the Day column, by number in the Pages column and by text in the others.
	// The header of the sorted column shows an arrow for the direction.
	void SortSchedule(TStringGrid& grid, int column, bool ascending)
	{
		static constexpr std::array<std::wstring_view, 4> week{ L"Monday", L"Tuesday", L"Wednesday", L"Thursday" };
		const auto less = [column](const std::vector<std::wstring>& first, const std::vector<std::wstring>& second)
		{
			if (column == 0)
				return std::ranges::find(week, first[0]) < std::ranges::find(week, second[0]);
			if (column == 3)
				return std::stoi(first[3]) < std::stoi(second[3]);
			return first[column] < second[column];
		};
		std::vector<std::vector<std::wstring>> rows;
		for (int r = 1; r < grid.GetRowCount(); ++r)
		{
			rows.emplace_back();
			for (int c = 0; c < grid.GetColCount(); ++c)
				rows.back().push_back(grid.GetCell(c, r));
		}
		std::ranges::stable_sort(rows,
			[&](const auto& first, const auto& second)
			{
				return ascending ? less(first, second) : less(second, first);
			});
		for (int r = 1; r < grid.GetRowCount(); ++r)
			for (int c = 0; c < grid.GetColCount(); ++c)
				grid.SetCell(c, r, rows[r - 1][c]);
		for (int c = 1; c < grid.GetColCount(); ++c)
			grid.SetCell(c, 0, std::wstring(Headings[c]) + (c != column ? L"" : ascending ? L" \u25b2" : L" \u25bc"));
		SortColumn = column;
		Ascending = ascending;
	}
};
