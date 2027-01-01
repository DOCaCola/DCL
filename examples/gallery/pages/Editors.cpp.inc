// A booking form of the editors that the data grid and the property grid also use in their cells, here each on its own.
// Every editor raises its own change event: a text edit OnEditChange, the up-down OnValueChanged, the number box
// OnChangeValue, the combo box OnSelectionChange, check and radio buttons OnClick, and the others OnChange. Each handler
// logs the new value and rebuilds the summary below the form.
class THotels final : public TLookupSource
{
public:
	TListColumnCollection GetColumns() const override
	{
		return TListColumnCollection(std::array{ TListViewColumn{ L"Hotel", 120 }, TListViewColumn{ L"Stars", 50 }, TListViewColumn{ L"Walk", 70 } });
	}

	int GetRowCount() const override
	{
		return static_cast<int>(Hotels.size());
	}

	std::wstring GetKey(int row) const override
	{
		return std::wstring(Hotels[row][0]);
	}

	std::wstring GetText(int row, int column) const override
	{
		return std::wstring(Hotels[row][column]);
	}

private:
	static constexpr std::array<std::array<std::wstring_view, 3>, 4> Hotels{ { { L"Harbor Inn", L"3", L"4 min" },
		{ L"Hotel Meridian", L"4", L"9 min" }, { L"Old Mill Lodge", L"3", L"15 min" }, { L"Canal Hostel", L"1", L"6 min" } } };
};

class TEditorsPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_Editors::Fields FormFields;

	void ConfigureExample() override
	{
		Demo<TLookupComboBox>("Hotel").SetSource(std::make_shared<THotels>());
		ShowSummary();
	}

	// Typing changes the edit's draft, which GetEditText reads. Text keeps the configured value until code sets it.
	void Handle_GuestChanged(TComponent& sender)
	{
		Changed(sender, L"OnEditChange", L"Name: " + Demo<TTextEdit>("Guest").GetEditText());
	}

	void Handle_MailChanged(TComponent& sender)
	{
		Changed(sender, L"OnChange", L"E-mail: " + std::wstring(Demo<TButtonedEdit>("Mail").Text));
	}

	// Clearing the text raises OnChange first. The handler then logs that the button did it.
	void Handle_ClearMailClick(TComponent& sender)
	{
		Demo<TButtonedEdit>("Mail").Text = L"";
		Changed(sender, L"OnRightButtonClick", L"E-mail cleared");
	}

	void Handle_PhoneChanged(TComponent& sender)
	{
		Changed(sender, L"OnChange", L"Phone: " + std::wstring(Demo<TMaskEdit>("Phone").Text));
	}

	void Handle_NewsletterClick(TComponent& sender)
	{
		Changed(sender, L"OnClick", Demo<TCheckBox>("Newsletter").Checked ? L"Program by e-mail" : L"No program by e-mail");
	}

	void Handle_SeatClick(TComponent& sender)
	{
		Changed(sender, L"OnClick", Seat() + L" seat");
	}

	void Handle_BadgeChanged(TComponent& sender)
	{
		Changed(sender, L"OnChange", L"Badge color: " + BadgeColor());
	}

	void Handle_TicketChanged(TComponent& sender)
	{
		Changed(sender, L"OnSelectionChange", L"Ticket: " + Ticket());
	}

	void Handle_ArrivalChanged(TComponent& sender)
	{
		Changed(sender, L"OnChange", L"Arrival: " + Arrival());
	}

	void Handle_GuestsChanged(TComponent& sender)
	{
		Changed(sender, L"OnValueChanged", L"Guests: " + Demo<TNumericUpDown>("Guests").Value.ToString());
	}

	void Handle_BudgetChanged(TComponent& sender)
	{
		Changed(sender, L"OnChangeValue", L"Budget: " + Budget());
	}

	void Handle_WorkshopsChanged(TComponent& sender)
	{
		Changed(sender, L"OnChange", L"Workshops: " + Workshops());
	}

	void Handle_HotelChanged(TComponent& sender)
	{
		Changed(sender, L"OnChange", L"Hotel: " + Demo<TLookupComboBox>("Hotel").Text);
	}

	void Handle_NotesChanged(TComponent& sender)
	{
		Changed(sender, L"OnChange", L"Notes: " + Notes());
	}

	// Read-only edits keep their text selectable but refuse typing. The popup editors still open their lists and the note,
	// so the user can browse them, but checks, steps and typed text are refused. The date picker and the lists have no
	// read-only state, so they stay editable.
	void Handle_OptionClick(TComponent& sender)
	{
		const bool locked = OptionChecked();
		Demo<TTextEdit>("Guest").ReadOnly = locked;
		Demo<TButtonedEdit>("Mail").ReadOnly = locked;
		Demo<TMaskEdit>("Phone").ReadOnly = locked;
		Demo<TNumericUpDown>("Guests").ReadOnly = locked;
		Demo<TNumberBox>("Budget").ReadOnly = locked;
		Demo<TCheckComboBox>("Workshops").ReadOnly = locked;
		Demo<TLookupComboBox>("Hotel").ReadOnly = locked;
		Demo<TPopupMemoEdit>("Notes").ReadOnly = locked;
		Log(sender, L"OnClick", locked ? L"Fields read-only" : L"Fields editable");
	}

	// An empty edit shows its TextHint in gray. The option empties the name and the e-mail and then puts them back.
	void Handle_CueTextsClick(TComponent& sender)
	{
		auto& guest = Demo<TTextEdit>("Guest");
		auto& mail = Demo<TButtonedEdit>("Mail");
		if (static_cast<TCheckBox&>(sender).Checked)
		{
			SavedGuest = guest.GetEditText();
			SavedMail = mail.Text;
			guest.Text = L"";
			mail.Text = L"";
			Log(sender, L"OnClick", L"Name and e-mail show their cue texts");
		}
		else
		{
			guest.Text = SavedGuest;
			mail.Text = SavedMail;
			Log(sender, L"OnClick", L"Name and e-mail restored");
		}
		ShowSummary();
	}

	void Handle_DisabledClick(TComponent& sender)
	{
		const bool disabled = static_cast<TCheckBox&>(sender).Checked;
		for (const auto* name : EditorNames)
			Demo<TWinControl>(name).Enabled = !disabled;
		Log(sender, L"OnClick", disabled ? L"Editors disabled" : L"Editors enabled");
	}

	// DropDownWidth sets the width of an open list or popup. Zero makes it as wide as the field, and the hotel table keeps
	// the width its three columns need.
	void Handle_WideListsClick(TComponent& sender)
	{
		const bool wide = static_cast<TCheckBox&>(sender).Checked;
		Demo<TComboBox>("Ticket").DropDownWidth = wide ? WideList : 0;
		Demo<TCheckComboBox>("Workshops").DropDownWidth = wide ? WideList : 0;
		Demo<TLookupComboBox>("Hotel").DropDownWidth = wide ? WideList : 260;
		Demo<TPopupMemoEdit>("Notes").DropDownWidth = wide ? WideList : 0;
		Log(sender, L"OnClick", wide ? std::format(L"Drop-down lists {} pixels wide", WideList) : L"Drop-down lists as wide as their fields");
	}

protected:
	static constexpr int WideList = 360;
	static constexpr std::array EditorNames{ "Guest", "Mail", "Phone", "Newsletter", "Aisle", "Window", "Badge", "Ticket", "Arrival", "Guests",
		"Budget", "Workshops", "Hotel", "Notes" };

	void Changed(TComponent& sender, std::wstring_view event, const std::wstring& details)
	{
		Log(sender, event, details);
		ShowSummary();
	}

	std::wstring Seat()
	{
		return Demo<TRadioButton>("Aisle").Checked ? L"Aisle" : L"Window";
	}

	// Choosing in the list changes the current item. The selected index stays the configured one until code sets it.
	std::wstring Ticket()
	{
		auto& ticket = Demo<TComboBox>("Ticket");
		return std::wstring(ticket.GetItem(*ticket.GetCurrentIndex()));
	}

	// The color box names its colors. The name belongs to the entry that holds the selected color.
	std::wstring BadgeColor()
	{
		auto& badge = Demo<TColorBox>("Badge");
		for (std::size_t index = 0; index < badge.GetColorCount(); ++index)
			if (badge.GetColor(index) == badge.Selected)
				return std::wstring(badge.GetColorName(index));
		return L"Custom";
	}

	// For example "8 March 2027".
	std::wstring Arrival()
	{
		static constexpr std::array<std::wstring_view, 12> Months{ L"January", L"February", L"March", L"April", L"May", L"June", L"July", L"August",
			L"September", L"October", L"November", L"December" };
		const auto date = Demo<TDateTimePicker>("Arrival").DateTime.GetDate();
		return std::format(L"{} {} {}", date.GetDay(), Months[date.GetMonth() - 1], date.GetYear());
	}

	std::wstring Budget()
	{
		return std::format(L"\u20AC{:.2f}", Demo<TNumberBox>("Budget").Value);
	}

	std::wstring Workshops()
	{
		const auto text = Demo<TCheckComboBox>("Workshops").Text;
		return text.empty() ? L"none" : text;
	}

	// The popup memo keeps its lines in Text, separated by CR LF.
	std::wstring Notes()
	{
		auto text = Demo<TPopupMemoEdit>("Notes").Text;
		for (auto at = text.find(L"\r\n"); at != std::wstring::npos; at = text.find(L"\r\n", at))
			text.replace(at, 2, L" / ");
		return text;
	}

	void ShowSummary()
	{
		const std::wstring guest(Demo<TTextEdit>("Guest").GetEditText()), mail(Demo<TButtonedEdit>("Mail").Text);
		const auto guests = Demo<TNumericUpDown>("Guests").Value.ToString();
		Demo<TLabel>("Summary").Caption =
			std::format(L"{}, {}, phone {}\n{}, {} seat, {} badge, {}\nArriving {} for {} {}, budget {}\nWorkshops: {}\n{}. Notes: {}",
				guest.empty() ? L"No name yet" : guest, mail.empty() ? L"no e-mail" : mail, Demo<TMaskEdit>("Phone").Text, Ticket(), Seat(),
				BadgeColor(), Demo<TCheckBox>("Newsletter").Checked ? L"program by e-mail" : L"no program", Arrival(), guests,
				guests == L"1" ? L"guest" : L"guests", Budget(), Workshops(), Demo<TLookupComboBox>("Hotel").Text, Notes());
	}

	std::wstring SavedGuest, SavedMail;
};
