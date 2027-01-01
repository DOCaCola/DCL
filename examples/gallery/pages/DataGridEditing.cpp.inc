// The registrations of a four-day conference. The source is also the grid's writer, so accepted edits land in the
// registrations themselves, and the blank last row registers a walk-in on its first accepted name. Paid, Discount and
// Experience take direct input in their check box, slider and star cells. The fee follows the ticket and the discount.
class TRegistrations final
	: public TDataGridSource
	, public TDataGridWriter
{
public:
	static constexpr int NameField = 1, TicketField = 2, ArrivalField = 3, NightsField = 4, WorkshopsField = 5, NotesField = 6, SponsorField = 7,
						 DiscountField = 8, PaidField = 9, FeeField = 10, ExperienceField = 11, ContactField = 12;
	static constexpr int EntryCount = 30;
	static constexpr std::array<std::wstring_view, 4> Tickets{ L"Full pass", L"Day pass", L"Student", L"Speaker" };
	// While set, CanEdit refuses every change to a speaker's row.
	bool LockSpeakers = false;

	// The stored entries have no payment, discount or experience, so those follow a simple pattern. Speakers pay nothing.
	TRegistrations()
	{
		for (int row = 0; row < EntryCount; ++row)
		{
			const auto& entry = Entries[row];
			const bool speaker = entry.Ticket == Tickets[3];
			people.push_back({ std::wstring(entry.Name), std::wstring(entry.Ticket), TCivilDate(2027, 3, entry.ArrivalDay), entry.Nights,
				std::wstring(entry.Workshops), std::wstring(entry.Notes), std::wstring(entry.Sponsor), speaker ? 0 : row * 7 % 5 * 5,
				speaker || row % 3 != 0, 1 + row * 3 % 5 });
		}
	}

	int GetRowCount() const override
	{
		return static_cast<int>(people.size());
	}

	std::uint64_t GetRowId(int row) const override
	{
		return static_cast<std::uint64_t>(row);
	}

	TDataGridWriter* GetWriter() noexcept override
	{
		return this;
	}

	// The blank row offers the identity of the next registration.
	std::optional<std::uint64_t> GetNewRowId() const override
	{
		return people.size();
	}

	void GetValue(int row, int field, TDataGridValue& value) const override
	{
		const auto& person = people[row];
		// Text fields without an entry stay empty, so their cells are blank.
		const auto text = [&value](const std::wstring& entry)
		{
			if (!entry.empty())
				value.Text = entry;
		};
		switch (field)
		{
			case 0:
				value.Integer = 1001 + row;
				break;
			case NameField:
				value.Text = person.Name;
				break;
			case TicketField:
				value.Text = person.Ticket;
				break;
			case ArrivalField:
				value.Date = person.Arrival;
				break;
			case NightsField:
				value.Integer = person.Nights;
				break;
			case WorkshopsField:
				text(person.Workshops);
				break;
			case NotesField:
				text(person.Notes);
				break;
			case SponsorField:
				text(person.Sponsor);
				break;
			case DiscountField:
				value.Integer = person.Discount;
				break;
			case PaidField:
				value.Integer = person.Paid ? 1 : 0;
				break;
			case FeeField:
				value.Currency = Fee(row);
				break;
			case ExperienceField:
				value.Integer = person.Experience;
				break;
			case ContactField:
				value.Text = L"E-mail";
				break;
		}
	}

	// A new registration starts with its name, so the other cells of the blank row are read-only.
	bool CanEdit(int row, int field) const override
	{
		if (row == GetRowCount())
			return field == NameField;
		return !LockSpeakers || people[row].Ticket != Tickets[3];
	}

	// Receives each validated change. Returning false keeps the editor open, which the writer does for an empty name.
	// The first name typed into the blank row appends a walk-in with a day pass.
	bool SetValue(int row, int field, const TDataGridValue& value) override
	{
		const std::wstring text = value.IsEmpty() || value.GetKind() != TDataGridColumnKind::Text ? L"" : std::wstring(value.Text);
		if (field == NameField && text.empty())
			return false;
		if (row == GetRowCount())
		{
			people.push_back({ text, std::wstring(Tickets[1]), TCivilDate(2027, 3, 9), 0 });
			added = true;
			return true;
		}
		auto& person = people[row];
		switch (field)
		{
			case NameField:
				person.Name = text;
				break;
			case TicketField:
				person.Ticket = text;
				break;
			case ArrivalField:
				person.Arrival = value.Date;
				break;
			case NightsField:
				person.Nights = static_cast<int>(value.Integer);
				break;
			case WorkshopsField:
				person.Workshops = text;
				break;
			case NotesField:
				person.Notes = text;
				break;
			case SponsorField:
				person.Sponsor = text;
				break;
			case DiscountField:
				person.Discount = static_cast<int>(value.Integer);
				break;
			case PaidField:
				person.Paid = value.Integer != 0;
				break;
			case ExperienceField:
				person.Experience = static_cast<int>(value.Integer);
				break;
		}
		return true;
	}

	// The ticket price less the discount, for example €586.50 for a full pass at 15% off.
	TDecimal Fee(int row) const
	{
		const auto& person = people[row];
		const auto ticket = std::ranges::find(Tickets, person.Ticket) - Tickets.begin();
		return TDecimal(PriceCents[ticket] * (100 - person.Discount) / 100, 2);
	}

	std::wstring_view Name(int row) const
	{
		return people[row].Name;
	}

	std::wstring_view Ticket(int row) const
	{
		return people[row].Ticket;
	}

	bool Paid(int row) const
	{
		return people[row].Paid;
	}

	int Discount(int row) const
	{
		return people[row].Discount;
	}

	int Experience(int row) const
	{
		return people[row].Experience;
	}

	int Nights(int row) const
	{
		return people[row].Nights;
	}

	// Reports once whether the last accepted value appended a registration.
	bool TakeAdded()
	{
		return std::exchange(added, false);
	}

private:
	struct TPerson
	{
		std::wstring Name, Ticket;
		TCivilDate Arrival;
		int Nights;
		std::wstring Workshops, Notes, Sponsor;
		int Discount = 0;
		bool Paid = false;
		int Experience = 0;
	};

	struct TEntry
	{
		std::wstring_view Name, Ticket;
		int ArrivalDay, Nights;
		std::wstring_view Workshops, Notes, Sponsor;
	};

	// In the order of Tickets.
	static constexpr std::array<std::int64_t, 4> PriceCents{ 69000, 24000, 19000, 0 };

	std::vector<TPerson> people;
	bool added = false;

	static constexpr std::array<TEntry, 30> Entries{ {
		{ L"Mira Novak", L"Speaker", 7, 4, L"Accessible UI", L"Talk on Thursday morning.\r\nNeeds a lapel microphone.", L"Harbor Labs" },
		{ L"Jonas Weber", L"Full pass", 8, 3, L"Async C++, Testing desktop apps", L"", L"" },
		{ L"Aiko Sato", L"Full pass", 7, 4, L"GPU drawing", L"Vegetarian", L"Lumen Graphics" },
		{ L"Carlos Moreno", L"Day pass", 9, 0, L"", L"Thursday only", L"" },
		{ L"Freya Jensen", L"Student", 8, 3, L"Async C++", L"", L"" },
		{ L"Okoye Adebayo", L"Speaker", 7, 5, L"Testing desktop apps", L"Workshop host on Tuesday.", L"Bitwise Tools" },
		{ L"Lea Fischer", L"Full pass", 8, 3, L"Accessible UI, GPU drawing", L"", L"Quill Publishing" },
		{ L"Tomás Kowalczyk", L"Full pass", 8, 3, L"", L"Arrives by night train", L"" },
		{ L"Hanna Lindner", L"Day pass", 10, 1, L"GPU drawing", L"", L"" },
		{ L"David Brennan", L"Full pass", 7, 4, L"Async C++, Accessible UI", L"Gluten-free meals", L"Orbit Hosting" },
		{ L"Sofia Rossi", L"Student", 8, 3, L"Testing desktop apps", L"", L"" },
		{ L"Elias Haas", L"Full pass", 8, 3, L"Async C++", L"", L"Harbor Labs" },
		{ L"Chiara Dubois", L"Speaker", 8, 3, L"GPU drawing", L"Closing keynote.\r\nBrings her own laptop adapter.", L"" },
		{ L"Kai Petrov", L"Full pass", 7, 4, L"", L"", L"Bitwise Tools" },
		{ L"Ines Larsen", L"Day pass", 8, 0, L"Accessible UI", L"Wednesday only", L"" },
		{ L"Noah Keller", L"Full pass", 8, 3, L"Async C++, GPU drawing, Testing desktop apps", L"", L"" },
		{ L"Dana Okafor", L"Full pass", 7, 4, L"Accessible UI", L"Wheelchair access to the workshop rooms", L"Lumen Graphics" },
		{ L"Arne Berg", L"Student", 8, 3, L"", L"", L"" },
		{ L"Julia Moreau", L"Full pass", 8, 2, L"Testing desktop apps", L"Leaves Thursday evening", L"Quill Publishing" },
		{ L"Marek Svoboda", L"Full pass", 8, 3, L"Async C++", L"", L"" },
		{ L"Emma Nakamura", L"Speaker", 9, 2, L"", L"Panel on Thursday afternoon.", L"Orbit Hosting" },
		{ L"Felix Brandt", L"Day pass", 10, 0, L"", L"", L"" },
		{ L"Birgit Holm", L"Full pass", 7, 4, L"GPU drawing, Testing desktop apps", L"", L"Harbor Labs" },
		{ L"Lukas Varga", L"Student", 8, 3, L"Async C++", L"Shares a room with Arne Berg", L"" },
		{ L"Anna Lindqvist", L"Full pass", 8, 3, L"Accessible UI", L"", L"" },
		{ L"Ben Adeyemi", L"Full pass", 7, 4, L"Async C++, Accessible UI", L"", L"Bitwise Tools" },
		{ L"Hugo Laurent", L"Day pass", 9, 1, L"Testing desktop apps", L"", L"" },
		{ L"Zoë Martens", L"Full pass", 8, 3, L"", L"Vegan", L"" },
		{ L"Ravi Iyer", L"Speaker", 7, 4, L"Async C++", L"Talk on Wednesday.\r\nArrives a day early for rehearsal.", L"Lumen Graphics" },
		{ L"Selma Öztürk", L"Full pass", 8, 3, L"GPU drawing", L"", L"" },
	} };
};

// The sponsors the Sponsor column looks up. The key is the company name, which is also what the cell stores.
class TSponsors final : public TLookupSource
{
public:
	TListColumnCollection GetColumns() const override
	{
		return TListColumnCollection(
			std::array{ TListViewColumn{ L"Company", 130 }, TListViewColumn{ L"Level", 60 }, TListViewColumn{ L"Booth", 50 } });
	}

	int GetRowCount() const override
	{
		return static_cast<int>(Sponsors.size());
	}

	std::wstring GetKey(int row) const override
	{
		return std::wstring(Sponsors[row][0]);
	}

	std::wstring GetText(int row, int column) const override
	{
		return std::wstring(Sponsors[row][column]);
	}

private:
	static constexpr std::array<std::array<std::wstring_view, 3>, 5> Sponsors{ { { L"Harbor Labs", L"Gold", L"A1" },
		{ L"Bitwise Tools", L"Silver", L"B4" }, { L"Lumen Graphics", L"Silver", L"B6" }, { L"Quill Publishing", L"Bronze", L"C2" },
		{ L"Orbit Hosting", L"Bronze", L"C3" } } };
};

class TDataGridEditingPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_DataGridEditing::Fields FormFields;

	void ConfigureExample() override
	{
		LoadRegistrations();
	}

	// The writer's CanEdit refuses a locked row, so neither an editor nor a click in its check box, slider or stars
	// changes it.
	void Handle_OptionClick(TComponent& sender)
	{
		registrations->LockSpeakers = OptionChecked();
		Log(sender, L"OnClick", OptionChecked() ? L"Speaker rows locked" : L"Speaker rows editable");
	}

	void Handle_ResetClick(TComponent& sender)
	{
		LoadRegistrations();
		Log(sender, L"OnClick", Totals(L"Registrations reset"));
	}

	// The indicator strip marks the current registration with an arrow and the blank row with a plus. A click on it
	// selects the row.
	void Handle_IndicatorClick(TComponent& sender)
	{
		const bool shown = static_cast<TCheckBox&>(sender).Checked;
		Demo<TDataGrid>("Attendees").ShowIndicator = shown;
		Log(sender, L"OnClick", shown ? L"Row indicator shown" : L"Row indicator hidden");
	}

	// The two line options choose the directions of the separators, and AlternatingRows shades every second row.
	void Handle_LinesClick(TComponent& sender)
	{
		auto& grid = Demo<TDataGrid>("Attendees");
		const bool horizontal = Control<TCheckBox>("Views.Example.Options.HorizontalLines").Checked;
		const bool vertical = Control<TCheckBox>("Views.Example.Options.VerticalLines").Checked;
		grid.HorizontalLines = horizontal;
		grid.VerticalLines = vertical;
		const auto lines = horizontal && vertical ? L"Horizontal and vertical lines"
			: horizontal                          ? L"Horizontal lines only"
			: vertical                            ? L"Vertical lines only"
												  : L"No lines";
		Log(sender, L"OnClick", lines);
	}

	void Handle_StripesClick(TComponent& sender)
	{
		const bool stripes = static_cast<TCheckBox&>(sender).Checked;
		Demo<TDataGrid>("Attendees").AlternatingRows = stripes;
		Log(sender, L"OnClick", stripes ? L"Alternating rows on" : L"Alternating rows off");
	}

	void Handle_AllowAddClick(TComponent& sender)
	{
		const bool allow = static_cast<TCheckBox&>(sender).Checked;
		Demo<TDataGrid>("Attendees").AllowUserToAddRows = allow;
		Log(sender, L"OnClick", allow ? L"The last row registers a walk-in" : L"No walk-ins");
	}

	// The footer kind belongs to the column, so the page replaces the Fee column record with another footer.
	void Handle_FeeFooterClick(TComponent& sender)
	{
		const auto chosen = [this](const char* name)
		{
			return Control<TRadioButton>(std::string("Views.Example.Options.") + name).Checked;
		};
		const auto footer = chosen("FeeAverage") ? TDataGridFooter::Average : chosen("FeeLargest") ? TDataGridFooter::Maximum : TDataGridFooter::Sum;
		auto& grid = Demo<TDataGrid>("Attendees");
		const TDataGridColumns columns = grid.Columns;
		std::vector<TDataGridColumn> updated(columns.GetValues().begin(), columns.GetValues().end());
		updated[FeeColumn].Footer = footer;
		grid.Columns = TDataGridColumns(updated);
		const auto meaning = footer == TDataGridFooter::Average ? L"average fee"
			: footer == TDataGridFooter::Maximum                ? L"largest fee"
																: L"total fees";
		Log(sender, L"OnClick", std::format(L"Fee footer shows the {}, {}", meaning, grid.GetFooterText(FeeColumn)));
	}

	// The totals cover only the registrations the filter keeps.
	void Handle_UnpaidOnlyClick(TComponent& sender)
	{
		TDataGridValue unpaid;
		unpaid.Integer = 0;
		Demo<TDataGrid>("Attendees").SetColumnFilter(PaidColumn, std::array{ unpaid });
		Log(sender, L"OnClick", Totals(L"Unpaid"));
	}

	void Handle_ShowAllClick(TComponent& sender)
	{
		Demo<TDataGrid>("Attendees").ClearFilters();
		Log(sender, L"OnClick", Totals(L"All registrations"));
	}

	// OnFilterChange follows a filter the user changes in a heading's list.
	void Handle_FilterChanged(TComponent& sender)
	{
		Log(sender, L"OnFilterChange", Totals(L"Filter changed"));
	}

	// OnBeginEdit runs before the editor opens. It refuses to change the ticket of a paid registration, and it sets up the
	// reused editor for this column: the ticket choices, the arrival date with its year, the workshop list and the
	// sponsor lookup. Check boxes, sliders and stars take direct input and open no editor.
	void Handle_EditStarting(TComponent& sender, TDataGridBeginEdit& edit)
	{
		if (edit.Field == TRegistrations::TicketField && registrations->Paid(edit.SourceRow))
		{
			edit.Allow = false;
			Log(sender, L"OnBeginEdit",
				std::format(L"{} has paid, the ticket stays {}", Attendee(edit.Cell.Row), registrations->Ticket(edit.SourceRow)));
			return;
		}
		switch (edit.Field)
		{
			case TRegistrations::TicketField:
			{
				auto& tickets = static_cast<TComboBox&>(edit.Editor);
				tickets.SetStyle(TComboBoxStyle::DropDownList);
				tickets.SetItems(TRegistrations::Tickets);
				break;
			}
			case TRegistrations::ArrivalField:
				static_cast<TDatePicker&>(edit.Editor).DateFormat = L"d MMM yyyy";
				break;
			case TRegistrations::WorkshopsField:
				static_cast<TCheckComboBox&>(edit.Editor).SetItems(TStringList(Workshops));
				break;
			case TRegistrations::SponsorField:
				static_cast<TLookupComboBox&>(edit.Editor).SetSource(sponsors);
				break;
		}
		Log(sender, L"OnBeginEdit",
			std::format(L"Editing {} of {}", Demo<TDataGrid>("Attendees").Columns.Get(edit.Cell.Col).Caption, Attendee(edit.Cell.Row)));
	}

	// OnValidateEdit sees the original and the proposed value before the writer does. Refusing keeps the editor open
	// for a correction.
	void Handle_ValidateEdit(TComponent& sender, TDataGridValidateEdit& edit)
	{
		if (edit.Field != TRegistrations::ArrivalField)
			return;
		const TCivilDate arrival = edit.Value.Date;
		if (arrival < FirstArrival || arrival > LastArrival)
		{
			edit.Accept = false;
			Log(sender, L"OnValidateEdit",
				std::format(L"Arrival {:04}-{:02}-{:02} refused, the hotel takes guests from 7 to 11 March", arrival.GetYear(), arrival.GetMonth(),
					arrival.GetDay()));
		}
	}

	// Editors and direct input both end here. The grid has recomputed the footer of the edited field, and a new ticket or
	// discount changes the fee, so UpdateCellValue rereads that cell and its total.
	void Handle_EditEnded(TComponent& sender, const TDataGridEndEdit& edit)
	{
		auto& grid = Demo<TDataGrid>("Attendees");
		const auto field = grid.Columns.Get(edit.Cell.Col).Caption;
		const int row = edit.SourceRow;
		if (edit.Cancelled)
			Log(sender, L"OnEndEdit", std::format(L"{} of {} cancelled", field, Attendee(edit.Cell.Row)));
		else if (!edit.Changed)
			Log(sender, L"OnEndEdit", std::format(L"{} of {} unchanged", field, Attendee(edit.Cell.Row)));
		else if (registrations->TakeAdded())
			Log(sender, L"OnEndEdit", Totals(std::format(L"Walk-in {} registered", registrations->Name(row))));
		else if (edit.Field == TRegistrations::PaidField)
			Log(sender, L"OnEndEdit",
				Totals(std::format(L"{} {}", registrations->Name(row), registrations->Paid(row) ? L"has paid" : L"has not paid")));
		else if (edit.Field == TRegistrations::ExperienceField)
			Log(sender, L"OnEndEdit", std::format(L"{} rates their experience {} of 5", registrations->Name(row), registrations->Experience(row)));
		else if (edit.Field == TRegistrations::TicketField || edit.Field == TRegistrations::DiscountField)
		{
			grid.UpdateCellValue({ FeeColumn, edit.Cell.Row });
			Log(sender, L"OnEndEdit",
				std::format(L"{}, {} at {}% off: fee {}, fees {}", registrations->Name(row), registrations->Ticket(row), registrations->Discount(row),
					grid.GetDisplayText({ FeeColumn, edit.Cell.Row }), grid.GetFooterText(FeeColumn)));
		}
		else
			Log(sender, L"OnEndEdit", std::format(L"{} of {} is now \u201c{}\u201d", field, Attendee(edit.Cell.Row), grid.GetDisplayText(edit.Cell)));
	}

	// The e-mail links run no command of their own. OnCellClick names the cell, and the page decides what a click means.
	void Handle_ContactClicked(TComponent& sender, const TDataGridEditCell& cell)
	{
		Log(sender, L"OnCellClick", std::format(L"E-mail to {}", Attendee(cell.Cell.Row)));
	}

protected:
	static constexpr int NameColumn = 1, PaidColumn = 2, TicketColumn = 3, FeeColumn = 4, NightsColumn = 7;
	static constexpr std::array<std::wstring_view, 4> Workshops{ L"Async C++", L"Accessible UI", L"GPU drawing", L"Testing desktop apps" };
	inline static const TCivilDate FirstArrival{ 2027, 3, 7 }, LastArrival{ 2027, 3, 11 };
	std::shared_ptr<TRegistrations> registrations;
	std::shared_ptr<TSponsors> sponsors = std::make_shared<TSponsors>();

	// For example "Jonas Weber, badge 1002".
	std::wstring Attendee(int row)
	{
		auto& grid = Demo<TDataGrid>("Attendees");
		return std::format(L"{}, badge {}", grid.GetDisplayText({ NameColumn, row }), grid.GetDisplayText({ 0, row }));
	}

	void LoadRegistrations()
	{
		registrations = std::make_shared<TRegistrations>();
		registrations->LockSpeakers = OptionChecked();
		Demo<TDataGrid>("Attendees").SetSource(registrations);
	}

	// For example "Unpaid: 9 registrations, 0 paid, fees €3,861.00, 22 hotel nights", read from the footer.
	std::wstring Totals(std::wstring_view what)
	{
		auto& grid = Demo<TDataGrid>("Attendees");
		return std::format(L"{}: {} registrations, {} paid, fees {}, {} hotel nights", what, grid.GetFooterText(NameColumn),
			grid.GetFooterText(PaidColumn), grid.GetFooterText(FeeColumn), grid.GetFooterText(NightsColumn));
	}
};
