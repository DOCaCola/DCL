// Wednesday morning departures on the line from Hamburg to Köln. Each train lists its scheduled time at seven stations,
// and a station stays empty where the train does not stop. A note row follows the train it describes. The timetable is
// also the grid's writer for platforms and notes, and its sort order keeps each note directly below its train.
class TTrainTimetable final
	: public TDataGridSource
	, public TDataGridWriter
{
public:
	static constexpr int TrainField = 0, DestinationField = 1, FirstStationField = 2, StationCount = 7, PlatformField = 9, StatusField = 10;
	static constexpr int RowCount = 16;

	TTrainTimetable()
	{
		Reset();
	}

	// Loads the trains as scheduled, with their delays and notes.
	void Reset()
	{
		rows.clear();
		for (int sample = 0; sample < static_cast<int>(Trains.size()); ++sample)
		{
			const auto& train = Trains[sample];
			const int trainRow = static_cast<int>(rows.size());
			rows.push_back({ sample, trainRow, false, L"", std::wstring(train.Platform), train.Delay, train.Cancelled });
			if (!train.Note.empty())
				rows.push_back({ sample, trainRow, true, std::wstring(train.Note) });
		}
	}

	int GetRowCount() const override
	{
		return static_cast<int>(rows.size());
	}

	std::uint64_t GetRowId(int row) const override
	{
		return static_cast<std::uint64_t>(row);
	}

	TDataGridWriter* GetWriter() noexcept override
	{
		return this;
	}

	// A note row shows its text in the Train field. Its other fields repeat its train's values, so heading filters
	// keep a note together with its train.
	void GetValue(int row, int field, TDataGridValue& value) const override
	{
		const auto& sample = Trains[rows[row].Sample];
		const auto& train = Train(row);
		if (rows[row].IsNote && field == TrainField)
		{
			value.Text = rows[row].Note;
			return;
		}
		switch (field)
		{
			case TrainField:
				value.Text = sample.Name;
				break;
			case DestinationField:
				value.Text = sample.Destination;
				break;
			case PlatformField:
				value.Text = train.Platform;
				break;
			case StatusField:
				value.Text = train.Cancelled ? L"Cancelled" : train.Delay > 0 ? std::format(L"+{} min", train.Delay) : L"On time";
				break;
			default:
				// Departures are stored as hhmm.
				if (const int departure = sample.Departures[field - FirstStationField]; departure != NoStop)
					value.Time = std::chrono::hours(departure / 100) + std::chrono::minutes(departure % 100);
				break;
		}
	}

	// Sorting orders the trains and keeps each note directly below its train.
	bool GetSortOrder(std::span<const TDataGridSortField> keys, std::span<int> order) const override
	{
		std::vector<int> trainRows, noteRows;
		for (const int row : order)
		{
			if (rows[row].IsNote)
				noteRows.push_back(row);
			else
				trainRows.push_back(row);
		}
		std::ranges::stable_sort(trainRows,
			[&](int first, int second)
			{
				for (const auto& key : keys)
				{
					TDataGridValue firstValue, secondValue;
					GetValue(first, key.Field, firstValue);
					GetValue(second, key.Field, secondValue);
					if (const int result = firstValue.Compare(secondValue); result != 0)
						return key.Direction == TListSortIndicator::Descending ? result > 0 : result < 0;
				}
				return false;
			});
		auto next = order.begin();
		for (const int trainRow : trainRows)
		{
			*next++ = trainRow;
			for (const int noteRow : noteRows)
			{
				if (rows[noteRow].TrainRow == trainRow)
					*next++ = noteRow;
			}
		}
		// A heading filter can hide a train and keep its note. Such notes follow the trains.
		for (const int noteRow : noteRows)
		{
			if (std::ranges::find(trainRows, rows[noteRow].TrainRow) == trainRows.end())
				*next++ = noteRow;
		}
		return true;
	}

	bool CanEdit(int row, int field) const override
	{
		return field == (rows[row].IsNote ? TrainField : PlatformField);
	}

	// CanEdit allows one field per row, the note text or the platform. Neither may be empty, so an empty value keeps
	// the editor open.
	bool SetValue(int row, int, const TDataGridValue& value) override
	{
		const std::wstring text = value.IsEmpty() ? L"" : std::wstring(value.Text);
		if (text.empty())
			return false;
		if (rows[row].IsNote)
			rows[row].Note = text;
		else
			rows[row].Platform = text;
		return true;
	}

	bool IsNote(int row) const
	{
		return rows[row].IsNote;
	}

	// The source row of the train a row belongs to.
	int TrainRow(int row) const
	{
		return rows[row].TrainRow;
	}

	bool Stops(int row, int field) const
	{
		return field < FirstStationField || field >= FirstStationField + StationCount ||
			Trains[rows[row].Sample].Departures[field - FirstStationField] != NoStop;
	}

	std::wstring_view TrainName(int row) const
	{
		return Trains[rows[row].Sample].Name;
	}

	std::wstring_view Destination(int row) const
	{
		return Trains[rows[row].Sample].Destination;
	}

	std::wstring_view Note(int row) const
	{
		return rows[row].Note;
	}

	std::wstring_view Platform(int row) const
	{
		return Train(row).Platform;
	}

	std::wstring_view PlannedPlatform(int row) const
	{
		return Trains[rows[row].Sample].Platform;
	}

	int Delay(int row) const
	{
		return Train(row).Delay;
	}

	bool IsCancelled(int row) const
	{
		return Train(row).Cancelled;
	}

	bool RunsLate(int row) const
	{
		return Train(row).Cancelled || Train(row).Delay > 0;
	}

	void AddDelay(int row, int minutes)
	{
		rows[TrainRow(row)].Delay += minutes;
	}

	void Cancel(int row)
	{
		rows[TrainRow(row)].Cancelled = true;
	}

private:
	static constexpr int NoStop = -1;

	struct TSample
	{
		std::wstring_view Name, Destination;
		std::array<int, StationCount> Departures;
		std::wstring_view Platform;
		int Delay;
		bool Cancelled;
		std::wstring_view Note;
	};

	// Train rows hold the live platform, delay and cancellation. Note rows refer to their train row.
	struct TRow
	{
		int Sample, TrainRow;
		bool IsNote;
		std::wstring Note, Platform;
		int Delay = 0;
		bool Cancelled = false;
	};

	const TRow& Train(int row) const
	{
		return rows[rows[row].TrainRow];
	}

	std::vector<TRow> rows;

	// Stations: Hamburg, Bremen, Osnabrück, Münster, Dortmund, Essen, Köln.
	static constexpr std::array<TSample, 13> Trains{ {
		{ L"IC 2213", L"Köln Hbf", { 612, 708, 758, 824, 858, 917, 1001 }, L"14", 0, false,
			L"Through train: continues from Köln Hbf to Koblenz Hbf as IC 2013. Passengers stay on board." },
		{ L"ICE 1007", L"Frankfurt (M) Hbf", { 646, 740, NoStop, 847, 915, 934, 1010 }, L"8", 7, false,
			L"Coaches run in reverse order today. First class is in sections A and B." },
		{ L"RE 4421", L"Osnabrück Hbf", { NoStop, 735, 846, NoStop, NoStop, NoStop, NoStop }, L"3", 0, false, L"" },
		{ L"EC 7", L"Chur", { 746, 841, 931, 958, 1031, 1050, 1145 }, L"13", 3, false, L"" },
		{ L"ICE 1029", L"München Hbf", { 801, 855, 945, 1011, 1043, NoStop, 1146 }, L"7", 0, true,
			L"Replacement: take IC 2025 at 08:46 or ICE 1031 at 09:46. Tickets for ICE 1029 stay valid." },
		{ L"IC 2025", L"Frankfurt (M) Hbf", { 846, 941, 1031, 1058, 1131, 1150, 1245 }, L"14", 12, false, L"" },
		{ L"FLX 1802", L"Köln Hbf", { 924, 1030, 1122, NoStop, 1220, 1242, 1324 }, L"11", 0, false, L"" },
		{ L"RE 4425", L"Osnabrück Hbf", { NoStop, 935, 1046, NoStop, NoStop, NoStop, NoStop }, L"3", 4, false, L"" },
		{ L"ICE 1031", L"Stuttgart Hbf", { 946, 1040, 1130, 1157, 1230, 1249, 1315 }, L"8", 0, false, L"" },
		{ L"IC 2311", L"Stuttgart Hbf", { 1046, 1141, 1231, 1258, 1331, 1350, 1445 }, L"13", 21, false, L"" },
		{ L"RE 4429", L"Osnabrück Hbf", { NoStop, 1135, 1246, NoStop, NoStop, NoStop, NoStop }, L"3", 0, false, L"" },
		{ L"ICE 1033", L"Köln Hbf", { 1146, 1240, 1330, 1357, 1430, 1449, 1515 }, L"7", 0, false, L"" },
		{ L"EC 9", L"Zürich HB", { 1246, 1341, 1431, 1458, 1531, 1550, 1645 }, L"14", 0, false, L"" },
	} };
};

class TDataGridAppearancePage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_DataGridAppearance::Fields FormFields;

	void ConfigureExample() override
	{
		Demo<TDataGrid>("Timetable").SetSource(timetable);
	}

	// The row filter keeps delayed and cancelled trains with their notes.
	void Handle_OptionClick(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("Timetable");
		lateOnly = OptionChecked();
		if (lateOnly)
		{
			grid.SetRowFilter(
				[this](const TDataGridSource&, int row)
				{
					return timetable->RunsLate(row);
				});
		}
		else
			grid.SetRowFilter({});
		Log(sender, L"OnClick", std::format(L"{}: {} rows", lateOnly ? L"Late trains only" : L"All trains", grid.RowCount));
	}

	// Vertical headings let the narrow station columns show the whole station name.
	void Handle_VerticalNamesClick(TComponent& sender)
	{
		const bool vertical = Control<TCheckBox>("Views.Example.Options.VerticalNames").Checked;
		auto& grid = Demo<TDataGrid>("Timetable");
		const TDataGridColumns columns = grid.Columns;
		std::vector<TDataGridColumn> updated(columns.GetValues().begin(), columns.GetValues().end());
		for (auto& column : updated)
		{
			if (column.Kind == TDataGridColumnKind::Time)
				column.VerticalHeader = vertical;
		}
		grid.Columns = TDataGridColumns(updated);
		Log(sender, L"OnClick", vertical ? L"Station names read upward" : L"Station names across, cut to the column width");
	}

	void Handle_DrawBadgesClick(TComponent& sender)
	{
		drawBadges = Control<TCheckBox>("Views.Example.Options.DrawBadges").Checked;
		Demo<TDataGrid>("Timetable").Invalidate();
		Log(sender, L"OnClick", drawBadges ? L"Train badges drawn by OnDrawCell" : L"Train names as plain text");
	}

	// Merging changes the cell layout, so the grid recomputes its regions and the current cell.
	void Handle_MergeNotesClick(TComponent& sender)
	{
		mergeNotes = Control<TCheckBox>("Views.Example.Options.MergeNotes").Checked;
		Demo<TDataGrid>("Timetable").RefreshSource();
		Log(sender, L"OnClick", mergeNotes ? L"Notes merged across the row" : L"Notes in the Train column only");
	}

	// SmoothScroll moves the timetable by pixels, so the wheel and the scroll bar can leave the first row partly hidden.
	// Without it the grid scrolls by whole rows.
	void Handle_SmoothScrollClick(TComponent& sender)
	{
		const bool smooth = static_cast<TCheckBox&>(sender).Checked;
		Demo<TDataGrid>("Timetable").SmoothScroll = smooth ? TDataGridScrollMode::Both : TDataGridScrollMode::None;
		Log(sender, L"OnClick", smooth ? L"Smooth scrolling by pixels" : L"Scrolling by whole rows");
	}

	// The delay changes the Status value and its colors, so the grid rereads that one cell.
	void Handle_DelayTrainClick(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("Timetable");
		const int row = grid.GetSourceRow(grid.GetCurrentCell().Row);
		if (timetable->IsCancelled(row))
		{
			Log(sender, L"OnClick", std::format(L"{} is cancelled", timetable->TrainName(row)));
			return;
		}
		timetable->AddDelay(row, 5);
		for (int shown = 0; shown < grid.RowCount; ++shown)
		{
			if (grid.GetSourceRow(shown) == timetable->TrainRow(row))
				grid.UpdateCellValue({ StatusColumn, shown });
		}
		Log(sender, L"OnClick", std::format(L"{} is now {} minutes late", timetable->TrainName(row), timetable->Delay(row)));
	}

	// A cancellation disables the train's cells, so the grid recomputes the cell states and moves the current cell
	// off a disabled one.
	void Handle_CancelTrainClick(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("Timetable");
		const int row = grid.GetSourceRow(grid.GetCurrentCell().Row);
		timetable->Cancel(row);
		grid.RefreshSource();
		Log(sender, L"OnClick", std::format(L"{} is cancelled. Its times and platform are disabled", timetable->TrainName(row)));
	}

	void Handle_ResetClick(TComponent& sender)
	{
		timetable->Reset();
		Demo<TDataGrid>("Timetable").RefreshSource();
		Log(sender, L"OnClick", L"Timetable reset");
	}

	// A note covers every column from the Train column. Its origin supplies the text, the state and the editor.
	void Handle_SpanNote(TComponent&, TDataGridCellSpan& span)
	{
		if (!mergeNotes || !timetable->IsNote(span.SourceRow))
			return;
		span.Origin = { 0, span.Cell.Row };
		span.ColumnSpan = ColumnCount;
	}

	// The form stores the Train column as not selectable. A note's text is selectable and its other cells are empty.
	// Stops a train skips are empty, and a cancelled train disables everything but its status.
	void Handle_CellAvailability(TComponent&, TDataGridCellState& state)
	{
		const int row = state.SourceRow;
		if (timetable->IsNote(row))
		{
			state.Selectable = state.Field == TTrainTimetable::TrainField;
			state.Empty = state.Field != TTrainTimetable::TrainField;
			return;
		}
		state.Empty = !timetable->Stops(row, state.Field);
		state.Enabled = !timetable->IsCancelled(row) || state.Field == TTrainTimetable::StatusField;
	}

	// Delays, cancellations and platform changes get explicit colors that read in both color modes. Selected cells
	// keep the selection colors.
	void Handle_StyleCell(TComponent&, TDataGridCellStyle& style)
	{
		using T = TTrainTimetable;
		const int row = style.SourceRow;
		if (timetable->IsNote(row))
		{
			style.Italic = true;
			return;
		}
		if (style.Field == T::TrainField)
		{
			style.Bold = true;
			return;
		}
		if (timetable->IsCancelled(row) && style.Field != T::StatusField)
		{
			style.StrikeOut = true;
			return;
		}
		if (style.Selected)
			return;
		if (style.Field == T::StatusField && timetable->RunsLate(row))
		{
			const bool slightly = !timetable->IsCancelled(row) && timetable->Delay(row) < 5;
			style.Background = timetable->IsCancelled(row) ? CancelledFill : slightly ? SlightDelayFill : DelayFill;
			style.TextColor = slightly ? RGB(32, 32, 32) : RGB(255, 255, 255);
			style.Bold = !slightly;
		}
		else if (style.Field == T::PlatformField && timetable->Platform(row) != timetable->PlannedPlatform(row))
		{
			style.Background = PlatformChangeFill;
			style.TextColor = RGB(255, 255, 255);
			style.Bold = true;
		}
	}

	// Draws the train name as a badge in the color of its train type over the cell background.
	void Handle_DrawTrainBadge(TComponent&, TDataGridDrawCell& draw)
	{
		if (!drawBadges || draw.Phase != TDataGridDrawPhase::Content || draw.Field != TTrainTimetable::TrainField ||
			timetable->IsNote(draw.SourceRow))
			return;
		const auto name = timetable->TrainName(draw.SourceRow);
		const auto dpi = *Demo<TDataGrid>("Timetable").GetWindowDpi();
		const auto padding = LogicalToPixels(TLogicalSize{ 7, 2 }, dpi);
		const int inset = LogicalToPixels(TLogicalSize{ 4, 0 }, dpi).Width;
		SIZE text{};
		GetTextExtentPoint32W(draw.Dc, name.data(), static_cast<int>(name.size()), &text);
		const int height = text.cy + 2 * padding.Height;
		RECT badge{ draw.Bounds.left + inset, (draw.Bounds.top + draw.Bounds.bottom - height) / 2, 0, 0 };
		badge.right = std::min<LONG>(badge.left + text.cx + 2 * padding.Width, draw.Bounds.right - inset);
		badge.bottom = badge.top + height;
		const auto color = timetable->IsCancelled(draw.SourceRow) ? CancelledBadge : BadgeColor(name);
		SelectObject(draw.Dc, GetStockObject(DC_BRUSH));
		SelectObject(draw.Dc, GetStockObject(DC_PEN));
		SetDCBrushColor(draw.Dc, color);
		SetDCPenColor(draw.Dc, color);
		RoundRect(draw.Dc, badge.left, badge.top, badge.right, badge.bottom, height, height);
		SetBkMode(draw.Dc, TRANSPARENT);
		::SetTextColor(draw.Dc, RGB(255, 255, 255));
		DrawTextW(draw.Dc, name.data(), static_cast<int>(name.size()), &badge, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
		draw.Handled = true;
	}

	// Clicks and arrow keys pass over the Train column, empty stops and disabled cells.
	void Handle_TrainSelected(TComponent& sender)
	{
		Log(sender, L"OnSelectionChange", Describe(Demo<TDataGrid>("Timetable").GetCurrentCell()));
	}

	void Handle_TimetableEdited(TComponent& sender, const TDataGridEndEdit& edit)
	{
		if (!edit.Changed)
			return;
		const int row = edit.SourceRow;
		if (timetable->IsNote(row))
			Log(sender, L"OnEndEdit", std::format(L"Note on {} changed: {}", timetable->TrainName(row), timetable->Note(row)));
		else
		{
			Log(sender, L"OnEndEdit",
				std::format(L"{} now departs from platform {} (planned {})", timetable->TrainName(row), timetable->Platform(row),
					timetable->PlannedPlatform(row)));
		}
	}

protected:
	static constexpr int StatusColumn = 10, ColumnCount = 11;
	static constexpr COLORREF DelayFill = RGB(196, 54, 38), SlightDelayFill = RGB(250, 190, 40), CancelledFill = RGB(128, 30, 48),
							  PlatformChangeFill = RGB(0, 99, 177), CancelledBadge = RGB(128, 128, 128);
	std::shared_ptr<TTrainTimetable> timetable = std::make_shared<TTrainTimetable>();
	bool lateOnly = false, drawBadges = true, mergeNotes = true;

	static COLORREF BadgeColor(std::wstring_view train)
	{
		static constexpr std::array<std::pair<std::wstring_view, COLORREF>, 5> types{ { { L"ICE", RGB(176, 18, 46) }, { L"IC", RGB(32, 88, 160) },
			{ L"EC", RGB(0, 122, 112) }, { L"RE", RGB(96, 104, 112) }, { L"FLX", RGB(66, 140, 30) } } };
		const auto type = train.substr(0, train.find(L' '));
		return std::ranges::find(types, type, &std::pair<std::wstring_view, COLORREF>::first)->second;
	}

	// For example "ICE 1007 to Frankfurt (M) Hbf, Bremen Hbf 07:40" or "Note on IC 2213: Through train ...".
	std::wstring Describe(TGridCoord cell)
	{
		auto& grid = Demo<TDataGrid>("Timetable");
		const int row = grid.GetSourceRow(cell.Row);
		if (timetable->IsNote(row))
			return std::format(L"Note on {}: {}", timetable->TrainName(row), timetable->Note(row));
		return std::format(L"{} to {}, {} {}", timetable->TrainName(row), timetable->Destination(row), grid.Columns.Get(cell.Col).Caption,
			grid.GetDisplayText(cell));
	}
};
