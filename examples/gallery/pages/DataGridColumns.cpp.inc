// Three days of departures, 72 flights a day from 06:00 every 15 minutes. The source hands over typed values: the date as a
// civil date, the scheduled and actual times as times of day, the delay as an integer and the fare as a currency amount.
// A cancelled flight has no actual time, no delay and no boarding, so those values stay empty and display as blank cells.
// The tail is an index into the grid's Images, the boarding a percentage for its bar and the book column a button caption.
class TDepartures final : public TDataGridSource
{
public:
	static constexpr int FlightsPerDay = 72;
	static constexpr int FlightCount = 3 * FlightsPerDay;
	static constexpr int DelayField = 7, TailField = 9, BoardingField = 10, BookField = 11;

	TDepartures()
	{
		for (int row = 0; row < FlightCount; ++row)
			boarded[row] = !Delay(row) ? -1 : row < 6 ? 100 : 0;
		boarded[6] = 72;
		boarded[7] = 44;
		boarded[8] = 16;
	}

	int GetRowCount() const override
	{
		return FlightCount;
	}

	std::uint64_t GetRowId(int row) const override
	{
		return static_cast<std::uint64_t>(row);
	}

	void GetValue(int row, int field, TDataGridValue& value) const override
	{
		const int slot = row % FlightsPerDay;
		const auto& route = Routes[slot * 5 % Routes.size()];
		const auto& airline = Airlines[route.Airline];
		const int scheduled = 6 * 60 + slot * 15;
		const auto delay = Delay(row);
		switch (field)
		{
			case 0:
				value.Text = std::format(L"{} {}", airline.Code, route.Number + slot / static_cast<int>(Routes.size()) * 2);
				break;
			case 1:
				value.Text = airline.Name;
				break;
			case 2:
				value.Text = route.Destination;
				break;
			case 3:
				value.Text = std::format(L"{}{}", route.Concourse, 1 + (slot * 7 + row / FlightsPerDay * 3) % 48);
				break;
			case 4:
				value.Date = TCivilDate(2026, 12, 15 + row / FlightsPerDay);
				break;
			case 5:
				value.Time = std::chrono::minutes(scheduled);
				break;
			case 6:
				if (delay)
					value.Time = std::chrono::minutes((scheduled + *delay) % (24 * 60));
				break;
			case DelayField:
				if (delay)
					value.Integer = *delay;
				break;
			case 8:
				value.Currency = TDecimal(route.Fare * 100 + (row * 37 % 6) * 1000 - 1, 2);
				break;
			case TailField:
				value.Integer = route.Airline;
				break;
			case BoardingField:
				if (boarded[row] >= 0)
					value.Integer = boarded[row];
				break;
			case BookField:
				value.Text = L"Book";
				break;
		}
	}

	bool IsCancelled(int row) const
	{
		return !Delay(row);
	}

	int Boarded(int row) const
	{
		return boarded[row];
	}

	// Three flights board at a time. Each tick moves them on, and when the first is complete the next flight starts.
	// Returns the source rows whose boarding changed.
	std::vector<int> Board()
	{
		std::vector<int> changed;
		for (int row = first; row < FlightCount && static_cast<int>(changed.size()) < 3; ++row)
		{
			if (boarded[row] < 0 || boarded[row] == 100)
				continue;
			boarded[row] = std::min(boarded[row] + 4, 100);
			changed.push_back(row);
		}
		while (first < FlightCount && (boarded[first] < 0 || boarded[first] == 100))
			++first;
		return changed;
	}

private:
	struct TAirline
	{
		std::wstring_view Code, Name;
	};

	struct TRoute
	{
		int Airline;
		std::wstring_view Destination, Concourse;
		int Number, Fare;
	};

	// The order of the tails in the page's TailIcons list.
	static constexpr std::array<TAirline, 13> Airlines{ { { L"LH", L"Lufthansa" }, { L"BA", L"British Airways" }, { L"AF", L"Air France" },
		{ L"KL", L"KLM" }, { L"OS", L"Austrian" }, { L"LX", L"Swiss" }, { L"IB", L"Iberia" }, { L"TP", L"TAP Air Portugal" }, { L"SK", L"SAS" },
		{ L"UA", L"United" }, { L"EK", L"Emirates" }, { L"TK", L"Turkish Airlines" }, { L"AY", L"Finnair" } } };

	static constexpr std::array<TRoute, 16> Routes{ { { 0, L"Berlin", L"A", 170, 119 }, { 1, L"London", L"B", 903, 149 },
		{ 2, L"Paris", L"B", 1019, 129 }, { 0, L"New York", L"Z", 400, 649 }, { 3, L"Amsterdam", L"B", 1762, 119 }, { 4, L"Vienna", L"A", 128, 109 },
		{ 5, L"Zurich", L"A", 1071, 99 }, { 0, L"Munich", L"A", 92, 89 }, { 6, L"Madrid", L"B", 3305, 179 }, { 7, L"Lisbon", L"B", 579, 199 },
		{ 8, L"Copenhagen", L"B", 636, 139 }, { 9, L"Chicago", L"Z", 945, 589 }, { 10, L"Dubai", L"Z", 44, 459 },
		{ 11, L"Istanbul", L"C", 1588, 229 }, { 12, L"Helsinki", L"B", 1412, 189 }, { 0, L"Rome", L"A", 232, 159 } } };

	std::array<int, FlightCount> boarded{};
	int first = 6;

	// Most flights leave within a few minutes of schedule, some later, a few much later, and one in fifty is cancelled.
	static std::optional<int> Delay(int row)
	{
		const int chance = (row * 61 + 17) % 100;
		if (chance < 2)
			return std::nullopt;
		if (chance < 62)
			return row * 13 % 11 - 5;
		if (chance < 92)
			return 5 + row * 17 % 40;
		return 45 + row * 29 % 135;
	}
};

class TDataGridColumnsPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_DataGridColumns::Fields FormFields;

	// The form stores the columns with their kind, format, presentation and source field, so the data follows a moved
	// heading. Numeric kinds align to the right on their own.
	void ConfigureExample() override
	{
		Demo<TDataGrid>("Departures").SetSource(departures);
	}

	void EnterPage() override
	{
		Demo<TTimer>("Boarding").Enabled = Control<TCheckBox>("Views.Example.Options.LiveBoarding").Checked;
	}

	void LeavePage() override
	{
		Demo<TTimer>("Boarding").Enabled = false;
	}

	void Handle_OptionClick(TComponent& sender)
	{
		const bool rows = OptionChecked();
		Demo<TDataGrid>("Departures").RowSelect = rows;
		Log(sender, L"OnClick", rows ? L"Whole rows selected" : L"Single cells selected");
	}

	void Handle_MultiSelectClick(TComponent& sender)
	{
		const bool several = static_cast<TCheckBox&>(sender).Checked;
		Demo<TDataGrid>("Departures").MultiSelect = several;
		Log(sender, L"OnClick", several ? L"Several ranges allowed" : L"One range at a time");
	}

	// Frozen columns stay in place while the others scroll sideways. They always lead, so the first two records change.
	void Handle_FreezeClick(TComponent& sender)
	{
		const bool frozen = static_cast<TCheckBox&>(sender).Checked;
		ChangeColumns(
			[frozen](std::vector<TDataGridColumn>& columns)
			{
				columns[0].Frozen = frozen;
				columns[1].Frozen = frozen;
			});
		Log(sender, L"OnClick", frozen ? L"Flight and tail frozen" : L"All columns scroll");
	}

	// Locked frozen columns keep their order: their headings cannot be dragged and nothing can be dropped among them. The
	// scrolling columns still move, and code can still rearrange every column.
	void Handle_LockFrozenClick(TComponent& sender)
	{
		const bool locked = static_cast<TCheckBox&>(sender).Checked;
		Demo<TDataGrid>("Departures").LockFrozenColumns = locked;
		Log(sender, L"OnClick", locked ? L"Frozen columns locked in place" : L"Frozen columns can be reordered");
	}

	// Rows keep the default height unless they set their own. Setting the default height again clears the overrides.
	void Handle_TallDelaysClick(TComponent& sender)
	{
		const bool taller = static_cast<TCheckBox&>(sender).Checked;
		auto& grid = Demo<TDataGrid>("Departures");
		grid.DefaultRowHeight = grid.DefaultRowHeight;
		int delayed = 0;
		for (int row = 0; taller && row < grid.RowCount; ++row)
		{
			if (IsLongDelay(row))
			{
				grid.SetRowHeight(row, 40);
				++delayed;
			}
		}
		Log(sender, L"OnClick", taller ? std::format(L"{} long delays shown taller", delayed) : std::wstring(L"All rows at the default height"));
	}

	// C2 shows the fares with two decimals, C0 rounds them to whole units of the regional currency.
	void Handle_CentsClick(TComponent& sender)
	{
		const bool cents = static_cast<TCheckBox&>(sender).Checked;
		ApplyFormats({ { FareField, cents ? L"C2" : L"C0" } });
		Log(sender, L"OnClick", cents ? L"Fares with cents" : L"Fares in whole units");
	}

	// Date and time columns take Windows date and time pictures. An empty format uses the regional settings.
	void Handle_PictureClick(TComponent& sender)
	{
		const auto& name = sender.GetName();
		const bool iso = name == "Iso";
		const bool regional = name == "Regional";
		const std::wstring_view date = regional ? L"" : iso ? L"yyyy-MM-dd" : L"ddd d MMM";
		const std::wstring_view time = regional ? L"" : iso ? L"HH:mm:ss" : L"HH:mm";
		ApplyFormats({ { DateField, date }, { ScheduledField, time }, { ActualField, time } });
		Log(sender, L"OnClick", std::format(L"Dates and times: {}", static_cast<TRadioButton&>(sender).GetCaption()));
	}

	void Handle_LiveBoardingClick(TComponent& sender)
	{
		const bool live = static_cast<TCheckBox&>(sender).Checked;
		Demo<TTimer>("Boarding").Enabled = live;
		Log(sender, L"OnClick", live ? L"Boarding goes on" : L"Boarding paused");
	}

	// Each tick moves the boarding flights on in the source, and UpdateCellValue makes the grid reread those cells only.
	// The user can move or hide the column, so it is looked up by its field among the shown columns.
	void Handle_BoardingTick(TComponent&)
	{
		auto& grid = Demo<TDataGrid>("Departures");
		const int col = ShownColumn(TDepartures::BoardingField);
		for (const int source : departures->Board())
		{
			if (col >= 0)
				grid.UpdateCellValue({ col, DisplayRow(source) });
		}
	}

	// The list holds the captions in the stored column order.
	void Handle_ColumnShownClick(TComponent& sender, int item)
	{
		ShowColumn(sender, L"OnClickCheck", item, Demo<TCheckListBox>("ColumnsShown").CheckedIndices.Contains(item));
	}

	// A right-click on a heading, or the menu key on a heading focused with Tab, opens a menu of every column with the
	// shown ones checked. Its items are in the same order as the list.
	void Handle_HeadingRightClick(TComponent& sender, int col, TPixelPoint screen)
	{
		auto& menu = Demo<TContextMenu>("HeadingMenu");
		for (std::size_t item = 0; item < menu.GetItemCount(); ++item)
			menu.GetItem(item).Checked = ShownColumn(ListedFields[item]) >= 0;
		Log(sender, L"OnColumnRightClick", std::format(L"Column menu of {}", ShownCaption(col)));
		menu.Popup(HostForm(), screen);
	}

	void Handle_HeadingMenuClick(TComponent& sender)
	{
		auto& menu = Demo<TContextMenu>("HeadingMenu");
		for (std::size_t item = 0; item < menu.GetItemCount(); ++item)
		{
			if (&menu.GetItem(item) == &sender)
				ShowColumn(sender, L"OnClick", static_cast<int>(item), !menu.GetItem(item).Checked);
		}
	}

	// The positions count the displayed columns from one.
	void Handle_BoardColumnMoved(TComponent& sender, const TGridMovedArgs& move)
	{
		Log(sender, L"OnColumnMoved", std::format(L"{} moved from column {} to {}", ShownCaption(move.To), move.From + 1, move.To + 1));
	}

	// The grid reports a finished drag of a heading edge once, with the width in logical pixels.
	void Handle_ColumnResized(TComponent& sender, int col, int width)
	{
		Log(sender, L"OnColumnResized", std::format(L"{} resized to {} px", ShownCaption(col), width));
	}

	// With HeaderTabStop, Tab moves from the rows to the heading of the current column. Left and Right pick another heading,
	// Space or Enter sorts by it, and Shift+Tab returns to the rows.
	void Handle_HeadingsTabClick(TComponent& sender)
	{
		const bool headings = static_cast<TCheckBox&>(sender).Checked;
		Demo<TDataGrid>("Departures").HeaderTabStop = headings;
		Log(sender, L"OnClick", headings ? L"Tab reaches the headings" : L"Tab leaves the board");
	}

	// Ctrl+C and Ctrl+Insert copy the selection as text: tabs between fields and a line per record, in display order.
	// ClipboardCopy decides whether the headings come first.
	void Handle_CopyHeadingsClick(TComponent& sender)
	{
		const bool headings = static_cast<TCheckBox&>(sender).Checked;
		Demo<TDataGrid>("Departures").ClipboardCopy = headings ? TDataGridClipboardCopy::CellsWithHeadings : TDataGridClipboardCopy::Cells;
		Log(sender, L"OnClick", headings ? L"Copies start with the headings" : L"Copies hold the cells only");
	}

	// The grid copies on the key press, so on the key release the page reads the copied text back from the clipboard.
	void Handle_BoardKeyUp(TComponent& sender, TKeyEventArgs& key)
	{
		if (!HasShiftState(key.Shift, TShiftState::Control) || (key.Key != 'C' && key.Key != VK_INSERT))
			return;
		const std::wstring copied = TApplication(GetContext()).Clipboard.Text;
		int lines = 0;
		for (const auto line : std::views::split(std::wstring_view(copied), std::wstring_view(L"\r\n")))
		{
			if (!line.empty())
				++lines;
		}
		const auto firstLine = std::wstring_view(copied).substr(0, copied.find(L"\r\n"));
		const auto columns = std::ranges::count(firstLine, L'\t') + 1;
		const bool headings = Demo<TDataGrid>("Departures").ClipboardCopy == TDataGridClipboardCopy::CellsWithHeadings;
		const int rows = headings ? lines - 1 : lines;
		Log(sender, L"OnKeyUp",
			std::format(L"Copied {} row{} of {} columns{}", rows, rows == 1 ? L"" : L"s", columns, headings ? L" with headings" : L""));
	}

	// SetSelectedRows replaces the selection with whole rows and SetFocusedRow moves the current row, both without raising
	// OnSelectionChange. Several selected rows need whole-row selection with several ranges, so the button turns both on.
	void Handle_SelectDelaysClick(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("Departures");
		Control<TCheckBox>("Views.Example.Options.Option").Checked = true;
		Control<TCheckBox>("Views.Example.Options.MultiSelect").Checked = true;
		grid.RowSelect = true;
		grid.MultiSelect = true;
		std::vector<int> delayed;
		for (int row = 0; row < grid.RowCount; ++row)
		{
			if (IsLongDelay(grid.GetSourceRow(row)))
				delayed.push_back(row);
		}
		grid.SetSelectedRows(delayed);
		grid.SetFocusedRow(delayed.front());
		grid.TopRow = delayed.front();
		Log(sender, L"OnClick", std::format(L"{} flights with long delays selected", grid.GetSelectedRowIds().size()));
	}

	// The selection is a list of nonoverlapping ranges. Ctrl+click adds one, and Shift extends the last. The log names the
	// values the source supplies for the current flight, independent of the display formats.
	void Handle_FlightSelected(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("Departures");
		const auto ranges = grid.GetSelection();
		int count = 0;
		for (const auto& range : ranges)
			count += (range.Last.Row - range.First.Row + 1) * (grid.RowSelect ? 1 : range.Last.Col - range.First.Col + 1);
		const std::wstring_view unit = grid.RowSelect ? L"row" : L"cell";
		Log(sender, L"OnSelectionChange",
			std::format(L"{} ({} {}{} in {} range{})", Describe(grid.GetSourceRow(grid.GetCurrentCell().Row)), count, unit, count == 1 ? L"" : L"s",
				ranges.size(), ranges.size() == 1 ? L"" : L"s"));
	}

	// Book buttons run no command of their own. OnCellClick names the cell, and the page decides what a click means.
	void Handle_BookFlight(TComponent& sender, const TDataGridEditCell& cell)
	{
		const auto value = [&](int field)
		{
			TDataGridValue result;
			departures->GetValue(cell.SourceRow, field, result);
			return result;
		};
		if (departures->IsCancelled(cell.SourceRow))
		{
			Log(sender, L"OnCellClick", std::format(L"{} to {} is cancelled", value(0).Text, value(2).Text));
			return;
		}
		const int fareCol = ShownColumn(FareField);
		Log(sender, L"OnCellClick",
			std::format(L"Book {} to {} at {}", value(0).Text, value(2).Text,
				fareCol >= 0 ? Demo<TDataGrid>("Departures").GetDisplayText({ fareCol, cell.Cell.Row }) : value(FareField).Currency.ToString()));
	}

protected:
	static constexpr int DateField = 4, ScheduledField = 5, ActualField = 6, FareField = 8;
	// The source field of each item in the Columns shown list. Every stored column names its field.
	static constexpr std::array<int, 12> ListedFields{ 0, TDepartures::TailField, 1, 2, 3, DateField, ScheduledField, ActualField,
		TDepartures::DelayField, FareField, TDepartures::BoardingField, TDepartures::BookField };
	std::shared_ptr<TDepartures> departures = std::make_shared<TDepartures>();

	bool IsLongDelay(int row) const
	{
		TDataGridValue delay;
		departures->GetValue(row, TDepartures::DelayField, delay);
		return !delay.IsEmpty() && delay.Integer >= 45;
	}

	// A hidden column keeps its record, width and place. The list beside the board and the heading menu show the same state.
	void ShowColumn(TComponent& sender, std::wstring_view event, int item, bool shown)
	{
		std::wstring caption;
		ChangeColumns(
			[&](std::vector<TDataGridColumn>& columns)
			{
				for (auto& column : columns)
				{
					if (column.Field == ListedFields[item])
					{
						column.Visible = shown;
						caption = column.Caption;
					}
				}
			});
		std::vector<std::size_t> checked;
		for (std::size_t listed = 0; listed < ListedFields.size(); ++listed)
		{
			if (ShownColumn(ListedFields[listed]) >= 0)
				checked.push_back(listed);
		}
		Demo<TCheckListBox>("ColumnsShown").CheckedIndices = TIndexSet(checked);
		Log(sender, event, caption + (shown ? L" shown" : L" hidden"));
	}

	// The caption of a shown column. The events count the shown columns, and the records include the hidden ones.
	std::wstring ShownCaption(int col)
	{
		const TDataGridColumns columns = Demo<TDataGrid>("Departures").Columns;
		int shown = 0;
		for (const auto& column : columns.GetValues())
		{
			if (column.Visible && shown++ == col)
				return column.Caption;
		}
		return {};
	}

	// The shown column of a source field, or -1 while it is hidden.
	int ShownColumn(int field)
	{
		auto& grid = Demo<TDataGrid>("Departures");
		const TDataGridColumns columns = grid.Columns;
		int shown = 0;
		for (int index = 0; index < static_cast<int>(columns.GetCount()); ++index)
		{
			const auto& column = columns.Get(index);
			if (!column.Visible)
				continue;
			if ((column.Field < 0 ? index : column.Field) == field)
				return shown;
			++shown;
		}
		return -1;
	}

	int DisplayRow(int source)
	{
		auto& grid = Demo<TDataGrid>("Departures");
		for (int row = 0; row < grid.RowCount; ++row)
		{
			if (grid.GetSourceRow(row) == source)
				return row;
		}
		return -1;
	}

	// The log lists the values the source supplies for a flight, independent of the display formats.
	std::wstring Describe(int row)
	{
		const auto value = [this, row](int field)
		{
			TDataGridValue result;
			departures->GetValue(row, field, result);
			return result;
		};
		return std::format(L"{} to {}: date {}, scheduled {}, actual {}, delay {}, fare {}", value(0).Text, value(2).Text, Raw(value(DateField)),
			Raw(value(ScheduledField)), Raw(value(ActualField)), Raw(value(TDepartures::DelayField)), Raw(value(FareField)));
	}

	static std::wstring Raw(const TDataGridValue& value)
	{
		if (value.IsEmpty())
			return L"empty";
		switch (*value.GetKind())
		{
			case TDataGridColumnKind::Integer:
				return std::to_wstring(value.Integer);
			case TDataGridColumnKind::Currency:
				return value.Currency.ToString();
			case TDataGridColumnKind::Date:
				return std::format(L"{:04}-{:02}-{:02}", value.Date.GetYear(), value.Date.GetMonth(), value.Date.GetDay());
			case TDataGridColumnKind::Time:
			{
				const auto minutes = std::chrono::duration_cast<std::chrono::minutes>(value.Time).count();
				return std::format(L"{:02}:{:02}", minutes / 60, minutes % 60);
			}
			default:
				return std::wstring(value.Text);
		}
	}

	// Replacing the column records keeps the current flight, the selection and the scroll position.
	template<typename TChange>
	void ChangeColumns(TChange change)
	{
		auto& grid = Demo<TDataGrid>("Departures");
		const TDataGridColumns current = grid.Columns;
		std::vector<TDataGridColumn> columns(current.GetValues().begin(), current.GetValues().end());
		change(columns);
		grid.Columns = TDataGridColumns(columns);
	}

	void ApplyFormats(std::initializer_list<std::pair<int, std::wstring_view>> formats)
	{
		ChangeColumns(
			[&](std::vector<TDataGridColumn>& columns)
			{
				for (int index = 0; index < static_cast<int>(columns.size()); ++index)
				{
					const int field = columns[index].Field < 0 ? index : columns[index].Field;
					for (const auto& [target, format] : formats)
					{
						if (field == target)
							columns[index].Format = format;
					}
				}
			});
	}
};
