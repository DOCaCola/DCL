class TEditorsPageCheck final : public TEditorsPage
{
public:
	using TEditorsPage::TEditorsPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TTextEdit>("Guest").ReadOnly;
	}

	// Changes each editor with the keyboard or the mouse as a user does, reads the log and the booking summary, tries the
	// options and returns to the stored booking.
	void VerifyExample() override
	{
		const auto expect = [](bool ok, const char* failure)
		{
			if (!ok)
				throw std::logic_error(failure);
		};
		TApplication app(GetContext());
		const auto focus = [&](TWinControl& control)
		{
			SetFocus(control.GetHandle());
			app.ProcessMessages();
		};
		const auto press = [&](UINT key)
		{
			const auto window = GetFocus();
			PostMessageW(window, WM_KEYDOWN, key, 1);
			PostMessageW(window, WM_KEYUP, key, 0xC0000001);
			app.ProcessMessages();
		};
		const auto type = [&](std::wstring_view text)
		{
			const auto window = GetFocus();
			for (const auto character : text)
				PostMessageW(window, WM_CHAR, character, 1);
			app.ProcessMessages();
		};
		const auto clickOption = [&](const char* name)
		{
			SendMessageW(Control<TWinControl>(std::string("Views.Example.Options.") + name).GetHandle(), BM_CLICK, 0, 0);
			app.ProcessMessages();
		};
		const auto summary = [&]
		{
			return std::wstring(Demo<TLabel>("Summary").GetCaption());
		};
		const auto summaryHas = [&](std::wstring_view text)
		{
			return summary().find(text) != std::wstring::npos;
		};
		auto& guest = Demo<TTextEdit>("Guest");
		auto& mail = Demo<TButtonedEdit>("Mail");
		auto& newsletter = Demo<TCheckBox>("Newsletter");
		auto& badge = Demo<TColorBox>("Badge");
		auto& ticket = Demo<TComboBox>("Ticket");
		auto& guests = Demo<TNumericUpDown>("Guests");
		auto& budget = Demo<TNumberBox>("Budget");
		auto& workshops = Demo<TCheckComboBox>("Workshops");
		auto& hotel = Demo<TLookupComboBox>("Hotel");

		const std::wstring stored = summary();
		expect(stored ==
				L"Mira Novak, mira.novak@example.org, phone 030 555 0142\n"
				L"Full pass, Aisle seat, Teal badge, program by e-mail\n"
				L"Arriving 8 March 2027 for 1 guest, budget \u20AC450.00\n"
				L"Workshops: Layout basics, High DPI\n"
				L"Harbor Inn. Notes: Vegetarian meals. / Arriving by train on Sunday evening.",
			"The summary does not show the stored booking");

		// Typing replaces the selected name, and every keystroke raises OnEditChange.
		focus(guest);
		SendMessageW(GetFocus(), EM_SETSEL, 0, -1);
		type(L"Jonas Weber");
		expect(LoggedDetails == L"Name: Jonas Weber" && summary().starts_with(L"Jonas Weber, "), "Typing a name did not reach the summary");

		// The clear button on the right of the e-mail field empties it.
		SendMessageW(GetDlgItem(mail.GetHandle(), 4), BM_CLICK, 0, 0);
		app.ProcessMessages();
		expect(std::wstring(mail.Text).empty() && LoggedDetails == L"E-mail cleared" && summaryHas(L"Jonas Weber, no e-mail"),
			"The clear button did not empty the e-mail");

		// Space toggles the check box, and a click picks the window seat.
		focus(newsletter);
		press(VK_SPACE);
		expect(!newsletter.Checked && LoggedDetails == L"No program by e-mail" && summaryHas(L"no program"), "Space did not clear the program box");
		const auto window = Demo<TWinControl>("Window").GetHandle();
		SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(4, 4));
		SendMessageW(window, WM_LBUTTONUP, 0, MAKELPARAM(4, 4));
		app.ProcessMessages();
		expect(Demo<TRadioButton>("Window").Checked && LoggedDetails == L"Window seat" && summaryHas(L"Window seat"),
			"A click did not pick the window seat");

		// Down steps through the closed lists, Up back.
		focus(badge);
		press(VK_DOWN);
		expect(LoggedDetails.starts_with(L"Badge color: ") && LoggedDetails != L"Badge color: Teal", "Down did not change the badge color");
		press(VK_UP);
		expect(LoggedDetails == L"Badge color: Teal" && summaryHas(L"Teal badge"), "Up did not return to teal");
		focus(ticket);
		press(VK_DOWN);
		expect(LoggedDetails == L"Ticket: Student" && summaryHas(L"Student, Window seat"), "Down did not choose the student ticket");
		focus(hotel);
		press(VK_DOWN);
		expect(hotel.Text == L"Hotel Meridian" && LoggedDetails == L"Hotel: Hotel Meridian" && summaryHas(L"Hotel Meridian. Notes"),
			"Down did not choose the next hotel");

		// The arrow keys step the up-down by one and the number box by its SmallStep.
		focus(guests);
		press(VK_UP);
		expect(guests.Value == TDecimal(2) && LoggedDetails == L"Guests: 2" && summaryHas(L"for 2 guests"), "Up did not add a guest");
		focus(budget);
		press(VK_UP);
		expect(budget.Value == 500 && LoggedDetails == L"Budget: \u20AC500.00" && summaryHas(L"budget \u20AC500.00"), "Up did not raise the budget");

		// F4 opens the workshop list, Down and Space check Accessibility, and Enter closes the list.
		focus(workshops);
		press(VK_F4);
		press(VK_DOWN);
		press(VK_SPACE);
		press(VK_RETURN);
		expect(workshops.Text == L"Layout basics, Accessibility, High DPI" && LoggedDetails == L"Workshops: Layout basics, Accessibility, High DPI",
			"The workshop list did not check Accessibility");

		// Read-only fields refuse typing. The popup editors still open, but refuse checks, steps and typed notes.
		clickOption("Option");
		expect(OptionApplied() && LoggedDetails == L"Fields read-only", "The read-only option did not lock the fields");
		focus(guest);
		SendMessageW(GetFocus(), EM_SETSEL, 0, -1);
		type(L"X");
		expect(guest.GetEditText() == L"Jonas Weber", "A read-only name accepted typing");
		focus(workshops);
		press(VK_F4);
		expect(workshops.GetDroppedDown(), "F4 did not open the read-only workshop list");
		press(VK_DOWN);
		press(VK_SPACE);
		press(VK_RETURN);
		expect(workshops.Text == L"Layout basics, Accessibility, High DPI", "A read-only workshop list accepted a check");
		focus(hotel);
		press(VK_DOWN);
		expect(hotel.Text == L"Hotel Meridian", "Down changed a read-only hotel");
		auto& notes = Demo<TPopupMemoEdit>("Notes");
		const std::wstring storedNotes(notes.Text);
		focus(notes);
		type(L"X");
		expect(!notes.GetDroppedDown() && notes.Text == storedNotes, "Typing changed read-only notes");
		expect(LoggedDetails == L"Fields read-only", "A read-only field reported a change");
		clickOption("Option");
		expect(!OptionApplied() && !workshops.ReadOnly && !hotel.ReadOnly && !notes.ReadOnly, "The read-only option did not unlock the fields");
		focus(hotel);
		press(VK_UP);
		expect(hotel.Text == L"Harbor Inn" && LoggedDetails == L"Hotel: Harbor Inn", "Up did not change the unlocked hotel");

		// Empty fields show their cue texts, and the option puts the values back.
		clickOption("CueTexts");
		wchar_t cue[64]{};
		SendMessageW(guest.GetHandle(), EM_GETCUEBANNER, reinterpret_cast<WPARAM>(cue), std::size(cue));
		expect(guest.GetEditText().empty() && std::wstring_view(cue) == L"First and last name" && summary().starts_with(L"No name yet, no e-mail"),
			"The name did not show its cue text");
		clickOption("CueTexts");
		expect(guest.GetEditText() == L"Jonas Weber" && LoggedDetails == L"Name and e-mail restored", "The name did not come back");

		clickOption("Disabled");
		for (const auto* name : EditorNames)
			expect(!IsWindowEnabled(Demo<TWinControl>(name).GetHandle()), "An editor stayed enabled");
		clickOption("Disabled");
		for (const auto* name : EditorNames)
			expect(IsWindowEnabled(Demo<TWinControl>(name).GetHandle()) != FALSE, "An editor stayed disabled");

		// The native list of the ticket combo reports its drop-down width in pixels.
		const auto ticketWindow = ticket.GetHandle();
		const auto wide = MulDiv(WideList, static_cast<int>(GetDpiForWindow(ticketWindow)), 96);
		clickOption("WideLists");
		expect(SendMessageW(ticketWindow, CB_GETDROPPEDWIDTH, 0, 0) >= wide && hotel.DropDownWidth == WideList, "The lists did not widen");
		clickOption("WideLists");
		expect(SendMessageW(ticketWindow, CB_GETDROPPEDWIDTH, 0, 0) < wide && hotel.DropDownWidth == 260, "The lists did not return to their widths");

		guest.Text = L"Mira Novak";
		mail.Text = L"mira.novak@example.org";
		newsletter.Checked = true;
		Demo<TRadioButton>("Aisle").Checked = true;
		ticket.SetSelectedIndex(1);
		guests.Value = TDecimal(1);
		budget.Value = 450;
		workshops.CheckedIndices = TIndexSet{ 0, 2 };
		hotel.KeyValue = L"Harbor Inn";
		ShowSummary();
		expect(summary() == stored, "The booking did not return to its stored values");
	}
};
