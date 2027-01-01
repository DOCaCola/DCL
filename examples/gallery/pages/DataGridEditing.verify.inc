class TDataGridEditingPageCheck final : public TDataGridEditingPage
{
public:
	using TDataGridEditingPage::TDataGridEditingPage;

protected:
	bool OptionApplied() override
	{
		return registrations->LockSpeakers;
	}

	// Edits one registration with every editor kind through the keyboard, as a user does: text, the ticket list, the
	// arrival calendar with a refused date, nights, the workshop checks, a multiline note and the sponsor lookup. Then
	// operates the check box, stars, slider and link cells with the mouse and the keyboard, filters, changes the
	// appearance and registers a walk-in, checking after each step that the footer adds up the rows shown.
	void VerifyExample() override
	{
		const auto expect = [](bool ok, const char* failure)
		{
			if (!ok)
				throw std::logic_error(failure);
		};
		auto& grid = Demo<TDataGrid>("Attendees");
		const auto window = grid.GetHandle();
		TApplication app(GetContext());
		const auto press = [&](UINT key)
		{
			PostMessageW(GetFocus(), WM_KEYDOWN, key, 1);
			app.ProcessMessages();
		};
		// Replaces the focused field's text by typing.
		const auto type = [&](std::wstring_view text)
		{
			SendMessageW(GetFocus(), EM_SETSEL, 0, -1);
			PostMessageW(GetFocus(), WM_CHAR, VK_BACK, 1);
			for (const auto character : text)
				PostMessageW(GetFocus(), WM_CHAR, character, 1);
			app.ProcessMessages();
		};
		const auto clickAt = [window](int x, int y)
		{
			SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x, y));
			SendMessageW(window, WM_LBUTTONUP, 0, MAKELPARAM(x, y));
		};
		// Scrolling columns are brought into view first. Graphical parts are centered in their cells, so the center hits
		// the check box, the third star and the middle of the slider track.
		const auto clickCell = [&](int col, int row)
		{
			if (col > NameColumn)
				grid.LeftCol = col;
			const auto area = grid.CellRect({ col, row });
			clickAt((area.left + area.right) / 2, (area.top + area.bottom) / 2);
		};
		const auto clickOption = [this](const char* name)
		{
			SendMessageW(Control<TWinControl>(std::string("Views.Example.Options.") + name).GetHandle(), BM_CLICK, 0, 0);
		};
		const auto clickCommand = [this](const char* name)
		{
			SendMessageW(Demo<TWinControl>(name).GetHandle(), BM_CLICK, 0, 0);
		};
		const auto value = [this](int row, int field)
		{
			TDataGridValue result;
			registrations->GetValue(row, field, result);
			return result;
		};
		const auto text = [&](int row, int field)
		{
			const auto result = value(row, field);
			return result.IsEmpty() ? std::wstring() : std::wstring(result.Text);
		};
		const auto editing = [&grid]
		{
			return grid.GetEditor() != nullptr;
		};
		// The currency format has two decimals, so the digits of a footer amount are its value in cents.
		const auto digits = [](std::wstring_view text)
		{
			std::wstring result;
			for (const auto character : text)
			{
				if (iswdigit(character))
					result += character;
			}
			return result;
		};
		const auto cents = [](TDecimal amount)
		{
			auto result = amount.GetCoefficient();
			for (unsigned scale = amount.GetScale(); scale < 2; ++scale)
				result *= 10;
			for (unsigned scale = amount.GetScale(); scale > 2; --scale)
				result /= 10;
			return result;
		};
		// The footer must count and add the registrations shown, without the blank row.
		const auto footerAddsUp = [&]
		{
			int people = 0, paid = 0, nights = 0;
			std::int64_t fees = 0;
			for (int row = 0; row < grid.RowCount; ++row)
			{
				if (grid.IsNewRow(row))
					continue;
				const int source = grid.GetSourceRow(row);
				++people;
				paid += registrations->Paid(source) ? 1 : 0;
				nights += registrations->Nights(source);
				fees += cents(registrations->Fee(source));
			}
			return grid.GetFooterText(NameColumn) == std::to_wstring(people) && grid.GetFooterText(PaidColumn) == std::to_wstring(paid) &&
				grid.GetFooterText(NightsColumn) == std::to_wstring(nights) && digits(grid.GetFooterText(FeeColumn)) == std::to_wstring(fees);
		};
		static constexpr int DiscountColumn = 5, ArrivalColumn = 6, ExperienceColumn = 8, WorkshopsColumn = 9, NotesColumn = 10, SponsorColumn = 11,
							 ContactColumn = 12;
		using R = TRegistrations;

		clickCommand("Reset");
		expect(grid.RowCount == R::EntryCount + 1 && grid.IsNewRow(R::EntryCount) && grid.GetFooterText(0) == L"Totals" && footerAddsUp() &&
				LoggedDetails.starts_with(std::format(L"Registrations reset: {} registrations", R::EntryCount)),
			"The registrations did not load with their totals");

		clickCell(NameColumn, 1);
		press(VK_F2);
		expect(editing() && LoggedDetails == L"Editing Name of Jonas Weber, badge 1002", "F2 did not open the name editor");
		type(L"Jonas Weber-Lind");
		press(VK_RETURN);
		expect(!editing() && text(1, R::NameField) == L"Jonas Weber-Lind" && grid.GetCurrentCell().Row == 2 &&
				LoggedDetails == L"Name of Jonas Weber-Lind, badge 1002 is now \u201cJonas Weber-Lind\u201d",
			"Enter did not write the new name and move down");

		// The writer refuses an empty name, so the editor stays open until Escape cancels it.
		press(VK_F2);
		type(L"");
		press(VK_RETURN);
		expect(editing() && text(2, R::NameField) == L"Aiko Sato", "The writer accepted an empty name");
		press(VK_ESCAPE);
		expect(!editing() && LoggedDetails == L"Name of Aiko Sato, badge 1003 cancelled", "Escape did not cancel the name");

		// OnBeginEdit keeps the ticket of a paid registration.
		clickCell(TicketColumn, 1);
		press(VK_F2);
		expect(!editing() && LoggedDetails == L"Jonas Weber-Lind, badge 1002 has paid, the ticket stays Full pass",
			"A paid registration opened its ticket list");

		// Carlos has not paid. His day pass at 5% off becomes a student ticket, and the fee and its total follow.
		clickCell(TicketColumn, 3);
		press(VK_F2);
		expect(editing() && text(3, R::TicketField) == L"Day pass", "F2 did not open the ticket list");
		press(VK_DOWN);
		press(VK_RETURN);
		expect(!editing() && text(3, R::TicketField) == L"Student" && cents(registrations->Fee(3)) == 18050 && footerAddsUp() &&
				LoggedDetails ==
					std::format(
						L"Carlos Moreno, Student at 5% off: fee {}, fees {}", grid.GetDisplayText({ FeeColumn, 3 }), grid.GetFooterText(FeeColumn)),
			"The new ticket did not change the fee and the total");

		// F4 opens the picker's columns on the day, Down and Up step it, and Enter accepts the day. The 12th is past the last
		// arrival day. Tab writes the corrected date and opens the next editable cell, the nights.
		clickCell(ArrivalColumn, 3);
		press(VK_F2);
		expect(editing() && LoggedDetails == L"Editing Arrival of Carlos Moreno, badge 1004", "F2 did not open the arrival date");
		const auto stepDay = [&](UINT key, int days)
		{
			press(VK_F4);
			for (int day = 0; day < days; ++day)
				press(key);
			press(VK_RETURN);
		};
		stepDay(VK_DOWN, 3);
		press(VK_RETURN);
		expect(editing() && value(3, R::ArrivalField).Date == TCivilDate(2027, 3, 9) &&
				LoggedDetails == L"Arrival 2027-03-12 refused, the hotel takes guests from 7 to 11 March",
			"OnValidateEdit did not refuse an arrival after 11 March");
		stepDay(VK_UP, 4);
		press(VK_TAB);
		expect(value(3, R::ArrivalField).Date == TCivilDate(2027, 3, 8) && editing() && grid.GetCurrentCell().Col == NightsColumn,
			"Tab did not write the corrected arrival and open the nights");
		press(VK_UP);
		press(VK_RETURN);
		expect(value(3, R::NightsField).Integer == 1 && footerAddsUp(), "The up arrow did not add a night to the row and the total");

		// The workshop list opens with F4, Space checks the second workshop and Enter accepts the checks.
		clickCell(WorkshopsColumn, 3);
		press(VK_F2);
		press(VK_F4);
		press(VK_DOWN);
		press(VK_SPACE);
		press(VK_RETURN);
		press(VK_RETURN);
		expect(!editing() && text(3, R::WorkshopsField) == L"Accessible UI", "The workshop checks were not written");

		// The note opens in a popup memo, where Enter starts a new line. A click on the field accepts the text.
		clickCell(NotesColumn, 3);
		press(VK_F2);
		press(VK_F4);
		type(L"Thursday only\rNeeds a parking space");
		const auto face = grid.GetEditor()->GetHandle();
		SendMessageW(face, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(5, 5));
		SendMessageW(face, WM_LBUTTONUP, 0, MAKELPARAM(5, 5));
		press(VK_RETURN);
		expect(!editing() && text(3, R::NotesField) == L"Thursday only\r\nNeeds a parking space", "The two-line note was not written");

		// Carlos has no sponsor yet, so the first Down in the sponsor list selects the first company and the second moves on.
		clickCell(SponsorColumn, 3);
		press(VK_F2);
		press(VK_F4);
		press(VK_DOWN);
		press(VK_DOWN);
		press(VK_RETURN);
		press(VK_RETURN);
		expect(!editing() && text(3, R::SponsorField) == L"Bitwise Tools" &&
				LoggedDetails == L"Sponsor of Carlos Moreno, badge 1004 is now \u201cBitwise Tools\u201d",
			"The sponsor lookup did not write the chosen company");

		// A click in the Paid box and Space toggle the payment, and the paid count follows.
		clickCell(PaidColumn, 3);
		expect(GetFocus() == window && registrations->Paid(3) && footerAddsUp() && LoggedDetails.starts_with(L"Carlos Moreno has paid: "),
			"Clicking the check box did not mark the payment");
		press(VK_SPACE);
		expect(!registrations->Paid(3) && footerAddsUp() && LoggedDetails.starts_with(L"Carlos Moreno has not paid: "),
			"Space did not toggle the payment");

		clickCell(ExperienceColumn, 5);
		expect(registrations->Experience(5) == 3 && LoggedDetails == L"Okoye Adebayo rates their experience 3 of 5",
			"Clicking the third star did not set the experience to 3");
		press(VK_RIGHT);
		press(VK_RIGHT);
		expect(registrations->Experience(5) == 5 && grid.GetCurrentCell().Col == ExperienceColumn, "The right arrow did not add stars");

		// A click in the middle of the track sets about half the discount. A drag past the end of the track sets the full
		// discount, and the left arrow steps it down by one. The fee follows each change.
		clickCell(DiscountColumn, 7);
		expect(registrations->Discount(7) >= 49 && registrations->Discount(7) <= 51 && footerAddsUp(),
			"Clicking the middle of the slider did not set half the discount");
		const auto discount = grid.CellRect({ DiscountColumn, 7 });
		const int middle = (discount.top + discount.bottom) / 2;
		SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM((discount.left + discount.right) / 2, middle));
		SendMessageW(window, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(discount.right + 40, middle));
		SendMessageW(window, WM_LBUTTONUP, 0, MAKELPARAM(discount.right + 40, middle));
		expect(registrations->Discount(7) == 100 && cents(registrations->Fee(7)) == 0 && footerAddsUp() &&
				LoggedDetails.starts_with(L"Tom\u00e1s Kowalczyk, Full pass at 100% off: fee "),
			"Dragging the slider thumb past the track did not give the full discount");
		press(VK_LEFT);
		expect(registrations->Discount(7) == 99 && cents(registrations->Fee(7)) == 690, "The left arrow did not lower the discount");

		// Only the caption of a link is active, so the click lands just inside the start of the left-aligned text.
		grid.TopRow = 0;
		grid.LeftCol = ContactColumn;
		const auto contact = grid.CellRect({ ContactColumn, 0 });
		clickAt(contact.left + MulDiv(6, GetDpiForWindow(window), 96) + 3, (contact.top + contact.bottom) / 2);
		expect(LoggedDetails == L"E-mail to Mira Novak, badge 1001", "Clicking the e-mail link did not raise OnCellClick");
		press(VK_DOWN);
		press(VK_SPACE);
		expect(LoggedDetails == L"E-mail to Jonas Weber-Lind, badge 1002", "Space on an e-mail link did not raise OnCellClick");

		// The writer refuses a locked speaker's row, so neither an editor nor direct input changes it.
		clickOption("Option");
		clickCell(NameColumn, 0);
		press(VK_F2);
		clickCell(PaidColumn, 0);
		press(VK_SPACE);
		clickCell(ExperienceColumn, 5);
		expect(!editing() && registrations->Paid(0) && registrations->Experience(5) == 5 && LoggedDetails == L"Speaker rows locked",
			"A locked speaker row accepted a change");
		clickOption("Option");

		// The footer of a filtered view covers only the unpaid registrations.
		clickCommand("UnpaidOnly");
		expect(grid.HasColumnFilter(PaidColumn) && grid.GetFooterText(PaidColumn) == L"0" && footerAddsUp() && LoggedDetails.starts_with(L"Unpaid: "),
			"The footer did not follow the unpaid filter");
		clickCommand("ShowAll");
		expect(!grid.HasColumnFilter(PaidColumn) && grid.GetFooterText(NameColumn) == std::to_wstring(R::EntryCount) && footerAddsUp(),
			"The footer did not return to all registrations");

		// The Ticket heading has a filter arrow. The names are all different and have none.
		grid.LeftCol = PaidColumn;
		const auto ticketHeading = grid.CellRect({ TicketColumn, -1 });
		clickAt(ticketHeading.right - MulDiv(11, GetDpiForWindow(window), 96), (ticketHeading.top + ticketHeading.bottom) / 2);
		expect(grid.GetOpenFilterColumn() == TicketColumn, "Clicking the Ticket arrow did not open its list");
		grid.CloseFilter();
		grid.OpenFilter(NameColumn);
		expect(grid.GetOpenFilterColumn() == -1, "The Name column opened a filter list");

		// The indicator strip moves the data cells to the right, and a click on it selects its row.
		const auto withoutIndicator = grid.CellRect({ 0, 5 });
		clickOption("Indicator");
		const auto withIndicator = grid.CellRect({ 0, 5 });
		expect(grid.ShowIndicator && withIndicator.left > withoutIndicator.left && LoggedDetails == L"Row indicator shown",
			"Showing the indicator did not add its strip beside the cells");
		clickAt(withIndicator.left / 2, (withIndicator.top + withIndicator.bottom) / 2);
		expect(grid.GetCurrentCell().Row == 5, "Clicking the indicator did not select its row");
		clickOption("Indicator");
		const auto hiddenAgain = grid.CellRect({ 0, 5 });
		expect(!grid.ShowIndicator && EqualRect(&withoutIndicator, &hiddenAgain) && LoggedDetails == L"Row indicator hidden",
			"Hiding the indicator did not give its strip back to the cells");

		clickOption("VerticalLines");
		expect(grid.HorizontalLines && !grid.VerticalLines && LoggedDetails == L"Horizontal lines only", "Vertical lines did not turn off");
		clickOption("HorizontalLines");
		expect(!grid.HorizontalLines && LoggedDetails == L"No lines", "Horizontal lines did not turn off");
		clickOption("HorizontalLines");
		clickOption("VerticalLines");
		expect(grid.HorizontalLines && grid.VerticalLines && LoggedDetails == L"Horizontal and vertical lines", "The lines did not come back");
		clickOption("Stripes");
		expect(grid.AlternatingRows && LoggedDetails == L"Alternating rows on", "Alternating rows did not turn on");
		clickOption("Stripes");

		// Escape discards a draft in the blank row. The first accepted name registers the walk-in and moves the blank row down.
		const int blank = R::EntryCount;
		clickCell(NameColumn, grid.TopRow);
		for (int page = 0; page < 5 && grid.GetCurrentCell().Row < blank; ++page)
			press(VK_NEXT);
		clickCell(NameColumn, blank);
		press(VK_F2);
		type(L"Ada Brandt");
		press(VK_ESCAPE);
		expect(registrations->GetRowCount() == R::EntryCount && grid.IsNewRow(blank) && !editing(), "Escape kept a walk-in");
		press(VK_F2);
		type(L"Ada Brandt");
		press(VK_RETURN);
		expect(registrations->GetRowCount() == R::EntryCount + 1 && registrations->Name(blank) == L"Ada Brandt" && grid.IsNewRow(grid.RowCount - 1) &&
				!grid.IsNewRow(blank) && footerAddsUp() &&
				LoggedDetails.starts_with(std::format(L"Walk-in Ada Brandt registered: {} registrations", R::EntryCount + 1)),
			"Typing a name into the blank row did not register a walk-in");
		clickOption("AllowAdd");
		expect(!grid.AllowUserToAddRows && grid.RowCount == R::EntryCount + 1 && !grid.IsNewRow(grid.RowCount - 1) && LoggedDetails == L"No walk-ins",
			"Turning walk-ins off kept the blank row");
		clickOption("AllowAdd");
		expect(grid.IsNewRow(grid.RowCount - 1), "Turning walk-ins on did not bring the blank row back");

		// A full pass without a discount is the largest fee.
		clickOption("FeeLargest");
		expect(grid.Columns.Get(FeeColumn).Footer == TDataGridFooter::Maximum && digits(grid.GetFooterText(FeeColumn)) == L"69000" &&
				LoggedDetails.starts_with(L"Fee footer shows the largest fee"),
			"Largest did not show a full pass in the footer");
		clickOption("FeeAverage");
		expect(grid.Columns.Get(FeeColumn).Footer == TDataGridFooter::Average && !grid.GetFooterText(FeeColumn).empty() &&
				LoggedDetails.starts_with(L"Fee footer shows the average fee"),
			"Average did not change the Fee footer");
		clickOption("FeeSum");
		expect(grid.Columns.Get(FeeColumn).Footer == TDataGridFooter::Sum && footerAddsUp(), "Total did not restore the fee sum");

		clickCommand("Reset");
		expect(text(1, R::NameField) == L"Jonas Weber" && registrations->GetRowCount() == R::EntryCount && footerAddsUp() &&
				LoggedDetails.starts_with(L"Registrations reset: "),
			"Reset registrations did not restore the source");
		grid.SelectCell({ 0, 0 });
		grid.TopRow = 0;
		grid.LeftCol = PaidColumn;
	}
};
