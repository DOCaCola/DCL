// Hourly readings from twelve weather stations, one row per station and hour from 1 January 2016. Nothing is stored per row:
// every value is computed from the reading number when the grid asks for it. The sky, the warmth swatch and the humidity
// bar are graphical columns that read integers like the others, and the station icon comes from an integer field too.
class TWeatherReadings final : public TDataGridSource
{
public:
	// The order of the pictures in the page's ReadingIcons list: the seven skies, then the four station kinds.
	enum class TSky
	{
		Clear,
		ClearNight,
		PartlyCloudy,
		Overcast,
		Rain,
		Snow,
		Fog
	};

	enum class TPlace
	{
		Airport = 7,
		City,
		Coast,
		Mountain
	};
	static constexpr int SkyField = 9, WarmthField = 10, PlaceField = 11;
	int Count = 1'000'000;
	// The source can hand over its readings in reverse without any sorting, because reading N is simply row Count - N.
	bool NewestFirst = false;

	int ReadingAt(int row) const
	{
		return NewestFirst ? Count - 1 - row : row;
	}

	int RowOf(int reading) const
	{
		return ReadingAt(reading);
	}

	int GetRowCount() const override
	{
		return Count;
	}

	// The reading number identifies a row in either order, so the grid keeps the selected reading when the order flips.
	std::uint64_t GetRowId(int row) const override
	{
		return static_cast<std::uint64_t>(ReadingAt(row));
	}

	// Each field hands over the value kind of its column: the reading number and whole measurements as integers, the
	// others as floating point numbers and the time as a date and time. The sky is an index into the grid's Images, the
	// warmth a COLORREF, the humidity a percentage for its bar and the place another index into the Images.
	void GetValue(int position, int field, TDataGridValue& value) const override
	{
		const int row = ReadingAt(position);
		const auto& station = Stations[row % Stations.size()];
		const int hour = row / static_cast<int>(Stations.size());
		switch (field)
		{
			case 0:
				value.Integer = row + 1;
				break;
			case 1:
				value.Text = station.Name;
				break;
			case 2:
				value.DateTime = Time(hour);
				break;
			case 3:
				value.Float = Temperature(row);
				break;
			case 4:
				value.Integer = std::lround(Humidity(row));
				break;
			case 5:
				value.Integer = std::lround(station.Wind * (0.8 + 0.5 * Noise(row, 3)));
				break;
			case 6:
				value.Text = Compass[(12 + static_cast<int>(std::lround(4 * Noise(row, 4)))) % 16];
				break;
			case 7:
				value.Float = 1013 + 9 * std::sin(2 * Pi * hour / 97) + 5 * std::sin(2 * Pi * hour / 331) + 1.5 * Noise(row, 5);
				break;
			case 8:
				value.Float = Rain(row);
				break;
			case SkyField:
				value.Integer = static_cast<int>(Sky(row));
				break;
			case WarmthField:
				value.Integer = Warmth(Temperature(row));
				break;
			case PlaceField:
				value.Integer = static_cast<int>(station.Place);
				break;
		}
	}

	static std::wstring Grouped(int number)
	{
		static const std::locale english("en-US");
		return std::format(english, L"{:L}", number);
	}

private:
	struct TStation
	{
		std::wstring_view Name;
		double Mean, Swing, Daily, Wind;
		TPlace Place;
	};

	static constexpr double Pi = 3.14159265358979;
	static constexpr std::array<TStation, 12> Stations{ { { L"Hamburg-Fuhlsb\u00fcttel", 9.5, 8, 4, 16, TPlace::Airport },
		{ L"Berlin-Tempelhof", 10, 9.5, 4.5, 13, TPlace::City }, { L"Zugspitze", -4.5, 7, 2, 32, TPlace::Mountain },
		{ L"Kap Arkona", 8.5, 7.5, 2.5, 24, TPlace::Coast }, { L"Brocken", 3.5, 7.5, 2.5, 30, TPlace::Mountain },
		{ L"Frankfurt/Main", 10.5, 9.5, 5, 12, TPlace::Airport }, { L"M\u00fcnchen-Stadt", 9.5, 9.5, 5, 10, TPlace::City },
		{ L"Helgoland", 9.5, 6, 1.5, 28, TPlace::Coast }, { L"Feldberg/Schwarzwald", 4, 7.5, 2.5, 26, TPlace::Mountain },
		{ L"Dresden-Klotzsche", 9.5, 9.5, 4.5, 13, TPlace::Airport }, { L"K\u00f6ln/Bonn", 10.5, 8.5, 4.5, 12, TPlace::Airport },
		{ L"Fichtelberg", 3.5, 8, 2.5, 22, TPlace::Mountain } } };
	static constexpr std::array<std::wstring_view, 16> Compass{ L"N", L"NNE", L"NE", L"ENE", L"E", L"ESE", L"SE", L"SSE", L"S", L"SSW", L"SW", L"WSW",
		L"W", L"WNW", L"NW", L"NNW" };

	static double Season(int row)
	{
		const int hour = row / static_cast<int>(Stations.size());
		return std::cos(2 * Pi * (hour / 24 - 15) / 365.2425);
	}

	static double Afternoon(int row)
	{
		const int hour = row / static_cast<int>(Stations.size());
		return std::cos(2 * Pi * (hour % 24 - 15) / 24);
	}

	static double Temperature(int row)
	{
		const auto& station = Stations[row % Stations.size()];
		return station.Mean - station.Swing * Season(row) + station.Daily * Afternoon(row) + 2.5 * Noise(row, 1);
	}

	static double Humidity(int row)
	{
		return std::clamp(76 + 10 * Season(row) - 14 * Afternoon(row) + 10 * Noise(row, 2), 22.0, 100.0);
	}

	static double Rain(int row)
	{
		return Humidity(row) > 82 && Noise(row, 6) > 0.4 ? 6 * (Noise(row, 6) - 0.4) : 0.0;
	}

	// Rain below freezing falls as snow. Saturated air without rain is fog, and the cloud cover decides the rest. The sun
	// shows from seven in the morning to seven in the evening.
	static TSky Sky(int row)
	{
		if (Rain(row) > 0)
			return Temperature(row) < 0.5 ? TSky::Snow : TSky::Rain;
		if (Humidity(row) > 97)
			return TSky::Fog;
		const double clouds = Noise(row, 7);
		if (clouds > 0.3)
			return TSky::Overcast;
		const int hour = row / static_cast<int>(Stations.size()) % 24;
		if (hour < 7 || hour >= 19)
			return TSky::ClearNight;
		return clouds > -0.3 ? TSky::PartlyCloudy : TSky::Clear;
	}

	// Blue below freezing through green and yellow to red at 30 °C and above.
	static int Warmth(double celsius)
	{
		struct TStop
		{
			double Celsius;
			int Red, Green, Blue;
		};

		static constexpr std::array<TStop, 5> Stops{ { { -10, 49, 99, 196 }, { 0, 86, 180, 233 }, { 10, 112, 190, 104 }, { 20, 246, 196, 63 },
			{ 30, 222, 66, 52 } } };
		const double t = std::clamp(celsius, Stops.front().Celsius, Stops.back().Celsius);
		int upper = 1;
		while (upper < static_cast<int>(Stops.size()) - 1 && t > Stops[upper].Celsius)
			++upper;
		const auto& low = Stops[upper - 1];
		const auto& high = Stops[upper];
		const double share = (t - low.Celsius) / (high.Celsius - low.Celsius);
		const auto blend = [share](int from, int to)
		{
			return static_cast<BYTE>(std::lround(from + (to - from) * share));
		};
		return static_cast<int>(RGB(blend(low.Red, high.Red), blend(low.Green, high.Green), blend(low.Blue, high.Blue)));
	}

	// A repeatable value between -1 and 1 for each reading and measurement.
	static double Noise(int row, int measurement)
	{
		std::uint64_t x = static_cast<std::uint64_t>(row) * 0x9E3779B97F4A7C15ull + static_cast<std::uint64_t>(measurement) * 0xBF58476D1CE4E5B9ull;
		x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
		x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
		x ^= x >> 31;
		return static_cast<double>(x >> 11) / static_cast<double>(1ull << 52) - 1;
	}

	static TCivilDateTime Time(int hour)
	{
		using namespace std::chrono;
		const year_month_day date{ sys_days{ 2016y / January / 1 } + days{ hour / 24 } };
		return TCivilDateTime(TCivilDate(static_cast<int>(date.year()), static_cast<int>(static_cast<unsigned>(date.month())),
								  static_cast<int>(static_cast<unsigned>(date.day()))),
			hour % 24);
	}
};

class TDataGridRowsPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_DataGridRows::Fields FormFields;

	// The grid keeps a shared reference to the source and asks it for the row count and the visible values as it paints.
	void ConfigureExample() override
	{
		Demo<TDataGrid>("Readings").SetSource(readings);
		ShowMemory();
	}

	void EnterPage() override
	{
		Demo<TTimer>("Meter").Enabled = true;
		ShowMemory();
	}

	void LeavePage() override
	{
		Demo<TTimer>("Meter").Enabled = false;
	}

	void Handle_OptionClick(TComponent& sender)
	{
		const bool rows = OptionChecked();
		Demo<TDataGrid>("Readings").RowSelect = rows;
		Log(sender, L"OnClick", rows ? L"Whole rows selected" : L"Single cells selected");
	}

	// The source reports the new count, and RefreshSource makes the grid ask for it again.
	void Handle_RowCountClick(TComponent& sender)
	{
		const auto& name = sender.GetName();
		const int count = name == "Rows10k" ? 10'000 : name == "Rows100k" ? 100'000 : 1'000'000;
		readings->Count = count;
		Demo<TDataGrid>("Readings").RefreshSource();
		auto& jump = Demo<TNumericUpDown>("JumpRow");
		jump.Maximum = TDecimal(count);
		if (jump.Value.GetCoefficient() > count)
			jump.Value = TDecimal(count);
		MeasureRepaint();
		Log(sender, L"OnClick", std::format(L"{} readings", TWeatherReadings::Grouped(count)));
	}

	// Jumping selects the reading and scrolls it to the top. The time covers the scroll and the repaint of the new rows.
	void Handle_JumpClick(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("Readings");
		const int row = readings->RowOf(static_cast<int>(Demo<TNumericUpDown>("JumpRow").Value.GetCoefficient()) - 1);
		const auto started = std::chrono::steady_clock::now();
		grid.SelectCell({ grid.GetCurrentCell().Col, row });
		grid.TopRow = row;
		UpdateWindow(grid.GetHandle());
		Demo<TLabel>("JumpTime").Caption = Elapsed(started);
		Log(sender, L"OnClick", Describe(row));
	}

	void Handle_RepaintClick(TComponent& sender)
	{
		MeasureRepaint();
		Log(sender, L"OnClick", std::format(L"Repainted in {}", Demo<TLabel>("RepaintTime").GetCaption()));
	}

	// OnSelectionChange reports selections made with the mouse or the keyboard.
	void Handle_ReadingSelected(TComponent& sender)
	{
		const int row = Demo<TDataGrid>("Readings").GetCurrentCell().Row;
		Log(sender, L"OnSelectionChange", Describe(row));
	}

	// Enter or a double-click on a reading activates it. SearchColumn makes typed letters find the next reading of a station
	// by its name.
	void Handle_ReadingActivated(TComponent& sender, const TDataGridEditCell& cell)
	{
		Log(sender, L"OnRowActivate", Describe(cell.Cell.Row));
	}

	// The # and Time headings follow the source order, which the source reverses at once. Handled replaces the grid's own
	// sort of a million rows, and SetSortIndicator marks the order. The other headings sort in the grid as usual.
	void Handle_HeadingClick(TComponent& sender, int col, bool& handled)
	{
		auto& grid = Demo<TDataGrid>("Readings");
		const TDataGridColumns columns = grid.Columns;
		const int field = columns.Get(col).Field;
		if (field != 0 && field != 2)
			return;
		handled = true;
		const bool newestFirst = grid.GetSortIndicator(col) == TListSortIndicator::Ascending;
		grid.ClearSort();
		readings->NewestFirst = newestFirst;
		grid.RefreshSource();
		for (int other = 0; other < grid.ColCount; ++other)
			grid.SetSortIndicator(other, TListSortIndicator::None);
		grid.SetSortIndicator(col, newestFirst ? TListSortIndicator::Descending : TListSortIndicator::Ascending);
		Log(sender, L"OnColumnClick", newestFirst ? L"Newest readings first, in source order" : L"Oldest readings first, in source order");
	}

	void Handle_MeterTimer(TComponent&)
	{
		ShowMemory();
	}

protected:
	std::shared_ptr<TWeatherReadings> readings = std::make_shared<TWeatherReadings>();

	static std::wstring Elapsed(std::chrono::steady_clock::time_point started)
	{
		const std::chrono::duration<double, std::milli> elapsed = std::chrono::steady_clock::now() - started;
		return std::format(L"{:.2f} ms", elapsed.count());
	}

	void MeasureRepaint()
	{
		const auto started = std::chrono::steady_clock::now();
		RedrawWindow(Demo<TDataGrid>("Readings").GetHandle(), nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW);
		Demo<TLabel>("RepaintTime").Caption = Elapsed(started);
	}

	// The log shows the number, station, time and temperature of a reading as the grid displays them. A moved column
	// keeps its source field, so the fields are looked up among the displayed columns.
	std::wstring Describe(int row)
	{
		auto& grid = Demo<TDataGrid>("Readings");
		const TDataGridColumns columns = grid.Columns;
		const auto shown = [&](int field)
		{
			for (int col = 0; col < static_cast<int>(columns.GetCount()); ++col)
			{
				const int source = columns.Get(col).Field < 0 ? col : columns.Get(col).Field;
				if (source == field)
					return grid.GetDisplayText({ col, row });
			}
			return std::wstring();
		};
		return std::format(L"Reading {}: {}, {}, {} \u00b0C", shown(0), shown(1), shown(2), shown(3));
	}

	// The private bytes of the whole Gallery process, refreshed every second while the page is shown.
	void ShowMemory()
	{
		PROCESS_MEMORY_COUNTERS_EX counters{ sizeof(counters) };
		GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters), sizeof(counters));
		Demo<TLabel>("Memory").Caption = std::format(L"{:.1f} MiB", counters.PrivateUsage / 1048576.0);
	}
};
