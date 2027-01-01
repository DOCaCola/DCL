class TPropertyGridPageCheck final : public TPropertyGridPage
{
public:
	using TPropertyGridPage::TPropertyGridPage;

	// The capture shows the profile from its first row, where the name style buttons are.
	void PrepareCapture() override
	{
		SendMessageW(Demo<TPropertyGrid>("Inspector").GetHandle(), WM_VSCROLL, SB_TOP, 0);
	}

protected:
	bool OptionApplied() override
	{
		return Demo<TPropertyGrid>("Inspector").GetPropertySort() == TPropertySort::Alphabetical;
	}

	// Edits the profile rows with the keyboard as a user does: typed text, check boxes, sliders, toggle and action buttons,
	// the swatch list and an expandable row. Then locks the profile, switches the categories off and filters the rows by
	// name, and returns to the stored profile.
	void VerifyExample() override
	{
		const auto expect = [](bool ok, const char* failure)
		{
			if (!ok)
				throw std::logic_error(failure);
		};
		auto& inspector = Demo<TPropertyGrid>("Inspector");
		const auto grid = inspector.GetHandle();
		TApplication app(GetContext());
		const auto press = [&](HWND window, UINT key)
		{
			PostMessageW(window, WM_KEYDOWN, key, 1);
			PostMessageW(window, WM_KEYUP, key, 0xC0000001);
			app.ProcessMessages();
		};
		// Selects a row and presses a key on the focused grid.
		const auto pressOnRow = [&](std::string_view key, UINT virtualKey)
		{
			expect(inspector.SelectRow(key), "A profile row is missing");
			SetFocus(grid);
			app.ProcessMessages();
			press(grid, virtualKey);
		};
		const auto clickOption = [&](const char* name)
		{
			SendMessageW(Control<TWinControl>(std::string("Views.Example.Options.") + name).GetHandle(), BM_CLICK, 0, 0);
			app.ProcessMessages();
		};
		const auto caption = [&](const char* label)
		{
			return std::wstring(Demo<TLabel>(label).GetCaption());
		};
		const auto nameFont = [&]
		{
			return std::get<TExplicitFont>(Demo<TLabel>("Badge.BadgeName").Font);
		};
		// F2 opens the text editor of a row, and Enter accepts the typed text.
		const auto typeInto = [&](std::string_view key, std::wstring_view text)
		{
			pressOnRow(key, VK_F2);
			const auto editor = GetFocus();
			expect(editor != grid && inspector.HasPendingEdit(), "F2 did not open the row editor");
			SendMessageW(editor, EM_SETSEL, 0, -1);
			for (const auto character : text)
				PostMessageW(editor, WM_CHAR, character, 1);
			app.ProcessMessages();
			press(editor, VK_RETURN);
		};

		expect(caption("Badge.BadgeName") == L"Mira Novak" && caption("Badge.BadgeOffice") == L"Design, North wing, floor 4" &&
				caption("Badge.BadgeHours") == L"Mo Tu We Th Fr, 9:00 to 17:00" && caption("Badge.BadgeStatus") == L"In the office" &&
				nameFont().Weight == 700,
			"The badge does not show the stored profile");
		expect(inspector.FindRow("employee")->ReadOnly && !inspector.GetRowRect("street") &&
				std::ranges::equal(inspector.FindRow("style")->Buttons, NameStyleGlyphs, {}, &TPropertyGridButton::Glyph),
			"The stored rows are not as supplied");
		expect(inspector.Images.Get() == &Demo<TImageList>("RowIcons") && inspector.FindRow("mail")->ImageIndex == MailImage &&
				inspector.FindRow("signature")->CategoryImageIndex == 4,
			"The rows have no pictures");

		typeInto("name", L"Jonas Weber");
		expect(Value("name") == L"Jonas Weber" && LoggedDetails == L"Name = Jonas Weber" && caption("Badge.BadgeName") == L"Jonas Weber",
			"The typed name did not reach the badge");

		// Space toggles a check box row, and Right and Left move a slider by one step.
		pressOnRow("remote", VK_SPACE);
		expect(Value("remote") == L"true" && LoggedDetails == L"Works remotely = true" && caption("Badge.BadgeStatus") == L"Works remotely",
			"Space did not check Works remotely");
		press(grid, VK_SPACE);
		expect(Value("remote") == L"false" && caption("Badge.BadgeStatus") == L"In the office", "Space did not clear Works remotely");
		pressOnRow("floor", VK_RIGHT);
		expect(LoggedDetails == L"Floor = 5" && caption("Badge.BadgeOffice") == L"Design, North wing, floor 5", "Right did not raise the floor");
		press(grid, VK_LEFT);
		expect(Value("floor") == L"4", "Left did not lower the floor");

		// Toggle buttons flip one bit each: Space on Bold, then Right to Italic and Space.
		pressOnRow("style", VK_SPACE);
		expect(Value("style") == L"0" && LoggedDetails == L"Name style = none" && nameFont().Weight == 400, "Space did not clear Bold");
		press(grid, VK_RIGHT);
		press(grid, VK_SPACE);
		expect(Value("style") == L"2" && LoggedDetails == L"Name style = Italic" && nameFont().Italic, "Space did not set Italic");
		pressOnRow("size", VK_RIGHT);
		expect(nameFont().PointSize64 == 15 * 64, "The size slider did not enlarge the name");

		// Alt+Down drops the swatch list in place, and Down and Enter pick the next color.
		expect(inspector.SelectRow("color"), "The badge color row is missing");
		SetFocus(grid);
		BYTE keys[256]{};
		GetKeyboardState(keys);
		const auto alt = keys[VK_MENU];
		keys[VK_MENU] = 0x80;
		SetKeyboardState(keys);
		SendMessageW(grid, WM_SYSKEYDOWN, VK_DOWN, 1LL << 29);
		keys[VK_MENU] = alt;
		SetKeyboardState(keys);
		expect(inspector.HasPendingEdit() && GetFocus() != grid, "Alt+Down did not drop the swatch list");
		press(GetFocus(), VK_DOWN);
		press(GetFocus(), VK_RETURN);
		expect(Value("color") == L"Navy" && LoggedDetails == L"Badge color = Navy" &&
				Demo<TPanel>("Badge").BackgroundColor == TColorValue(BadgeColors[1].Color),
			"Choosing navy did not recolor the badge");

		// Action buttons raise OnButtonClick: Space on Print, then Right and Space on Reset style.
		pressOnRow("badge", VK_SPACE);
		expect(LoggedDetails == L"Badge for Jonas Weber sent to the printer", "Space did not run Print");
		press(grid, VK_RIGHT);
		press(grid, VK_SPACE);
		expect(LoggedDetails == L"Badge style reset" && Value("color") == L"Teal" && Value("style") == L"1" && Value("size") == L"14" &&
				nameFont().Weight == 700 && !nameFont().Italic,
			"Reset style did not restore the badge");

		// The home folder edits in place with a browse button beside the text. The button opens the system folder chooser,
		// which the check leaves closed: Escape cancels the editor, and a typed path is accepted.
		const auto browseButtonShown = [grid]
		{
			bool shown = false;
			EnumChildWindows(
				grid,
				[](HWND child, LPARAM found) -> BOOL
				{
					wchar_t name[16]{};
					GetClassNameW(child, name, static_cast<int>(std::size(name)));
					if (IsWindowVisible(child) && std::wstring_view(name) == L"Button")
						*reinterpret_cast<bool*>(found) = true;
					return TRUE;
				},
				reinterpret_cast<LPARAM>(&shown));
			return shown;
		};
		pressOnRow("phone", VK_F2);
		expect(inspector.HasPendingEdit() && !browseButtonShown(), "The phone editor shows a browse button");
		press(GetFocus(), VK_ESCAPE);
		pressOnRow("home", VK_F2);
		expect(inspector.HasPendingEdit() && browseButtonShown(), "The home folder editor has no browse button");
		press(GetFocus(), VK_ESCAPE);
		expect(!inspector.HasPendingEdit() && Value("home") == DefaultHomeFolder, "Escape did not cancel the home folder editor");
		typeInto("home", L"D:\\Work");
		expect(Value("home") == L"D:\\Work" && LoggedDetails == L"Home folder = D:\\Work", "The typed folder was not accepted");

		// F2 on the start date opens the date editor. A timer types a date into it and presses keys. Escape cancels the
		// editor and keeps the stored date, and Enter accepts the typed date.
		const auto enterDate = [&](std::wstring_view date, std::vector<UINT> keys)
		{
			EnteredDate = date;
			DateEditorKeys = std::move(keys);
			DateShownBeforeKeys.clear();
			DateEditorTicks = 0;
			const auto timer = SetTimer(nullptr, 0, 50, EnterDate);
			pressOnRow("start", VK_F2);
			KillTimer(nullptr, timer);
			return DateEditorTicks > 0 && DateEditorTicks <= 60;
		};
		const auto logged = LoggedCount;
		expect(enterDate(L"2026-01-05", { VK_ESCAPE }) && DateShownBeforeKeys == std::vector<std::wstring>{ L"2026-01-05" } &&
				Value("start") == L"2024-04-02" && LoggedCount == logged,
			"Escape did not cancel the date editor");
		expect(enterDate(L"2025-09-15", { VK_RETURN }) && Value("start") == L"2025-09-15" && LoggedDetails == L"Start date = 2025-09-15" &&
				std::get<TCivilPropertyValue>(inspector.FindRow("start")->DialogValue) == TCivilPropertyValue{ TCivilDate{ 2025, 9, 15 } },
			"Enter in the date editor did not change the start date");

		// Right expands the address, Left collapses it.
		pressOnRow("address", VK_RIGHT);
		expect(inspector.GetRowRect("street").has_value(), "Right did not expand the address");
		press(grid, VK_LEFT);
		expect(!inspector.GetRowRect("street"), "Left did not collapse the address");

		// A locked profile refuses edits and check box toggles.
		clickOption("Locked");
		expect(LoggedDetails == L"Profile read-only", "The lock was not logged");
		pressOnRow("name", VK_F2);
		expect(!inspector.HasPendingEdit(), "F2 edited a locked row");
		pressOnRow("remote", VK_SPACE);
		expect(Value("remote") == L"false", "Space toggled a locked check box");
		clickOption("Locked");
		expect(!inspector.FindRow("name")->ReadOnly && inspector.FindRow("employee")->ReadOnly, "Unlocking changed the employee ID");

		clickOption("Categories");
		expect(inspector.GetPropertySort() == TPropertySort::Unsorted && LoggedDetails == L"Rows in their given order",
			"Switching the categories off did not keep the given order");
		clickOption("Categories");
		expect(inspector.GetPropertySort() == TPropertySort::Categorized, "The categories did not come back");

		// Name filters, typed into the search box.
		SetFocus(Demo<TSearchBox>("Filter").GetHandle());
		const auto search = GetFocus();
		const auto filter = [search](std::wstring_view text)
		{
			SendMessageW(search, EM_SETSEL, 0, -1);
			SendMessageW(search, WM_CHAR, VK_BACK, 0);
			for (const auto character : text)
				SendMessageW(search, WM_CHAR, character, 0);
		};
		const auto shown = [&inspector](std::string_view key)
		{
			return inspector.GetRowRect(key).has_value();
		};
		filter(L"name");
		expect(shown("name") && shown("style") && shown("size") && !shown("floor") && LoggedDetails == L"Rows matching \u201cname\u201d",
			"The name filter did not narrow the rows");
		filter(L"name !style, floor");
		expect(shown("name") && !shown("style") && shown("floor"), "The alternatives did not show the name and the floor");
		filter(L"");
		expect(inspector.GetPropertyNameFilter().empty() && shown("floor") && LoggedDetails == L"Every row shown",
			"Clearing the filter did not show every row");

		inspector.SetRows(ProfileRows());
		ShowBadge();
	}

private:
	static inline std::wstring EnteredDate;
	static inline int DateEditorTicks = 0;
	static inline std::vector<UINT> DateEditorKeys;
	static inline std::vector<std::wstring> DateShownBeforeKeys;

	// Runs inside the date editor's modal loop. It finds the editor by its title, the row's name, types EnteredDate over
	// the date shown in its edit and presses DateEditorKeys on later ticks, noting the date shown before each key. An editor that is
	// still open after three seconds is closed, so a refused date fails the check instead of waiting.
	static void CALLBACK EnterDate(HWND, UINT, UINT_PTR, DWORD)
	{
		HWND editor = nullptr;
		EnumThreadWindows(
			GetCurrentThreadId(),
			[](HWND window, LPARAM found) -> BOOL
			{
				wchar_t title[32]{};
				GetWindowTextW(window, title, static_cast<int>(std::size(title)));
				if (!IsWindowVisible(window) || std::wstring_view(title) != L"Start date")
					return TRUE;
				*reinterpret_cast<HWND*>(found) = window;
				return FALSE;
			},
			reinterpret_cast<LPARAM>(&editor));
		if (!editor)
			return;
		++DateEditorTicks;
		if (DateEditorTicks == 1)
		{
			// The date is the editor's first visible edit. The time edit beside it is hidden for a date row.
			auto date = FindWindowExW(editor, nullptr, L"Edit", nullptr);
			while (!IsWindowVisible(date))
				date = FindWindowExW(editor, date, L"Edit", nullptr);
			SetFocus(date);
			SendMessageW(date, EM_SETSEL, 0, -1);
			for (const auto character : EnteredDate)
				PostMessageW(date, WM_CHAR, character, 1);
		}
		else if (const auto next = static_cast<std::size_t>(DateEditorTicks - 3) / 2; DateEditorTicks % 2 == 1 && next < DateEditorKeys.size())
		{
			const auto date = GetFocus();
			wchar_t shown[16]{};
			GetWindowTextW(date, shown, static_cast<int>(std::size(shown)));
			DateShownBeforeKeys.emplace_back(shown);
			PostMessageW(date, WM_KEYDOWN, DateEditorKeys[next], 1);
			PostMessageW(date, WM_KEYUP, DateEditorKeys[next], 0xC0000001);
		}
		else if (DateEditorTicks > 60)
			PostMessageW(editor, WM_CLOSE, 0, 0);
	}
};
