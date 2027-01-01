// An employee profile in a property grid that holds its own rows. SetRows hands the grid a complete list of
// TPropertyGridRow values: each row names a category, an editor kind and a presentation, and rows with a Parent become
// members of an expandable row. The grid keeps the rows with every accepted value: the page reads them with FindRow, and
// changes one row by taking it from GetRows and handing it back to UpdateRow. Toggle buttons change bits of the row's
// value, while buttons with a zero Bit raise OnButtonClick for the page to handle. A Path row adds a browse button to a
// text row, and a dialog row with a date opens the date editor. The grid's Images list supplies the pictures: ImageIndex
// on a row, and CategoryImageIndex on a top-level row for its category heading.
class TPropertyGridPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_PropertyGrid::Fields FormFields;

	void ConfigureExample() override
	{
		Demo<TPropertyGrid>("Inspector").SetRows(ProfileRows());
		ShowBadge();
	}

	void Handle_OptionClick(TComponent& sender)
	{
		const bool alphabetical = OptionChecked();
		Control<TCheckBox>("Views.Example.Options.Categories").Enabled = !alphabetical;
		ApplySort();
		Log(sender, L"OnClick", alphabetical ? L"Rows sorted by name" : L"Rows in their categories");
	}

	// Without categories the rows keep the order in which the page supplied them.
	void Handle_CategoriesClick(TComponent& sender)
	{
		ApplySort();
		Log(sender, L"OnClick", CategoriesShown() ? L"Categories shown" : L"Rows in their given order");
	}

	// A read-only row shows its value but refuses edits, check box clicks, slider moves and toggle buttons. The employee ID
	// stays read-only either way.
	void Handle_LockedClick(TComponent& sender)
	{
		const bool locked = static_cast<TCheckBox&>(sender).Checked;
		ChangeRows(
			[locked](TPropertyGridRow& row)
			{
				row.ReadOnly = locked || row.Key == "employee";
				return true;
			});
		Log(sender, L"OnClick", locked ? L"Profile read-only" : L"Profile editable");
	}

	// The grid has stored the new value in its row when OnAccepted runs.
	void Handle_Accepted(TComponent& sender)
	{
		const auto& row = *Demo<TPropertyGrid>("Inspector").GetSelectedRow();
		Log(sender, L"OnAccepted", std::format(L"{} = {}", row.Name, Display(row)));
		ShowBadge();
	}

	// Buttons with a zero Bit are commands. The click names the row and the button's position in it: Print, then Reset style.
	void Handle_ButtonClicked(TComponent& sender, const TPropertyGridButtonClick& click)
	{
		if (click.Index == 0)
			Log(sender, L"OnButtonClick", L"Badge for " + Value("name") + L" sent to the printer");
		else
		{
			ChangeRows(ResetStyle);
			Log(sender, L"OnButtonClick", L"Badge style reset");
			ShowBadge();
		}
	}

	// A name filter shows rows whose names contain every word. A word after ! excludes names, and commas separate
	// alternatives, so "name !badge, floor" finds the name rows except the badge ones, plus the floor. Members that match
	// keep their parent row visible.
	void Handle_FilterChanged(TComponent& sender)
	{
		const auto query = static_cast<TSearchBox&>(sender).GetText();
		if (!Demo<TPropertyGrid>("Inspector").SetPropertyNameFilter(query))
			Log(sender, L"OnChange", L"Correct the open edit before filtering");
		else if (query.empty())
			Log(sender, L"OnChange", L"Every row shown");
		else
			Log(sender, L"OnChange", std::format(L"Rows matching \u201c{}\u201d", query));
	}

protected:
	struct TBadgeColor
	{
		std::wstring_view Name;
		TRgbColor Color;
	};

	static constexpr std::array<TBadgeColor, 5> BadgeColors{ { { L"Teal", { 0x00, 0x80, 0x80 } }, { L"Navy", { 0x1F, 0x3A, 0x68 } },
		{ L"Plum", { 0x6B, 0x3A, 0x6E } }, { L"Amber", { 0xE8, 0xB0, 0x30 } }, { L"Sky", { 0x8E, 0xC5, 0xE8 } } } };

	// The pictures in the page's RowIcons list. The first five belong to the categories, in the order of Categories.
	enum TProfileImage
	{
		MailImage = 5,
		PhoneImage,
		LockedImage,
		AddressImage,
		BadgeImage,
		HoursImage,
		AwayImage,
		SignatureImage
	};

	static constexpr std::array<std::wstring_view, 5> Categories{ L"Contact", L"Office", L"Appearance", L"Schedule", L"Files" };
	static constexpr std::array<std::wstring_view, 7> Days{ L"Mo", L"Tu", L"We", L"Th", L"Fr", L"Sa", L"Su" };
	static constexpr std::array<std::wstring_view, 3> NameStyles{ L"Bold", L"Italic", L"Underline" };
	// The name style buttons show font style icons. Their captions name them in the log and to screen readers.
	static constexpr std::array<TPropertyGridButtonGlyph, 3> NameStyleGlyphs{ TPropertyGridButtonGlyph::Bold, TPropertyGridButtonGlyph::Italic,
		TPropertyGridButtonGlyph::Underline };
	static constexpr std::array<std::wstring_view, 2> BadgeCommands{ L"Print", L"Reset style" };
	static constexpr std::wstring_view DefaultHomeFolder = L"C:\\Users\\mnovak\\Documents";

	static TPropertyGridRow& Add(
		std::vector<TPropertyGridRow>& rows, std::wstring_view category, std::string key, std::wstring_view name, std::wstring_view value)
	{
		auto& row = rows.emplace_back();
		row.Category = category;
		if (!category.empty())
			row.CategoryImageIndex = static_cast<int>(std::ranges::find(Categories, category) - Categories.begin());
		row.Key = std::move(key);
		row.Name = name;
		row.Value = value;
		return row;
	}

	static TPropertyGridRow& AddMember(
		std::vector<TPropertyGridRow>& rows, std::string parent, std::string key, std::wstring_view name, std::wstring_view value)
	{
		auto& row = Add(rows, L"", std::move(key), name, value);
		row.Parent = std::move(parent);
		return row;
	}

	static void MakeChoice(TPropertyGridRow& row, std::initializer_list<std::wstring_view> labels)
	{
		row.Editor = TPropertyEditorKind::Choice;
		row.ChoiceToken = row.Value;
		for (const auto label : labels)
			row.Choices.emplace_back(label, label);
	}

	static void MakeSlider(TPropertyGridRow& row, int min, int max)
	{
		row.Presentation = TPropertyGridPresentation::Slider;
		row.Min = min;
		row.Max = max;
	}

	static void MakeButtons(TPropertyGridRow& row, std::span<const std::wstring_view> captions, bool toggles)
	{
		row.Presentation = TPropertyGridPresentation::Buttons;
		std::int64_t bit = 1;
		for (const auto caption : captions)
		{
			row.Buttons.push_back(TPropertyGridButton{ std::wstring(caption), std::nullopt, toggles ? bit : 0, L"" });
			bit <<= 1;
		}
	}

	static void MakeBadgeColor(TPropertyGridRow& row, const TBadgeColor& color)
	{
		row.Value = color.Name;
		row.ChoiceToken = color.Name;
		row.PreviewColor = color.Color;
	}

	static bool ResetStyle(TPropertyGridRow& row)
	{
		if (row.Key == "style")
			row.Value = L"1";
		else if (row.Key == "size")
			row.Value = L"14";
		else if (row.Key == "color")
			MakeBadgeColor(row, BadgeColors[0]);
		else
			return false;
		return true;
	}

	static std::vector<TPropertyGridRow> ProfileRows()
	{
		std::vector<TPropertyGridRow> rows;
		Add(rows, L"Contact", "name", L"Name", L"Mira Novak").CueText = L"First and last name";
		auto& employee = Add(rows, L"Contact", "employee", L"Employee ID", L"E-20417");
		employee.ReadOnly = true;
		employee.ImageIndex = LockedImage;
		auto& mail = Add(rows, L"Contact", "mail", L"E-mail", L"");
		mail.CueText = L"name@example.org";
		mail.ImageIndex = MailImage;
		Add(rows, L"Contact", "phone", L"Phone", L"+49 30 555 0142").ImageIndex = PhoneImage;
		MakeChoice(Add(rows, L"Contact", "team", L"Team", L"Design"), { L"Design", L"Engineering", L"Support", L"Sales" });

		MakeChoice(Add(rows, L"Office", "building", L"Building", L"North wing"), { L"North wing", L"South wing", L"Harbor annex" });
		MakeSlider(Add(rows, L"Office", "floor", L"Floor", L"4"), 0, 12);
		Add(rows, L"Office", "remote", L"Works remotely", L"false").Presentation = TPropertyGridPresentation::CheckBox;
		auto& address = Add(rows, L"Office", "address", L"Address", L"");
		address.Editor = TPropertyEditorKind::Parent;
		address.Expanded = false;
		address.ImageIndex = AddressImage;
		AddMember(rows, "address", "street", L"Street", L"Quay Street 12");
		AddMember(rows, "address", "postcode", L"Postcode", L"10115");
		AddMember(rows, "address", "city", L"City", L"Berlin");

		auto& color = Add(rows, L"Appearance", "color", L"Badge color", L"");
		MakeChoice(color, {});
		color.Preview = TPropertyPreview::Color;
		for (const auto& badgeColor : BadgeColors)
		{
			color.Choices.emplace_back(badgeColor.Name, badgeColor.Name);
			color.ChoicePreviews.push_back(TPropertyChoicePreview{ badgeColor.Color });
		}
		MakeBadgeColor(color, BadgeColors[0]);
		auto& style = Add(rows, L"Appearance", "style", L"Name style", L"1");
		MakeButtons(style, NameStyles, true);
		for (std::size_t button = 0; button < NameStyleGlyphs.size(); ++button)
			style.Buttons[button].Glyph = NameStyleGlyphs[button];
		MakeSlider(Add(rows, L"Appearance", "size", L"Name size", L"14"), 10, 18);
		auto& badge = Add(rows, L"Appearance", "badge", L"Badge", L"");
		MakeButtons(badge, BadgeCommands, false);
		badge.ImageIndex = BadgeImage;

		// The date editor accepts start dates from the company's founding to the end of next year.
		auto& start = Add(rows, L"Schedule", "start", L"Start date", L"2024-04-02");
		start.Editor = TPropertyEditorKind::Dialog;
		start.DialogValue = TCivilPropertyValue{ TCivilDate{ 2024, 4, 2 } };
		start.CivilLimits = TCivilEditorLimits{ TCivilEditorRole::Date, { 2008, 1, 1 }, { 2027, 12, 31 } };
		MakeButtons(Add(rows, L"Schedule", "days", L"Working days", L"31"), Days, true);
		auto& hours = Add(rows, L"Schedule", "hours", L"Core hours", L"");
		hours.Editor = TPropertyEditorKind::Parent;
		hours.ImageIndex = HoursImage;
		MakeSlider(AddMember(rows, "hours", "from", L"From", L"9"), 6, 12);
		MakeSlider(AddMember(rows, "hours", "until", L"Until", L"17"), 13, 20);
		auto& away = Add(rows, L"Schedule", "away", L"Out of office", L"false");
		away.Presentation = TPropertyGridPresentation::CheckBox;
		away.ImageIndex = AwayImage;

		Add(rows, L"Files", "home", L"Home folder", DefaultHomeFolder).Path = TPropertyGridPath::Folder;
		auto& signature = Add(rows, L"Files", "signature", L"Signature", L"2 items");
		signature.Editor = TPropertyEditorKind::Dialog;
		signature.ImageIndex = SignatureImage;
		signature.DialogValue = TStringList(std::array<std::wstring_view, 2>{ L"Mira Novak", L"Design team, North wing" });
		return rows;
	}

	// Hands every row the change reports as changed back to the grid. UpdateRow finds the row by its key and keeps the sort,
	// the filter, the selection and the other rows.
	void ChangeRows(const std::function<bool(TPropertyGridRow&)>& change)
	{
		auto& inspector = Demo<TPropertyGrid>("Inspector");
		for (auto& row : inspector.GetRows())
			if (change(row))
				inspector.UpdateRow(std::move(row));
	}

	bool CategoriesShown()
	{
		return Control<TCheckBox>("Views.Example.Options.Categories").Checked;
	}

	void ApplySort()
	{
		const auto sort = OptionChecked() ? TPropertySort::Alphabetical : CategoriesShown() ? TPropertySort::Categorized : TPropertySort::Unsorted;
		Demo<TPropertyGrid>("Inspector").SetPropertySort(sort);
	}

	std::wstring Value(std::string_view key)
	{
		return Demo<TPropertyGrid>("Inspector").FindRow(key)->Value;
	}

	bool Flag(std::string_view key)
	{
		return Value(key) == L"true";
	}

	std::int64_t Bits(std::string_view key)
	{
		return std::stoll(Value(key));
	}

	// Toggle rows list the captions of their set bits, for example "Bold, Underline".
	static std::wstring Display(const TPropertyGridRow& row)
	{
		if (row.Presentation != TPropertyGridPresentation::Buttons)
			return row.Value.empty() ? L"(empty)" : row.Value;
		std::wstring text;
		const auto bits = std::stoll(row.Value);
		for (const auto& button : row.Buttons)
			if (bits & button.Bit)
				text += (text.empty() ? L"" : L", ") + button.Caption;
		return text.empty() ? L"none" : text;
	}

	void ShowBadge()
	{
		const auto style = Bits("style");
		const auto days = Bits("days");
		std::wstring dayList;
		for (std::size_t day = 0; day < Days.size(); ++day)
			if (days & (std::int64_t{ 1 } << day))
				dayList += (dayList.empty() ? L"" : L" ") + std::wstring(Days[day]);
		const auto color = std::ranges::find(BadgeColors, Value("color"), &TBadgeColor::Name)->Color;
		const bool lightBadge = color.Red * 299 + color.Green * 587 + color.Blue * 114 > 150'000;
		const TColorValue text = lightBadge ? TRgbColor{ 0x20, 0x20, 0x20 } : TRgbColor{ 0xFF, 0xFF, 0xFF };

		auto& name = Demo<TLabel>("Badge.BadgeName");
		name.Caption = Value("name").empty() ? L"No name yet" : Value("name");
		name.Font = TExplicitFont{ L"Segoe UI", std::stoi(Value("size")) * 64, style & 1 ? 700 : 400, (style & 2) != 0, (style & 4) != 0 };
		Demo<TLabel>("Badge.BadgeOffice").Caption = std::format(L"{}, {}, floor {}", Value("team"), Value("building"), Value("floor"));
		Demo<TLabel>("Badge.BadgeHours").Caption =
			std::format(L"{}, {}:00 to {}:00", dayList.empty() ? L"No working days" : dayList, Value("from"), Value("until"));
		Demo<TLabel>("Badge.BadgeStatus").Caption = Flag("away") ? L"Out of office" : Flag("remote") ? L"Works remotely" : L"In the office";
		Demo<TPanel>("Badge").BackgroundColor = color;
		for (const auto* label : { "Badge.BadgeName", "Badge.BadgeOffice", "Badge.BadgeHours", "Badge.BadgeStatus" })
			Demo<TLabel>(label).TextColor = text;
	}
};
