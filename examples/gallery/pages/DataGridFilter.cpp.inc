// The stock list of a plant nursery: 3,000 lots of 44 species, potted from 9 cm pots to 20 litre containers. Each lot has
// a place and a bed on the site, a height at sale, a price and the number of plants left. A sold-out lot shows 0 in stock.
// The plant type picture is an index into the grid's Images, the color a COLORREF of the flowers, berries or leaves, the
// stock level a percentage for its bar and the organic mark 0 or 1 for a check box.
class TNurseryStock final : public TDataGridSource
{
public:
	static constexpr int LotCount = 3000;
	static constexpr int CommonNameField = 2, TypeField = 4, LocationField = 5, HeightField = 7, PriceField = 8, StockField = 9, PictureField = 10,
						 ColorField = 11, LevelField = 12, OrganicField = 13, BedField = 14;
	static constexpr int FullStock = 43;

	int GetRowCount() const override
	{
		return LotCount;
	}

	std::uint64_t GetRowId(int row) const override
	{
		return static_cast<std::uint64_t>(row);
	}

	void GetValue(int row, int field, TDataGridValue& value) const override
	{
		const int species = row * 7 % Plants.size();
		const auto& plant = Plants[species];
		const auto& type = Types[plant.Type];
		const int pot = type.FirstPot + row / 7 % 3;
		const int plants = std::max(0, (row * 37 + 11) % 53 - 9);
		switch (field)
		{
			case 0:
				value.Integer = 10001 + row;
				break;
			case 1:
				value.Text = plant.Species;
				break;
			case 2:
				value.Text = plant.Common;
				break;
			case 3:
				value.Text = plant.Family;
				break;
			case TypeField:
				value.Text = type.Name;
				break;
			case LocationField:
				value.Text = type.Locations[row / 3 % 3];
				break;
			case 6:
				value.Text = Pots[pot].Name;
				break;
			case 7:
				value.Integer = plant.Height * Pots[pot].Growth / 100;
				break;
			case 8:
				value.Currency = TDecimal(plant.Cents * Pots[pot].Price / 100 / 50 * 50 + 49, 2);
				break;
			case StockField:
				value.Integer = plants;
				break;
			case PictureField:
				value.Integer = plant.Type;
				break;
			case ColorField:
				value.Integer = static_cast<int>(Colors[species]);
				break;
			case LevelField:
				value.Integer = plants * 100 / FullStock;
				break;
			case OrganicField:
				value.Integer = row % 4 == 1 ? 1 : 0;
				break;
			case BedField:
				value.Text = Beds[row];
				break;
		}
	}

	TNurseryStock()
	{
		for (int row = 0; row < LotCount; ++row)
			Beds[row] = std::format(L"{}{}", L"ABCDEF"[row % 6], 1 + row * 7 % 120);
	}

private:
	struct TPlantType
	{
		std::wstring_view Name;
		std::array<std::wstring_view, 3> Locations;
		int FirstPot;
	};

	struct TPot
	{
		std::wstring_view Name;
		int Growth, Price;
	};

	struct TPlant
	{
		std::wstring_view Species, Common, Family;
		int Type, Height, Cents;
	};

	static constexpr std::array<TPlantType, 7> Types{ { { L"Perennial", { L"Greenhouse 1", L"Field A", L"Sales yard" }, 0 },
		{ L"Shrub", { L"Field A", L"Field B", L"Sales yard" }, 2 }, { L"Tree", { L"Field B", L"Field C", L"Field C" }, 4 },
		{ L"Fern", { L"Shade house", L"Shade house", L"Shade house" }, 0 }, { L"Grass", { L"Polytunnel", L"Sales yard", L"Polytunnel" }, 1 },
		{ L"Climber", { L"Greenhouse 2", L"Polytunnel", L"Sales yard" }, 1 }, { L"Herb", { L"Greenhouse 2", L"Sales yard", L"Greenhouse 2" }, 0 } } };

	// Growth and Price are percentages of the plant's height and price in a 2 litre pot.
	static constexpr std::array<TPot, 7> Pots{ { { L"P9", 50, 45 }, { L"1 L", 70, 75 }, { L"2 L", 100, 100 }, { L"3 L", 120, 130 },
		{ L"5 L", 150, 180 }, { L"10 L", 200, 280 }, { L"20 L", 260, 420 } } };

	static constexpr std::array<TPlant, 44> Plants{ {
		{ L"Lavandula angustifolia 'Hidcote'", L"English lavender", L"Lamiaceae", 0, 30, 650 },
		{ L"Salvia nemorosa 'Caradonna'", L"Balkan clary", L"Lamiaceae", 0, 40, 720 },
		{ L"Nepeta \u00d7 faassenii", L"Catmint", L"Lamiaceae", 0, 35, 600 },
		{ L"Geranium 'Rozanne'", L"Cranesbill", L"Geraniaceae", 0, 30, 890 },
		{ L"Echinacea purpurea", L"Purple coneflower", L"Asteraceae", 0, 50, 750 },
		{ L"Rudbeckia fulgida 'Goldsturm'", L"Black-eyed Susan", L"Asteraceae", 0, 45, 690 },
		{ L"Helenium 'Moerheim Beauty'", L"Sneezeweed", L"Asteraceae", 0, 60, 790 },
		{ L"Anemone \u00d7 hybrida 'Honorine Jobert'", L"Japanese anemone", L"Ranunculaceae", 0, 55, 850 },
		{ L"Helleborus niger", L"Christmas rose", L"Ranunculaceae", 0, 25, 1190 },
		{ L"Alchemilla mollis", L"Lady's mantle", L"Rosaceae", 0, 30, 590 },
		{ L"Hosta 'June'", L"Plantain lily", L"Asparagaceae", 0, 30, 990 },
		{ L"Rosa 'Gertrude Jekyll'", L"English shrub rose", L"Rosaceae", 1, 60, 1990 },
		{ L"Rosa rugosa", L"Japanese rose", L"Rosaceae", 1, 70, 1250 },
		{ L"Hydrangea macrophylla 'Endless Summer'", L"Bigleaf hydrangea", L"Hydrangeaceae", 1, 45, 1890 },
		{ L"Hydrangea paniculata 'Limelight'", L"Panicle hydrangea", L"Hydrangeaceae", 1, 60, 2150 },
		{ L"Buddleja davidii 'Black Knight'", L"Butterfly bush", L"Scrophulariaceae", 1, 80, 1190 },
		{ L"Viburnum tinus", L"Laurustinus", L"Viburnaceae", 1, 50, 1450 },
		{ L"Cornus sanguinea 'Midwinter Fire'", L"Dogwood", L"Cornaceae", 1, 60, 1290 },
		{ L"Ilex aquifolium", L"Holly", L"Aquifoliaceae", 1, 50, 1590 },
		{ L"Rhododendron 'Cunningham's White'", L"Rhododendron", L"Ericaceae", 1, 40, 2250 },
		{ L"Calluna vulgaris", L"Heather", L"Ericaceae", 1, 15, 450 },
		{ L"Acer palmatum 'Bloodgood'", L"Japanese maple", L"Sapindaceae", 2, 90, 3900 },
		{ L"Betula utilis var. jacquemontii", L"Himalayan birch", L"Betulaceae", 2, 180, 4900 },
		{ L"Malus 'Red Sentinel'", L"Crab apple", L"Rosaceae", 2, 150, 4400 },
		{ L"Amelanchier lamarckii", L"Snowy mespilus", L"Rosaceae", 2, 140, 4200 },
		{ L"Prunus 'Amanogawa'", L"Flowering cherry", L"Rosaceae", 2, 160, 4600 },
		{ L"Sorbus aucuparia", L"Rowan", L"Rosaceae", 2, 170, 3800 },
		{ L"Dryopteris filix-mas", L"Male fern", L"Dryopteridaceae", 3, 40, 890 },
		{ L"Polystichum setiferum", L"Soft shield fern", L"Dryopteridaceae", 3, 35, 950 },
		{ L"Athyrium niponicum 'Pictum'", L"Japanese painted fern", L"Athyriaceae", 3, 25, 1090 },
		{ L"Asplenium scolopendrium", L"Hart's-tongue fern", L"Aspleniaceae", 3, 25, 850 },
		{ L"Miscanthus sinensis 'Gracillimus'", L"Maiden grass", L"Poaceae", 4, 80, 1290 },
		{ L"Stipa tenuissima", L"Mexican feather grass", L"Poaceae", 4, 40, 690 },
		{ L"Pennisetum alopecuroides 'Hameln'", L"Fountain grass", L"Poaceae", 4, 45, 890 },
		{ L"Carex 'Evergold'", L"Japanese sedge", L"Cyperaceae", 4, 25, 750 },
		{ L"Clematis 'Nelly Moser'", L"Clematis", L"Ranunculaceae", 5, 90, 1490 },
		{ L"Lonicera periclymenum", L"Honeysuckle", L"Caprifoliaceae", 5, 80, 1150 },
		{ L"Hedera helix", L"Common ivy", L"Araliaceae", 5, 60, 650 },
		{ L"Trachelospermum jasminoides", L"Star jasmine", L"Apocynaceae", 5, 70, 1790 },
		{ L"Salvia rosmarinus", L"Rosemary", L"Lamiaceae", 6, 30, 550 },
		{ L"Thymus vulgaris", L"Common thyme", L"Lamiaceae", 6, 15, 390 },
		{ L"Mentha spicata", L"Spearmint", L"Lamiaceae", 6, 25, 350 },
		{ L"Allium schoenoprasum", L"Chives", L"Amaryllidaceae", 6, 25, 320 },
		{ L"Origanum vulgare", L"Oregano", L"Lamiaceae", 6, 20, 390 },
	} };

	// The color of each species' flowers, or of its berries, bark or leaves where those catch the eye, in the order of Plants.
	static constexpr std::array<COLORREF, 44> Colors{ RGB(124, 92, 170), RGB(92, 60, 150), RGB(140, 130, 200), RGB(90, 100, 200), RGB(200, 80, 140),
		RGB(240, 180, 30), RGB(200, 80, 40), RGB(245, 245, 240), RGB(240, 236, 225), RGB(190, 200, 80), RGB(180, 160, 210), RGB(230, 110, 150),
		RGB(200, 40, 120), RGB(90, 120, 210), RGB(210, 225, 160), RGB(80, 30, 90), RGB(245, 230, 235), RGB(230, 120, 40), RGB(190, 20, 30),
		RGB(245, 245, 245), RGB(190, 90, 160), RGB(150, 20, 30), RGB(235, 235, 228), RGB(190, 30, 40), RGB(245, 245, 240), RGB(245, 180, 200),
		RGB(230, 90, 30), RGB(70, 140, 60), RGB(90, 150, 80), RGB(160, 150, 170), RGB(60, 130, 60), RGB(190, 170, 130), RGB(220, 200, 140),
		RGB(200, 180, 170), RGB(210, 190, 60), RGB(230, 160, 200), RGB(240, 210, 120), RGB(40, 100, 40), RGB(250, 250, 245), RGB(120, 140, 210),
		RGB(200, 170, 220), RGB(90, 160, 90), RGB(190, 140, 210), RGB(210, 170, 210) };

	// A bed is a row letter and a number on the site, for example C12.
	std::array<std::wstring, LotCount> Beds;
};

class TDataGridFilterPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_DataGridFilter::Fields FormFields;

	void ConfigureExample() override
	{
		Demo<TDataGrid>("Stock").SetSource(stock);
	}

	// The grid asks for each comparison in a sort column. Beds compare by row letter and then by number, so A9 comes
	// before A10. Other columns leave Result empty and get the comparison of their kind.
	void Handle_CompareBeds(TComponent&, TDataGridSortCompare& compare)
	{
		if (compare.Field != TNurseryStock::BedField || plainBeds)
			return;
		const std::wstring_view first = compare.First.Text, second = compare.Second.Text;
		if (first[0] != second[0])
			compare.Result = first[0] < second[0] ? -1 : 1;
		else
			compare.Result = std::stoi(std::wstring(first.substr(1))) - std::stoi(std::wstring(second.substr(1)));
	}

	// The comparison changes, so RefreshSource sorts the rows again with it.
	void Handle_PlainBedsClick(TComponent& sender)
	{
		plainBeds = static_cast<TCheckBox&>(sender).Checked;
		Demo<TDataGrid>("Stock").RefreshSource();
		Log(sender, L"OnClick", plainBeds ? L"Beds sort as plain text" : L"Beds sort naturally");
	}

	// SetSortKeys takes the whole key sequence, most significant first.
	void Handle_ByTypePriceClick(TComponent& sender)
	{
		const std::array keys{ TDataGridSortKey{ TypeColumn }, TDataGridSortKey{ PriceColumn } };
		Demo<TDataGrid>("Stock").SetSortKeys(keys);
		Log(sender, L"OnClick", L"Sorted by type, then price");
	}

	// ClearSort returns to the source order, which is lot order.
	void Handle_LotOrderClick(TComponent& sender)
	{
		Demo<TDataGrid>("Stock").ClearSort();
		Log(sender, L"OnClick", L"Lot order");
	}

	// OnSortChange follows a sort made with the headings, after the rows are in their new order. Rows keep their identity,
	// so the selected lot stays selected wherever it moves. Sorting from code, as the two buttons do, raises no event.
	void Handle_SortChanged(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("Stock");
		std::wstring order;
		for (const auto& key : grid.GetSortKeys())
		{
			const auto direction = key.Direction == TListSortIndicator::Descending ? L"descending" : L"ascending";
			order += std::format(L"{}{} {}", order.empty() ? L"Sorted by " : L", then ", grid.Columns.Get(key.Column).Caption, direction);
		}
		const int row = grid.GetCurrentCell().Row;
		Log(sender, L"OnSortChange",
			std::format(L"{}, lot {} {} still selected, now row {}", order.empty() ? L"Lot order" : order, grid.GetDisplayText({ 0, row }),
				grid.GetDisplayText({ CommonNameColumn, row }), row + 1));
	}

	// The application's own filter is a predicate on source rows. It can test values that no column shows, and it applies
	// before the column filters, so their lists offer only the lots it accepts.
	void Handle_OptionClick(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("Stock");
		const bool inStock = OptionChecked();
		if (inStock)
		{
			grid.SetRowFilter(
				[](const TDataGridSource& source, int row)
				{
					TDataGridValue plants;
					source.GetValue(row, TNurseryStock::StockField, plants);
					return plants.Integer > 0;
				});
		}
		else
			grid.SetRowFilter({});
		Log(sender, L"OnClick", std::format(L"{}: {} lots shown", inStock ? L"Only plants in stock" : L"Sold-out lots included", grid.RowCount));
	}

	// SetColumnFilter takes the typed values to keep, here one location. Its heading shows the filter symbol, and the
	// heading's list can widen the filter again.
	void Handle_ShadePlantsClick(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("Stock");
		TDataGridValue shadeHouse;
		shadeHouse.Text = L"Shade house";
		grid.SetColumnFilter(LocationColumn, std::array{ shadeHouse });
		Log(sender, L"OnClick", std::format(L"Shade house only: {} lots shown", grid.RowCount));
	}

	// ClearFilters would also remove the in-stock predicate, so the column filters and conditions are cleared one by one.
	void Handle_ClearFiltersClick(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("Stock");
		Control<TTextEdit>("Views.Example.Options.NameContains").Caption = L"";
		Demo<TMenuItem>("PriceBands.AllPrices").Checked = true;
		for (int col = 0; col < grid.ColCount; ++col)
			grid.ClearColumnFilter(col);
		Log(sender, L"OnClick", std::format(L"Column filters cleared: {} lots shown", grid.RowCount));
	}

	// OnFilterChange follows a filter the user changes in a heading's list, after the rows are filtered. Filters set from
	// code, as the two buttons do, raise no event.
	void Handle_FilterChanged(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("Stock");
		std::wstring filtered;
		for (int col = 0; col < grid.ColCount; ++col)
		{
			if (grid.HasColumnFilter(col))
				filtered += (filtered.empty() ? L"Filtered by " : L", ") + std::wstring(grid.Columns.Get(col).Caption);
		}
		Log(sender, L"OnFilterChange", std::format(L"{}: {} lots shown", filtered.empty() ? L"No column filters" : filtered, grid.RowCount));
	}

	// A text condition keeps the lots whose common name contains the typed text, in any capitals. It replaces a value
	// filter on the column, and the heading shows the filter symbol.
	void Handle_NameContainsChange(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("Stock");
		const auto text = Control<TTextEdit>("Views.Example.Options.NameContains").GetEditText();
		if (text.empty())
		{
			grid.ClearColumnFilter(CommonNameColumn);
			Log(sender, L"OnEditChange", std::format(L"No name condition: {} lots shown", grid.RowCount));
			return;
		}
		TDataGridValue part;
		part.Text = text;
		grid.SetColumnCondition(CommonNameColumn, { TDataGridFilterOp::Contains, part });
		Log(sender, L"OnEditChange", std::format(L"Common name contains \u201c{}\u201d: {} lots shown", text, grid.RowCount));
	}

	// A numeric condition keeps the heights from the first through the second value. The grid rejects a reversed range,
	// so the page reports it instead.
	void Handle_HeightRangeClick(TComponent& sender)
	{
		const auto height = [this](const char* name)
		{
			TDataGridValue value;
			value.Integer = Control<TNumericUpDown>(std::string("Views.Example.Options.") + name).Value.GetCoefficient();
			return value;
		};
		const auto lowest = height("HeightFrom"), highest = height("HeightTo");
		if (lowest.Integer > highest.Integer)
		{
			Log(sender, L"OnClick", L"The first height is above the second");
			return;
		}
		auto& grid = Demo<TDataGrid>("Stock");
		grid.SetColumnCondition(HeightColumn, { TDataGridFilterOp::Between, lowest, highest });
		Log(sender, L"OnClick", std::format(L"Height {} to {} cm: {} lots shown", lowest.Integer, highest.Integer, grid.RowCount));
	}

	// The Price heading opens the page's own menu of price ranges below its arrow instead of the value list.
	void Handle_HeaderButtonClicked(TComponent& sender, TDataGridHeaderButton& button)
	{
		if (button.Column != PriceColumn)
			return;
		button.Allow = false;
		Log(sender, L"OnHeaderButtonClick", L"Price ranges opened");
		POINT corner{ button.ButtonRect.left, button.ButtonRect.bottom };
		ClientToScreen(Demo<TDataGrid>("Stock").GetHandle(), &corner);
		Demo<TContextMenu>("PriceBands").Popup(HostForm(), { corner.x, corner.y });
	}

	// Each range is one condition on the Price column: below, between or above whole amounts. All prices removes it.
	void Handle_PriceBandClick(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("Stock");
		auto& band = static_cast<TMenuItem&>(sender);
		const auto chosen = [&](const char* name)
		{
			return &band == &Demo<TMenuItem>(std::string("PriceBands.") + name);
		};
		const auto price = [](int amount)
		{
			TDataGridValue value;
			value.Currency = TDecimal(amount, 0);
			return value;
		};
		band.Checked = true;
		if (chosen("AllPrices"))
			grid.ClearColumnFilter(PriceColumn);
		else if (chosen("Under10"))
			grid.SetColumnCondition(PriceColumn, { TDataGridFilterOp::Less, price(10) });
		else if (chosen("From10To25"))
			grid.SetColumnCondition(PriceColumn, { TDataGridFilterOp::Between, price(10), price(25) });
		else if (chosen("From25To50"))
			grid.SetColumnCondition(PriceColumn, { TDataGridFilterOp::Between, price(25), price(50) });
		else
			grid.SetColumnCondition(PriceColumn, { TDataGridFilterOp::Greater, price(50) });
		Log(sender, L"OnClick", std::format(L"Price: {}, {} lots shown", band.Caption, grid.RowCount));
	}

	// Enter in the search box finds the next match, as Find next does.
	void Handle_FindInvoked(TComponent& sender)
	{
		Find(sender, L"OnInvokeSearch", false);
	}

	void Handle_FindNextClick(TComponent& sender)
	{
		Find(sender, L"OnClick", false);
	}

	void Handle_FindPreviousClick(TComponent& sender)
	{
		Find(sender, L"OnClick", true);
	}

protected:
	static constexpr int CommonNameColumn = 3, TypeColumn = 6, LocationColumn = 7, BedColumn = 8, HeightColumn = 10, PriceColumn = 11;
	std::shared_ptr<TNurseryStock> stock = std::make_shared<TNurseryStock>();
	bool plainBeds = false;

	// FindCell searches the displayed text of the shown rows, starting after the current cell and wrapping once. A match
	// becomes the current cell and scrolls into view. A miss leaves the grid as it is.
	void Find(TComponent& sender, std::wstring_view event, bool previous)
	{
		const auto text = Demo<TSearchBox>("Find").GetEditText();
		if (text.empty())
			return;
		const auto option = [this](const char* name)
		{
			return Demo<TCheckBox>(name).Checked;
		};
		auto& grid = Demo<TDataGrid>("Stock");
		if (!grid.FindCell(text, { .Previous = previous, .WholeCell = option("WholeCell"), .MatchCase = option("MatchCase") }))
		{
			Log(sender, event, std::format(L"\u201c{}\u201d not found", text));
			return;
		}
		const auto cell = grid.GetCurrentCell();
		Log(sender, event,
			std::format(L"\u201c{}\u201d found in {}: {}, lot {}, row {}", text, grid.Columns.Get(cell.Col).Caption, grid.GetDisplayText(cell),
				grid.GetDisplayText({ 0, cell.Row }), cell.Row + 1));
	}
};
