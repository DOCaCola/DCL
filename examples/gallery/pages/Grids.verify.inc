class TGridsPageCheck final : public TGridsPage
{
public:
	using TGridsPage::TGridsPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TStringGrid>("Schedule").DefaultRowHeight == 30;
	}

	// Clicks the header cells with the mouse as a user does and reads the order of the days back.
	void VerifyExample() override
	{
		const auto expect = [](bool ok, const char* failure)
		{
			if (!ok)
				throw std::logic_error(failure);
		};
		auto& grid = Demo<TStringGrid>("Schedule");
		const auto window = grid.GetHandle();
		const auto click = [&grid, window](int col, int row)
		{
			const auto cell = grid.CellRect({ col, row });
			const auto position = MAKELPARAM((cell.left + cell.right) / 2, (cell.top + cell.bottom) / 2);
			SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, position);
			SendMessageW(window, WM_LBUTTONUP, 0, position);
		};
		const auto days = [&grid]
		{
			std::wstring order;
			for (int r = 1; r < grid.GetRowCount(); ++r)
				order += grid.GetCell(0, r) + L" ";
			return order;
		};
		const TGridCoord selected{ grid.GetCol(), grid.GetRow() };
		click(1, 0);
		expect(days() == L"Wednesday Thursday Tuesday Monday " && grid.GetCell(1, 0) == L"Studio \u25b2" &&
				LoggedDetails == L"Sorted by Studio, ascending" && TGridCoord{ grid.GetCol(), grid.GetRow() } == selected,
			"The Studio header did not sort the schedule");
		click(1, 0);
		expect(days() == L"Monday Tuesday Thursday Wednesday " && grid.GetCell(1, 0) == L"Studio \u25bc", "A second click did not reverse the order");
		click(3, 0);
		expect(days() == L"Tuesday Thursday Monday Wednesday " && grid.GetCell(1, 0) == L"Studio" && grid.GetCell(3, 0) == L"Pages \u25b2",
			"The Pages header did not sort by number");
		click(0, 0);
		expect(days() == L"Monday Tuesday Wednesday Thursday " && grid.GetCell(3, 0) == L"Pages" && LoggedDetails == L"Sorted by day of the week",
			"The corner did not restore the week");
		click(0, 3);
		expect(grid.GetRow() == 3 && grid.GetCol() == 1 && LoggedDetails == L"Wednesday selected", "A day did not select its row");

		const auto option = Control<TCheckBox>("Views.Example.Options.HeaderSort").GetHandle();
		SendMessageW(option, BM_CLICK, 0, 0);
		click(1, 0);
		expect(days() == L"Monday Tuesday Wednesday Thursday " && LoggedDetails == L"Header clicks do nothing",
			"A header click sorted with the option off");
		SendMessageW(option, BM_CLICK, 0, 0);
		grid.SelectCell(selected);

		// The schedule is sized to its rows, so it shows no scroll bar until taller rows no longer fit, and then only the
		// vertical one. The capacity chart holds more teams and days than fit, so it keeps both bars.
		const auto capacity = Demo<TDrawGrid>("Capacity").GetHandle();
		const auto bars = [](HWND target)
		{
			return GetWindowLongPtrW(target, GWL_STYLE) & (WS_HSCROLL | WS_VSCROLL);
		};
		constexpr LONG_PTR both = WS_HSCROLL | WS_VSCROLL;
		expect(bars(window) == 0 && bars(capacity) == both, "The schedule shows a scroll bar or the capacity chart does not scroll");
		const auto tallRows = Control<TCheckBox>("Views.Example.Options.Option").GetHandle();
		SendMessageW(tallRows, BM_CLICK, 0, 0);
		expect(bars(window) == WS_VSCROLL && bars(capacity) == both, "Taller rows did not show only the vertical scroll bar");
		SendMessageW(tallRows, BM_CLICK, 0, 0);
		expect(bars(window) == 0 && bars(capacity) == both, "Compact rows did not hide the scroll bar again");

		// The wheel over the chart moves its top row and back.
		auto& chart = Demo<TDrawGrid>("Capacity");
		const int top = chart.TopRow;
		TurnWheel(capacity, 1);
		expect(chart.TopRow > top, "The mouse wheel did not scroll the capacity chart");
		TurnWheel(capacity, -1);
		expect(chart.TopRow == top, "Turning the wheel back did not return to the first teams");
	}
};
