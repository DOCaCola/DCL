class TPickersPageCheck final : public TPickersPage
{
public:
	using TPickersPage::TPickersPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TColorBox>("Wall").SystemColors;
	}

	// Chooses with the keyboard and the mouse as a user does, reads the result line below each control and the log, and
	// returns to the stored choices.
	void VerifyExample() override
	{
		const auto expect = [](bool ok, const char* failure)
		{
			if (!ok)
				throw std::logic_error(failure);
		};
		TApplication app(GetContext());
		auto& wall = Demo<TColorBox>("Wall");
		auto& trim = Demo<TColorListBox>("Trim");
		auto& stencil = Demo<TColorGrid>("Stencil");
		auto& finish = Demo<TLookupComboBox>("Finish");
		auto& extras = Demo<TCheckComboBox>("Extras");
		auto& notes = Demo<TPopupMemoEdit>("Notes");
		const auto press = [&](UINT key)
		{
			PostMessageW(GetFocus(), WM_KEYDOWN, key, 1);
			app.ProcessMessages();
		};
		const auto focus = [&](TWinControl& control)
		{
			SetFocus(control.GetHandle());
			app.ProcessMessages();
		};
		const auto click = [&](TWinControl& control, POINT point, bool right = false)
		{
			const auto window = control.GetHandle();
			SendMessageW(window, right ? WM_RBUTTONDOWN : WM_LBUTTONDOWN, right ? MK_RBUTTON : MK_LBUTTON, MAKELPARAM(point.x, point.y));
			SendMessageW(window, right ? WM_RBUTTONUP : WM_LBUTTONUP, 0, MAKELPARAM(point.x, point.y));
			app.ProcessMessages();
		};
		const auto clickOption = [this](const char* name)
		{
			SendMessageW(Control<TWinControl>(std::string("Views.Example.Options.") + name).GetHandle(), BM_CLICK, 0, 0);
		};
		// The result line of a control, which a change also logs.
		const auto shows = [&](const char* label, std::wstring_view text)
		{
			return Demo<TLabel>(label).GetCaption() == text;
		};
		const auto showsAndLogs = [&](const char* label, std::wstring_view text)
		{
			return shows(label, text) && LoggedDetails == text;
		};
		constexpr TRgbColor MoneyGreen{ 0xC0, 0xDC, 0xC0 }, SkyBlue{ 0xA6, 0xCA, 0xF0 }, HarborBlue{ 0x3E, 0x6A, 0x8A }, Sage{ 0xA3, 0xB1, 0x8A };
		constexpr int Red = 9, White = 15, Lime = 10, Yellow = 11, Navy = 4, Maroon = 1;

		// The stored order.
		expect(wall.Selected == TColorValue{ MoneyGreen } && trim.Selected == TColorValue{ HarborBlue } && stencil.ForegroundIndex == Red &&
				stencil.BackgroundIndex == White && finish.Text == L"Eggshell" &&
				std::ranges::equal(extras.CheckedIndices.GetValues(), std::array<std::size_t, 4>{ 0, 1, 2, 4 }),
			"The order did not load its stored choices");
		expect(shows("WallResult", L"Wall: Money green (#C0DCC0)") && shows("TrimResult", L"Woodwork: Harbor blue (#3E6A8A)") &&
				shows("StencilResult", L"Frieze: red dots on white") &&
				shows("FinishResult", L"Finish: Eggshell (EGG), 12% sheen, \u20AC28.50 per litre") &&
				shows("ExtrasResult", L"Paint also: " + extras.Text) && shows("NotesResult", L"Notes: Dots at eye height. / Radiator stays white.") &&
				shows("Estimate", L"Estimate: 6 litres, 3 woodwork tins, \u20AC215.70"),
			"The result lines do not show the stored choices");

		// Down in the closed color box moves to the next color.
		focus(wall);
		press(VK_DOWN);
		expect(wall.Selected == TColorValue{ SkyBlue } && showsAndLogs("WallResult", L"Wall: Sky blue (#A6CAF0)"),
			"Down in the wall color box did not pick sky blue");

		// A click in the woodwork list picks a shop color.
		const auto sage = SendMessageW(trim.GetHandle(), LB_FINDSTRINGEXACT, static_cast<WPARAM>(-1), reinterpret_cast<LPARAM>(L"Sage"));
		RECT item{};
		SendMessageW(trim.GetHandle(), LB_GETITEMRECT, sage, reinterpret_cast<LPARAM>(&item));
		click(trim, { (item.left + item.right) / 2, (item.top + item.bottom) / 2 });
		expect(trim.Selected == TColorValue{ Sage } && showsAndLogs("TrimResult", L"Woodwork: Sage (#A3B18A)"),
			"A click in the woodwork list did not pick sage");

		// The left button picks the dots and the right button the ground. Home, Right and F pick from the keyboard.
		RECT grid{};
		GetClientRect(stencil.GetHandle(), &grid);
		const auto cell = [&](int index, int columns, int rows)
		{
			return POINT{ (index % columns * 2 + 1) * grid.right / (2 * columns), (index / columns * 2 + 1) * grid.bottom / (2 * rows) };
		};
		click(stencil, cell(Yellow, 8, 2));
		expect(stencil.ForegroundIndex == Yellow && showsAndLogs("StencilResult", L"Frieze: yellow dots on white"),
			"A left click did not make the dots yellow");
		click(stencil, cell(Navy, 8, 2), true);
		expect(stencil.BackgroundIndex == Navy && showsAndLogs("StencilResult", L"Frieze: yellow dots on navy"),
			"A right click did not make the ground navy");
		focus(stencil);
		press(VK_HOME);
		press(VK_RIGHT);
		press('F');
		expect(stencil.ForegroundIndex == Maroon && showsAndLogs("StencilResult", L"Frieze: maroon dots on navy"),
			"Right and F did not pick maroon dots");
		clickOption("OneRow");
		expect(stencil.GridOrdering == TGridOrdering::SixteenByOne && LoggedDetails == L"Palette in one row of sixteen",
			"The one row option did not rearrange the palette");
		click(stencil, cell(Lime, 16, 1));
		expect(stencil.ForegroundIndex == Lime && showsAndLogs("StencilResult", L"Frieze: lime dots on navy"),
			"A click in the single row did not pick lime");
		clickOption("OneRow");
		expect(stencil.GridOrdering == TGridOrdering::EightByTwo, "The palette did not return to two rows");

		// Down on the closed lookup steps to the next finish. F4 opens the table, where Down and Enter pick the one after.
		focus(finish);
		press(VK_DOWN);
		expect(finish.KeyValue == L"SAT" && showsAndLogs("FinishResult", L"Finish: Satin (SAT), 30% sheen, \u20AC31.90 per litre") &&
				shows("Estimate", L"Estimate: 6 litres, 3 woodwork tins, \u20AC236.10"),
			"Down on the finish did not step to satin");
		press(VK_F4);
		expect(finish.GetDroppedDown(), "F4 did not open the finish table");
		press(VK_DOWN);
		press(VK_RETURN);
		expect(!finish.GetDroppedDown() && finish.KeyValue == L"SEM" && finish.Text == L"Semi-gloss" &&
				showsAndLogs("FinishResult", L"Finish: Semi-gloss (SEM), 55% sheen, \u20AC34.50 per litre"),
			"The finish table did not pick semi-gloss");
		clickOption("FinishCodes");
		expect(finish.KeyValue == L"SEM" && finish.Text == L"SEM" && LoggedDetails == L"Key SEM shown as SEM", "The face did not show the code");
		clickOption("FinishCodes");
		expect(finish.Text == L"Semi-gloss", "The face did not return to the finish name");

		// Space in the open list unchecks the door and Enter accepts, which drops a woodwork tin. The ceiling is disabled,
		// so Space leaves it unchecked.
		focus(extras);
		press(VK_F4);
		press(VK_SPACE);
		press(VK_RETURN);
		expect(std::ranges::equal(extras.CheckedIndices.GetValues(), std::array<std::size_t, 3>{ 1, 2, 4 }) &&
				showsAndLogs("ExtrasResult", L"Paint also: " + extras.Text) && extras.Text.find(L"Door") == std::wstring::npos &&
				shows("Estimate", L"Estimate: 6 litres, 2 woodwork tins, \u20AC236.80"),
			"Unchecking the door did not drop its tin");
		press(VK_F4);
		press(VK_END);
		press(VK_SPACE);
		press(VK_RETURN);
		expect(std::ranges::equal(extras.CheckedIndices.GetValues(), std::array<std::size_t, 3>{ 1, 2, 4 }), "Space checked the disabled ceiling");

		// The memo opens with F4, Enter starts a new line, and F4 accepts. Escape drops a draft.
		const auto stored = notes.Text;
		focus(notes);
		press(VK_F4);
		SendMessageW(GetFocus(), EM_SETSEL, 0, -1);
		for (const auto character : std::wstring_view(L"Yellow dots on navy\rDoor stays white\rRadiator last"))
			PostMessageW(GetFocus(), WM_CHAR, character, 1);
		app.ProcessMessages();
		press(VK_F4);
		expect(notes.Text == L"Yellow dots on navy\r\nDoor stays white\r\nRadiator last" &&
				showsAndLogs("NotesResult", L"Notes: Yellow dots on navy / Door stays white / Radiator last"),
			"The memo did not accept three lines");
		const auto logged = LoggedCount;
		press(VK_F4);
		PostMessageW(GetFocus(), WM_CHAR, L'x', 1);
		press(VK_ESCAPE);
		expect(notes.Text == L"Yellow dots on navy\r\nDoor stays white\r\nRadiator last" && LoggedCount == logged, "Escape kept the draft");

		// The color box options change its entries.
		const auto entries = wall.GetColorCount();
		clickOption("CustomColors");
		expect(!wall.ShowCustomColor && wall.GetColorCount() == entries - 1 && wall.GetColorName(0) == L"Black",
			"Turning custom colors off kept the custom entry");
		clickOption("CustomColors");
		expect(wall.GetColorName(0) == L"Custom\u2026" && wall.GetColorCount() == entries, "The custom entry did not come back");
		clickOption("ExtendedColors");
		expect(wall.GetColorCount() == entries - 4, "Turning extended colors off kept them");
		clickOption("ExtendedColors");
		clickOption("Option");
		expect(wall.GetColorCount() > entries && wall.GetColorName(entries) == L"Window", "System colors did not follow the named colors");
		clickOption("Option");
		clickOption("StandardTrim");
		expect(trim.GetColorCount() == 24 && trim.GetColorName(0) == L"Black", "Standard woodwork colors did not come first");
		clickOption("StandardTrim");
		expect(wall.GetColorCount() == entries && trim.GetColorCount() == 8, "The options did not return to the stored entries");

		// Back to the stored order for the next pass. Values set from code raise no change events.
		wall.Selected = MoneyGreen;
		trim.Selected = HarborBlue;
		stencil.ForegroundIndex = Red;
		stencil.BackgroundIndex = White;
		finish.KeyValue = L"EGG";
		extras.CheckedIndices = TIndexSet{ 0, 1, 2, 4 };
		notes.Text = stored;
		ShowResults();
	}
};
