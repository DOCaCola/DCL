class TListsPageCheck final : public TListsPage
{
public:
	using TListsPage::TListsPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TListBox>("Books").SelectionMode == TSelectionMode::MultiExtended;
	}

	void VerifyExample() override
	{
		const auto expect = [](bool ok, const char* failure)
		{
			if (!ok)
				throw std::logic_error(failure);
		};
		// The stored ItemIndex selects Hardcover when the page loads.
		auto& edition = Demo<TComboBoxEx>("Edition");
		expect(
			edition.GetItemIndex() == 0 && SendMessageW(edition.GetHandle(), CB_GETCURSEL, 0, 0) == 0, "Edition does not show its stored selection");
		VerifyDestinations(expect);
		VerifyShipTo(expect);
		VerifyLongTitles(expect);
	}

	// The option sets the row width: the list gains a horizontal scroll bar that reaches the end of the long title, and loses it again.
	template<class TExpect>
	void VerifyLongTitles(const TExpect& expect)
	{
		const auto list = Demo<TListBox>("Books").GetHandle();
		const auto option = Control<TCheckBox>("Views.Example.Options.ScrollTitles").GetHandle();
		const auto scrollBar = [list]
		{
			return (GetWindowLongPtrW(list, GWL_STYLE) & WS_HSCROLL) != 0;
		};
		SendMessageW(option, BM_CLICK, 0, 0);
		expect(SendMessageW(list, LB_GETHORIZONTALEXTENT, 0, 0) == MulDiv(560, GetDpiForWindow(list), 96) && scrollBar() &&
				LoggedDetails == L"Titles scroll sideways across 560 pixels",
			"Scroll long titles did not widen the rows");
		SendMessageW(list, WM_HSCROLL, SB_PAGERIGHT, 0);
		expect(GetScrollPos(list, SB_HORZ) > 0, "The title list did not scroll sideways");
		SendMessageW(option, BM_CLICK, 0, 0);
		expect(SendMessageW(list, LB_GETHORIZONTALEXTENT, 0, 0) == 0 && !scrollBar() && GetScrollPos(list, SB_HORZ) == 0,
			"Turning the option off kept the horizontal scroll bar");
	}

	// Ship to has no entries until its list opens. Closing the list from code reports no choice, and Enter on a row reports a choice.
	// The check empties the list again at the end, so the next pass starts from the loaded page.
	template<class TExpect>
	void VerifyShipTo(const TExpect& expect)
	{
		auto& ship = Demo<TComboBox>("Ship");
		const auto combo = ship.GetHandle();
		const auto typed = ship.GetEditText();
		const auto count = [combo]
		{
			return SendMessageW(combo, CB_GETCOUNT, 0, 0);
		};
		expect(count() == 0, "Ship to has entries before its list opens");
		SendMessageW(combo, CB_SHOWDROPDOWN, TRUE, 0);
		expect(count() == 6 && LoggedDetails == L"Loaded 6 recent cities" && ship.GetEditText() == typed,
			"Opening Ship to did not load the recent cities or lost the typed city");
		SendMessageW(combo, CB_SHOWDROPDOWN, FALSE, 0);
		expect(LoggedDetails == L"Closed without a choice", "Closing Ship to from code did not report a close without a choice");
		SendMessageW(combo, CB_SHOWDROPDOWN, TRUE, 0);
		expect(count() == 6, "Opening Ship to again loaded the cities twice");
		SendMessageW(combo, WM_KEYDOWN, VK_DOWN, 0);
		SendMessageW(combo, WM_KEYDOWN, VK_RETURN, 0);
		expect(!SendMessageW(combo, CB_GETDROPPEDSTATE, 0, 0) && LoggedDetails == L"Closed with a choice",
			"Enter on a row did not close Ship to with a choice");
		VerifyShipWidthAndLength(expect);
		ship.SetItems({});
		ship.Caption = typed;
	}

	// The option widens the open list beyond the field and back. Typing more than MaxLength characters stops at the limit.
	template<class TExpect>
	void VerifyShipWidthAndLength(const TExpect& expect)
	{
		const auto combo = Demo<TComboBox>("Ship").GetHandle();
		const auto option = Control<TCheckBox>("Views.Example.Options.WideShipList").GetHandle();
		COMBOBOXINFO info{ sizeof(info) };
		GetComboBoxInfo(combo, &info);
		RECT field{};
		GetWindowRect(combo, &field);
		const auto openWidth = [&]
		{
			SendMessageW(combo, CB_SHOWDROPDOWN, TRUE, 0);
			RECT list{};
			GetWindowRect(info.hwndList, &list);
			SendMessageW(combo, CB_SHOWDROPDOWN, FALSE, 0);
			return list.right - list.left;
		};
		SendMessageW(option, BM_CLICK, 0, 0);
		const auto wide = MulDiv(250, GetDpiForWindow(combo), 96);
		expect(SendMessageW(combo, CB_GETDROPPEDWIDTH, 0, 0) == wide && openWidth() == wide && LoggedDetails == L"Closed without a choice",
			"Widen the Ship to list did not open a wider list");
		SendMessageW(option, BM_CLICK, 0, 0);
		expect(openWidth() == field.right - field.left, "Turning the option off did not return the list to the field width");

		expect(SendMessageW(info.hwndItem, EM_GETLIMITTEXT, 0, 0) == 40, "Ship to does not limit names to 40 characters");
		SetFocus(info.hwndItem);
		SendMessageW(info.hwndItem, EM_SETSEL, 0, -1);
		constexpr std::wstring_view longName = L"Port of Saint-Pierre, Saint Pierre and Miquelon";
		for (const auto letter : longName)
			SendMessageW(info.hwndItem, WM_CHAR, letter, 0);
		expect(Demo<TComboBox>("Ship").GetEditText() == longName.substr(0, 40), "Typing a long name did not stop at 40 characters");
	}

	template<class TExpect>
	void VerifyDestinations(const TExpect& expect)
	{
		auto& destination = Demo<TComboBox>("Destination");
		const auto combo = destination.GetHandle();
		const auto stored = destination.GetItemCount();
		expect(stored > 240 && SendMessageW(combo, CB_GETCOUNT, 0, 0) == static_cast<LRESULT>(stored), "The destination list lost entries");
		for (std::size_t index = 1; index < stored; ++index)
		{
			const auto previous = destination.GetItem(index - 1);
			const auto next = destination.GetItem(index);
			expect(CompareStringEx(LOCALE_NAME_USER_DEFAULT, NORM_IGNORECASE, previous.data(), static_cast<int>(previous.size()), next.data(),
					   static_cast<int>(next.size()), nullptr, nullptr, 0) == CSTR_LESS_THAN,
				"The destinations are not in alphabetical order");
		}
		const auto original = destination.GetCurrentIndex();

		// The open list shows DropDownCount rows and scrolls the rest. It opens below the combo while it fits on the monitor, which may
		// cover the taskbar, and above it otherwise.
		const auto longDropDown = Control<TCheckBox>("Views.Example.Options.LongDropDown").GetHandle();
		for (int rows : { 8, 20 })
		{
			if (rows == 20)
				SendMessageW(longDropDown, BM_CLICK, 0, 0);
			expect(destination.DropDownCount == rows && SendMessageW(combo, CB_GETMINVISIBLE, 0, 0) == rows, "The list height option did not apply");
			SendMessageW(combo, CB_SHOWDROPDOWN, TRUE, 0);
			COMBOBOXINFO info{ sizeof(info) };
			expect(GetComboBoxInfo(combo, &info) && IsWindowVisible(info.hwndList), "The destination list did not open");
			RECT client{}, outer{};
			GetClientRect(info.hwndList, &client);
			GetWindowRect(info.hwndList, &outer);
			const auto rowHeight = static_cast<int>(SendMessageW(combo, CB_GETITEMHEIGHT, 0, 0));
			MONITORINFO monitor{ sizeof(monitor) };
			GetMonitorInfoW(MonitorFromWindow(info.hwndList, MONITOR_DEFAULTTONEAREST), &monitor);
			RECT visible{};
			IntersectRect(&visible, &outer, &monitor.rcMonitor);
			const bool scrolls = GetWindowLongPtrW(info.hwndList, GWL_STYLE) & WS_VSCROLL;
			const auto shownRows = client.bottom / rowHeight;
			SendMessageW(combo, CB_SHOWDROPDOWN, FALSE, 0);
			expect(scrolls, "The open destination list has no vertical scroll bar");
			expect(shownRows == rows && client.bottom == rows * rowHeight, "The open destination list does not fit its rows");
			expect(EqualRect(&visible, &outer), "The open destination list leaves the monitor");
		}
		SendMessageW(longDropDown, BM_CLICK, 0, 0);

		// Keys on the closed list move the selection, and each change is logged.
		SetFocus(combo);
		const auto press = [combo](WPARAM key)
		{
			SendMessageW(combo, WM_KEYDOWN, key, 0);
			SendMessageW(combo, WM_KEYUP, key, 0xC0000001);
		};
		const auto type = [combo](std::wstring_view text)
		{
			for (const auto letter : text)
				SendMessageW(combo, WM_CHAR, letter, 0);
		};
		const auto selected = [&](std::wstring_view name)
		{
			const auto index = destination.GetCurrentIndex();
			return index && destination.GetItem(*index) == name && LoggedDetails == name;
		};
		press(VK_END);
		expect(selected(L"Zimbabwe"), "End did not select the last destination");
		press(VK_HOME);
		expect(selected(L"Afghanistan"), "Home did not select the first destination");
		// Letters typed within AutoCompleteDelay form a prefix, and the first destination that starts with it is selected. Case is
		// ignored and accents count. A longer pause starts a new prefix.
		const auto pause = [&destination]
		{
			Sleep(static_cast<DWORD>(destination.AutoCompleteDelay) + 100);
		};
		type(L"S");
		expect(selected(L"Saint Barth\u00e9lemy"), "Typing S did not find the first destination with S");
		type(L"w");
		expect(selected(L"Sweden"), "Typing Sw did not find Sweden");
		pause();
		type(L"T\u00fc");
		expect(selected(L"T\u00fcrkiye"), "Typing Tu with umlaut after a pause did not find Turkiye");
		pause();
		type(L"\u00c5");
		expect(selected(L"\u00c5land Islands"), "Typing A with ring did not find the Aland Islands");
		press(VK_HOME);
		press(VK_NEXT);
		const auto paged = destination.GetCurrentIndex();
		expect(paged && *paged == static_cast<std::size_t>(destination.DropDownCount - 1) && LoggedDetails == destination.GetItem(*paged),
			"Page Down did not move by the visible rows");
		destination.SetSelectedIndex(original);
	}
};
