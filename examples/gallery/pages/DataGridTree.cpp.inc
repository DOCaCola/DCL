// The bodies of a small star catalog in tree order. Depth 0 is a constellation, 1 a star, 2 a planet and 3 a candidate
// moon. Distances are in light years, periods in days. Fields a body does not have stay empty. Notes describe the
// constellations and a few remarkable bodies, and run from a few words to two sentences.
namespace StarCatalog
{
	struct TBody
	{
		int Depth;
		std::wstring_view Name, Spectral;
		std::optional<double> Distance, Magnitude, Period;
		std::optional<int> Discovered;
	};

	constexpr TBody Constellation(std::wstring_view name)
	{
		return { 0, name };
	}

	constexpr TBody Star(std::wstring_view name, std::wstring_view spectral, double distance, std::optional<double> magnitude = {})
	{
		return { 1, name, spectral, distance, magnitude };
	}

	constexpr TBody Planet(std::wstring_view name, double period, int discovered)
	{
		return { 2, name, {}, {}, {}, period, discovered };
	}

	constexpr TBody Moon(std::wstring_view name, double period, int discovered)
	{
		return { 3, name, {}, {}, {}, period, discovered };
	}

	constexpr std::array Bodies{ Constellation(L"Andromeda"), Star(L"Alpheratz", L"B8 IVp", 97, 2.06), Star(L"Mirach", L"M0 III", 197, 2.05),
		Star(L"Upsilon Andromedae", L"F8 V", 44, 4.09), Planet(L"Upsilon Andromedae b", 4.62, 1996), Planet(L"Upsilon Andromedae c", 241.3, 1999),
		Planet(L"Upsilon Andromedae d", 1276, 1999),

		Constellation(L"Aquarius"), Star(L"Sadalsuud", L"G0 Ib", 540, 2.87), Star(L"Sadalmelik", L"G2 Ib", 520, 2.94),
		Star(L"Gliese 876", L"M4 V", 15.2, 10.2), Planet(L"Gliese 876 b", 61.1, 1998), Planet(L"Gliese 876 c", 30.1, 2001),
		Star(L"TRAPPIST-1", L"M8 V", 40.7, 18.8), Planet(L"TRAPPIST-1 b", 1.51, 2016), Planet(L"TRAPPIST-1 c", 2.42, 2016),
		Planet(L"TRAPPIST-1 d", 4.05, 2016), Planet(L"TRAPPIST-1 e", 6.10, 2017), Planet(L"TRAPPIST-1 f", 9.21, 2017),
		Planet(L"TRAPPIST-1 g", 12.35, 2017), Planet(L"TRAPPIST-1 h", 18.77, 2017),

		Constellation(L"Boötes"), Star(L"Arcturus", L"K1.5 III", 36.7, -0.05), Star(L"Izar", L"K0 II–III", 200, 2.37),
		Star(L"Tau Boötis", L"F7 V", 51, 4.50), Planet(L"Tau Boötis b", 3.31, 1996),

		Constellation(L"Cancer"), Star(L"Al Tarf", L"K4 III", 290, 3.52), Star(L"55 Cancri A", L"K0 IV–V", 41, 5.95),
		Planet(L"55 Cancri e", 0.74, 2004), Planet(L"55 Cancri b", 14.65, 1996), Planet(L"55 Cancri c", 44.4, 2004),
		Planet(L"55 Cancri f", 260, 2007),

		Constellation(L"Canis Major"), Star(L"Sirius", L"A1 V", 8.6, -1.46), Star(L"Adhara", L"B2 II", 430, 1.50),
		Star(L"Wezen", L"F8 Ia", 1600, 1.83),

		Constellation(L"Centaurus"), Star(L"Rigil Kentaurus", L"G2 V", 4.37, 0.01), Star(L"Toliman", L"K1 V", 4.37, 1.33),
		Star(L"Proxima Centauri", L"M5.5 Ve", 4.24, 11.13), Planet(L"Proxima Centauri d", 5.12, 2022), Planet(L"Proxima Centauri b", 11.19, 2016),
		Star(L"Hadar", L"B1 III", 390, 0.61),

		Constellation(L"Cetus"), Star(L"Diphda", L"K0 III", 96, 2.04), Star(L"Menkar", L"M1.5 IIIa", 250, 2.54),
		Star(L"Tau Ceti", L"G8 V", 11.9, 3.50), Planet(L"Tau Ceti g", 20.0, 2017), Planet(L"Tau Ceti h", 49.4, 2017),
		Planet(L"Tau Ceti e", 162.9, 2017), Planet(L"Tau Ceti f", 636.1, 2017),

		Constellation(L"Cygnus"), Star(L"Deneb", L"A2 Ia", 2600, 1.25), Star(L"Albireo", L"K3 II", 430, 3.05),
		Star(L"61 Cygni A", L"K5 V", 11.4, 5.21), Star(L"Kepler-186", L"M1 V", 580), Planet(L"Kepler-186 f", 129.9, 2014),
		Star(L"Kepler-1625", L"G", 8000), Planet(L"Kepler-1625 b", 287.4, 2016), Moon(L"Kepler-1625 b I", 22, 2018), Star(L"Kepler-1708", L"F", 5500),
		Planet(L"Kepler-1708 b", 737.1, 2021), Moon(L"Kepler-1708 b I", 4.6, 2021),

		Constellation(L"Eridanus"), Star(L"Achernar", L"B6 Vep", 139, 0.46), Star(L"Epsilon Eridani", L"K2 V", 10.5, 3.73),
		Planet(L"Epsilon Eridani b", 2690, 2000),

		Constellation(L"Gemini"), Star(L"Pollux", L"K0 III", 34, 1.14), Planet(L"Pollux b", 589.6, 2006), Star(L"Castor", L"A1 V", 51, 1.58),

		Constellation(L"Leo"), Star(L"Regulus", L"B8 IVn", 79, 1.40), Star(L"Denebola", L"A3 V", 36, 2.14),

		Constellation(L"Lyra"), Star(L"Vega", L"A0 V", 25, 0.03), Star(L"Sheliak", L"B7 Ve", 960, 3.52), Star(L"Kepler-62", L"K2 V", 990),
		Planet(L"Kepler-62 e", 122.4, 2013), Planet(L"Kepler-62 f", 267.3, 2013),

		Constellation(L"Orion"), Star(L"Rigel", L"B8 Ia", 860, 0.13), Star(L"Betelgeuse", L"M1–2 Ia–ab", 550, 0.50),
		Star(L"Bellatrix", L"B2 III", 250, 1.64), Star(L"Saiph", L"B0.5 Ia", 650, 2.09),

		Constellation(L"Pegasus"), Star(L"Enif", L"K2 Ib", 690, 2.39), Star(L"Scheat", L"M2.5 II–III", 196, 2.42),
		Star(L"Markab", L"B9 III", 133, 2.48), Star(L"51 Pegasi", L"G2 IV", 50.6, 5.49), Planet(L"51 Pegasi b", 4.23, 1995),

		Constellation(L"Scorpius"), Star(L"Antares", L"M1.5 Iab", 550, 1.06), Star(L"Shaula", L"B2 IV", 570, 1.62),

		Constellation(L"Taurus"), Star(L"Aldebaran", L"K5 III", 65, 0.86), Star(L"Elnath", L"B7 III", 134, 1.65),

		Constellation(L"Ursa Major"), Star(L"Alioth", L"A1 III–IVp", 83, 1.77), Star(L"Dubhe", L"K0 III", 123, 1.79),
		Star(L"Alkaid", L"B3 V", 104, 1.86), Star(L"47 Ursae Majoris", L"G1 V", 46, 5.03), Planet(L"47 Ursae Majoris b", 1078, 1996),
		Planet(L"47 Ursae Majoris c", 2391, 2002),

		Constellation(L"Virgo"), Star(L"Spica", L"B1 V", 250, 0.97), Star(L"70 Virginis", L"G4 V", 59, 4.98), Planet(L"70 Virginis b", 116.7, 1996) };

	constexpr int CountAtDepth(int depth)
	{
		return static_cast<int>(std::ranges::count(Bodies, depth, &TBody::Depth));
	}

	struct TNote
	{
		std::wstring_view Name, Text;
	};

	constexpr std::array Notes{ TNote{
									L"Andromeda", L"Home of the Andromeda Galaxy, the most distant object most people can see without a telescope." },
		TNote{ L"Alpheratz", L"Shared with Pegasus as a corner of the Great Square." },
		TNote{ L"Aquarius", L"A large, faint zodiac constellation. TRAPPIST-1 and its seven Earth-sized planets lie within its borders." },
		TNote{ L"Gliese 876", L"The first red dwarf found with a planet." },
		TNote{ L"TRAPPIST-1", L"An ultracool dwarf with seven rocky planets, three of them in the habitable zone." },
		TNote{ L"Boötes", L"The herdsman, led by Arcturus." },
		TNote{ L"Arcturus", L"An orange giant and the brightest star north of the celestial equator." },
		TNote{ L"Cancer", L"The faintest zodiac constellation, known for the Beehive Cluster." },
		TNote{ L"55 Cancri e", L"A lava world that circles its star in under a day." }, TNote{ L"Canis Major", L"The great dog." },
		TNote{ L"Sirius", L"The brightest star in the night sky, with a white dwarf companion." },
		TNote{ L"Centaurus", L"Holds the Alpha Centauri system, the nearest stars to the Sun." },
		TNote{ L"Proxima Centauri", L"A red dwarf and the closest star to the Sun." },
		TNote{ L"Proxima Centauri b", L"Orbits within its star's habitable zone." },
		TNote{ L"Cetus", L"The sea monster. Its variable star Mira was the first of its kind to be recognized." },
		TNote{ L"Tau Ceti", L"A Sun-like star twelve light years away, an early target in the search for signals." },
		TNote{ L"Cygnus", L"The swan along the Milky Way. The Kepler space telescope watched this field for four years." },
		TNote{ L"Albireo", L"A small telescope splits it into a gold and a blue star." },
		TNote{ L"61 Cygni A", L"The first star other than the Sun whose distance was measured, in 1838." },
		TNote{ L"Kepler-186 f", L"The first Earth-sized planet found in a habitable zone." },
		TNote{ L"Kepler-1625 b I", L"Proposed as the first moon outside the Solar System. It has not been confirmed." },
		TNote{ L"Kepler-1708 b I", L"A second moon candidate, also unconfirmed." },
		TNote{ L"Eridanus", L"A long river of stars that runs from Orion's foot to Achernar far in the south." },
		TNote{ L"Epsilon Eridani", L"A young star with a dust disk, one of the nearest Sun-like stars." },
		TNote{ L"Gemini", L"The twins Castor and Pollux." }, TNote{ L"Leo", L"The lion of spring evenings." },
		TNote{ L"Lyra", L"A small constellation with Vega, one corner of the Summer Triangle." },
		TNote{ L"Vega", L"The pole star about 14,000 years ago, and again in about 12,000 years." },
		TNote{ L"Orion", L"The hunter of winter evenings, with the red supergiant Betelgeuse on one shoulder and blue Rigel at his foot." },
		TNote{ L"Rigel", L"A blue supergiant, many thousand times as luminous as the Sun." },
		TNote{ L"Betelgeuse", L"A red supergiant that dimmed noticeably in 2019 and 2020." },
		TNote{ L"Pegasus", L"The Great Square of Pegasus marks autumn skies. 51 Pegasi b was the first planet found around a Sun-like star." },
		TNote{ L"51 Pegasi b", L"A hot Jupiter that circles its star in about four days." },
		TNote{ L"Scorpius", L"Red Antares marks the heart of the scorpion." },
		TNote{ L"Antares", L"Its name means rival of Mars, for its red color." },
		TNote{ L"Taurus", L"The bull, with Aldebaran, the Pleiades and the Hyades." },
		TNote{ L"Ursa Major", L"Its seven brightest stars form the Big Dipper." }, TNote{ L"Virgo", L"The largest zodiac constellation." } };
} // namespace StarCatalog

// The catalog as a tree source. Source rows 0 to 17 are the constellations, the roots. Every other body gets a source
// row after them, and each branch keeps the rows of its children. The grid asks HasChildren to draw the expand glyph
// and GetChildCount when the branch first opens, which is when the catalog loads it. The picture of a body is an index
// into the grid's Images, one per depth, and a star's color a COLORREF that follows its spectral class.
class TStarCatalog final
	: public TDataGridSource
	, public TDataGridHierarchy
{
public:
	static constexpr int RootCount = StarCatalog::CountAtDepth(0), BodyCount = static_cast<int>(StarCatalog::Bodies.size());
	static constexpr int DistanceField = 3, NotesField = 7, PictureField = 8, ColorField = 9;
	static constexpr std::array<std::wstring_view, 4> Kinds{ L"Constellation", L"Star", L"Planet", L"Moon candidate" };

	// Called once per branch, when the grid first asks for its children.
	std::function<void(int row)> BranchLoaded;

	TStarCatalog()
	{
		// The tree order lists each body after its parent, so the latest body at the depth above is the parent.
		std::array<int, 4> latest{};
		int nextRoot = 0, nextChild = RootCount;
		for (const auto& body : StarCatalog::Bodies)
		{
			const int row = body.Depth == 0 ? nextRoot++ : nextChild++;
			bodies[row] = &body;
			const auto note = std::ranges::find(StarCatalog::Notes, body.Name, &StarCatalog::TNote::Name);
			if (note != StarCatalog::Notes.end())
				notes[row] = note->Text;
			latest[body.Depth] = row;
			if (body.Depth > 0)
				children[latest[body.Depth - 1]].push_back(row);
		}
	}

	int GetRowCount() const override
	{
		return RootCount;
	}

	const TDataGridHierarchy* GetHierarchy() const noexcept override
	{
		return this;
	}

	bool HasChildren(int row) const override
	{
		return !children[row].empty();
	}

	int GetChildCount(int parent) const override
	{
		if (!loaded[parent])
		{
			loaded[parent] = true;
			BranchLoaded(parent);
		}
		return static_cast<int>(children[parent].size());
	}

	int GetChildRow(int parent, int index) const override
	{
		return children[parent][index];
	}

	std::uint64_t GetRowId(int row) const override
	{
		return static_cast<std::uint64_t>(row);
	}

	void GetValue(int row, int field, TDataGridValue& value) const override
	{
		const auto& body = *bodies[row];
		switch (field)
		{
			case 0:
				value.Text = body.Name;
				break;
			case 1:
				value.Text = Kinds[body.Depth];
				break;
			case 2:
				if (!body.Spectral.empty())
					value.Text = body.Spectral;
				break;
			case 3:
				if (body.Distance)
					value.Float = *body.Distance;
				break;
			case 4:
				if (body.Magnitude)
					value.Float = *body.Magnitude;
				break;
			case 5:
				if (body.Period)
					value.Float = *body.Period;
				break;
			case 6:
				if (body.Discovered)
					value.Integer = *body.Discovered;
				break;
			case NotesField:
				if (!notes[row].empty())
					value.Text = notes[row];
				break;
			case PictureField:
				value.Integer = body.Depth;
				break;
			case ColorField:
				if (!body.Spectral.empty())
					value.Integer = static_cast<int>(StarColor(body.Spectral[0]));
				break;
		}
	}

	std::wstring_view Name(int row) const
	{
		return bodies[row]->Name;
	}

	bool IsConstellation(int row) const
	{
		return bodies[row]->Depth == 0;
	}

	// Planets are the only branches whose children are moon candidates.
	bool HoldsMoons(int row) const
	{
		return bodies[row]->Depth == 2;
	}

	// For example "Orion: 4 stars loaded".
	std::wstring DescribeBranch(int row) const
	{
		static constexpr std::array<std::wstring_view, 4> plurals{ L"", L"stars", L"planets", L"moon candidates" };
		const auto& body = *bodies[row];
		const auto count = children[row].size();
		const int childDepth = body.Depth + 1;
		return std::format(L"{}: {} {} loaded", body.Name, count, count == 1 ? Kinds[childDepth] : plurals[childDepth]);
	}

	int LoadedCount() const
	{
		return static_cast<int>(std::ranges::count(loaded, true));
	}

	int BranchCount() const
	{
		return static_cast<int>(std::ranges::count_if(children,
			[](const std::vector<int>& list)
			{
				return !list.empty();
			}));
	}

private:
	std::array<const StarCatalog::TBody*, BodyCount> bodies{};
	std::array<std::wstring_view, BodyCount> notes;
	std::array<std::vector<int>, BodyCount> children;
	mutable std::array<bool, BodyCount> loaded{};

	// The spectral class runs from hot blue O stars to cool red M stars.
	static COLORREF StarColor(wchar_t spectralClass)
	{
		switch (spectralClass)
		{
			case L'O':
			case L'B':
				return RGB(120, 150, 255);
			case L'A':
				return RGB(205, 218, 255);
			case L'F':
				return RGB(250, 244, 210);
			case L'G':
				return RGB(255, 222, 110);
			case L'K':
				return RGB(255, 165, 75);
			default:
				return RGB(235, 95, 55);
		}
	}
};

class TDataGridTreePage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_DataGridTree::Fields FormFields;

	void ConfigureExample() override
	{
		LoadCatalog();
		// The page opens with Orion's stars showing, which loads that one branch.
		auto& grid = Demo<TDataGrid>("Sky");
		for (int row = 0; row < grid.RowCount; ++row)
		{
			if (grid.GetDisplayText({ NameColumn, row }) == L"Orion")
				grid.SetExpanded(row, true);
		}
	}

	void Handle_OptionClick(TComponent& sender)
	{
		Log(sender, L"OnClick", OptionChecked() ? L"Planets stay closed, moon candidates hidden" : L"Planets open to their moon candidates");
	}

	// OnExpanding runs before a branch loads, so a refused planet never reads its moons. Expand all also asks for
	// branches that are not shown yet, with Row -1, so the handler names the body by its source row.
	void Handle_SkyExpanding(TComponent& sender, TDataGridTreeChange& change)
	{
		if (!OptionChecked() || !catalog->HoldsMoons(change.SourceRow))
			return;
		change.Allow = false;
		Log(sender, L"OnExpanding", std::format(L"{} kept closed, moon candidates are hidden", catalog->Name(change.SourceRow)));
	}

	// OnExpanded and OnCollapsed arrive after the rows are shown or removed, so RowCount already counts them.
	void Handle_SkyExpanded(TComponent& sender, const TDataGridTreeRow& node)
	{
		Log(sender, L"OnExpanded", std::format(L"Opened {}, {} rows shown", catalog->Name(node.SourceRow), Demo<TDataGrid>("Sky").RowCount));
	}

	void Handle_SkyCollapsed(TComponent& sender, const TDataGridTreeRow& node)
	{
		Log(sender, L"OnCollapsed", std::format(L"Closed {}, {} rows shown", catalog->Name(node.SourceRow), Demo<TDataGrid>("Sky").RowCount));
	}

	// TreeLines draws dotted lines from each body to its children.
	void Handle_TreeLinesClick(TComponent& sender)
	{
		const bool lines = static_cast<TCheckBox&>(sender).Checked;
		Demo<TDataGrid>("Sky").TreeLines = lines;
		Log(sender, L"OnClick", lines ? L"Tree lines on" : L"Tree lines off");
	}

	// ImageField names the source field with the picture index. The grid draws that picture before the name, and -1
	// leaves the text alone.
	void Handle_NamePicturesClick(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("Sky");
		const bool pictures = static_cast<TCheckBox&>(sender).Checked;
		const TDataGridColumns columns = grid.Columns;
		std::vector<TDataGridColumn> updated(columns.GetValues().begin(), columns.GetValues().end());
		updated[NameColumn].ImageField = pictures ? TStarCatalog::PictureField : -1;
		grid.Columns = TDataGridColumns(updated);
		Log(sender, L"OnClick", pictures ? L"Names with pictures" : L"Names without pictures");
	}

	// TreeColumn is the visible column that shows the indentation and the expand glyphs.
	void Handle_TreeColumnClick(TComponent& sender)
	{
		const bool inKind = static_cast<TCheckBox&>(sender).Checked;
		Demo<TDataGrid>("Sky").TreeColumn = inKind ? KindColumn : NameColumn;
		Log(sender, L"OnClick", inKind ? L"Tree drawn in the Kind column" : L"Tree drawn in the Name column");
	}

	// Expanding everything loads every branch that has not loaded yet.
	void Handle_ExpandAllClick(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("Sky");
		grid.ExpandAll();
		Log(sender, L"OnClick", std::format(L"Expanded all: {} rows shown", grid.RowCount));
	}

	void Handle_CollapseAllClick(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("Sky");
		grid.CollapseAll();
		Log(sender, L"OnClick", std::format(L"Collapsed all: {} rows shown", grid.RowCount));
	}

	// A new source forgets which branches were loaded, so each branch loads again when it opens.
	void Handle_ReloadClick(TComponent& sender)
	{
		LoadCatalog();
		Log(sender, L"OnClick", L"Catalog reloaded, no branch loaded");
	}

	// A filter keeps the ancestors of every match and opens the branches on the way, so each planet shows under its star
	// and constellation. Testing the closed branches loads them.
	void Handle_PlanetsOnlyClick(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("Sky");
		TDataGridValue planet;
		planet.Text = TStarCatalog::Kinds[2];
		grid.SetColumnFilter(KindColumn, std::array{ planet });
		Log(sender, L"OnClick", std::format(L"Planets with their stars: {} rows shown", grid.RowCount));
	}

	// Clearing the last filter brings back the branches that were open before it.
	void Handle_ShowAllClick(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("Sky");
		grid.ClearFilters();
		Log(sender, L"OnClick", std::format(L"All bodies: {} rows shown", grid.RowCount));
	}

	// A heading click sorts each list of siblings on its own: the constellations among themselves, the stars within their
	// constellation and the planets around their star.
	void Handle_SkySorted(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("Sky");
		std::wstring order;
		for (const auto& key : grid.GetSortKeys())
		{
			const auto direction = key.Direction == TListSortIndicator::Descending ? L"descending" : L"ascending";
			order += std::format(L"{}{} {}", order.empty() ? L"Sorted by " : L", then ", grid.Columns.Get(key.Column).Caption, direction);
		}
		Log(sender, L"OnSortChange", order.empty() ? L"Catalog order" : order + L" within each level");
	}

	// OnFilterChange follows a filter the user changes in a heading's list.
	void Handle_SkyFiltered(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("Sky");
		std::wstring filtered;
		for (int col = 0; col < grid.ColCount; ++col)
		{
			if (grid.HasColumnFilter(col))
				filtered += (filtered.empty() ? L"Filtered by " : L", ") + std::wstring(grid.Columns.Get(col).Caption);
		}
		Log(sender, L"OnFilterChange", std::format(L"{}: {} rows shown", filtered.empty() ? L"No filters" : filtered, grid.RowCount));
	}

	// The grid measures the wrapped notes at the column width and makes each row as tall as its tallest cell.
	void Handle_WrapNotesClick(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("Sky");
		const bool wrap = static_cast<TCheckBox&>(sender).Checked;
		const TDataGridColumns columns = grid.Columns;
		std::vector<TDataGridColumn> updated(columns.GetValues().begin(), columns.GetValues().end());
		updated[NotesColumn].WordWrap = wrap;
		grid.Columns = TDataGridColumns(updated);
		Log(sender, L"OnClick", wrap ? L"Notes wrap" : L"Notes on one line");
	}

	// OnMeasureRow receives each measured height, in logical pixels, before the row uses it. A changed rule takes effect
	// after RefreshRowHeights.
	void Handle_RoomyClick(TComponent& sender)
	{
		roomyConstellations = static_cast<TCheckBox&>(sender).Checked;
		Demo<TDataGrid>("Sky").RefreshRowHeights();
		Log(sender, L"OnClick", roomyConstellations ? L"Constellation rows get 8 more pixels" : L"Constellation rows as measured");
	}

	void Handle_MeasureBody(TComponent&, TDataGridMeasureRow& row)
	{
		if (roomyConstellations && catalog->IsConstellation(row.SourceRow))
			row.Height += RoomyExtra;
	}

	// With AllowRowResize, dragging a row's lower edge sets an explicit height, and a double-click on the edge returns
	// the row to its automatic height.
	void Handle_DragEdgesClick(TComponent& sender)
	{
		const bool drag = static_cast<TCheckBox&>(sender).Checked;
		Demo<TDataGrid>("Sky").AllowRowResize = drag;
		Log(sender, L"OnClick", drag ? L"Row edges can be dragged" : L"Row edges are fixed");
	}

	// SmoothScroll moves the catalog by pixels, so a tall row with a long note can be read part by part. Without it every
	// wheel notch jumps by whole rows.
	void Handle_SmoothScrollClick(TComponent& sender)
	{
		const bool smooth = static_cast<TCheckBox&>(sender).Checked;
		Demo<TDataGrid>("Sky").SmoothScroll = smooth ? TDataGridScrollMode::Both : TDataGridScrollMode::None;
		Log(sender, L"OnClick", smooth ? L"Smooth scrolling by pixels" : L"Scrolling by whole rows");
	}

	// An explicit height stays with the body through sorting and filtering until it is reset.
	void Handle_TallerClick(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("Sky");
		const int row = grid.GetCurrentCell().Row;
		grid.SetRowHeight(row, grid.GetRowHeight(row) * 2);
		Log(sender, L"OnClick", DescribeHeight(row));
	}

	void Handle_ResetSelectedClick(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("Sky");
		const int row = grid.GetCurrentCell().Row;
		grid.ResetRowHeight(row);
		Log(sender, L"OnClick", DescribeHeight(row));
	}

	void Handle_ResetAllClick(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("Sky");
		for (int row = 0; row < grid.RowCount; ++row)
			grid.ResetRowHeight(row);
		Log(sender, L"OnClick", L"Every row has its automatic height");
	}

protected:
	static constexpr int NameColumn = 0, KindColumn = 1, NotesColumn = 4, DistanceColumn = 5;
	static constexpr int RoomyExtra = 8;
	std::shared_ptr<TStarCatalog> catalog;
	bool roomyConstellations = false;

	// For example "Orion: 58 pixels high".
	std::wstring DescribeHeight(int row)
	{
		auto& grid = Demo<TDataGrid>("Sky");
		return std::format(L"{}: {} pixels high", grid.GetDisplayText({ NameColumn, row }), grid.GetRowHeight(row));
	}

	// Each branch logs once, when it loads, and the label counts the loaded branches.
	void LoadCatalog()
	{
		auto& grid = Demo<TDataGrid>("Sky");
		catalog = std::make_shared<TStarCatalog>();
		catalog->BranchLoaded = [this, &grid](int row)
		{
			Log(grid, L"GetChildCount", catalog->DescribeBranch(row));
			ShowLoaded();
		};
		grid.SetSource(catalog);
		ShowLoaded();
	}

	void ShowLoaded()
	{
		const int count = catalog->LoadedCount();
		Demo<TLabel>("Loaded").Caption =
			count == 0 ? L"No branch loaded yet" : std::format(L"{} of {} branches loaded", count, catalog->BranchCount());
	}
};
