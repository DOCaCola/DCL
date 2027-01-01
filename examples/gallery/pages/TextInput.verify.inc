class TTextInputPageCheck final : public TTextInputPage
{
public:
	using TTextInputPage::TTextInputPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TTextEdit>("ProjectName").ReadOnly && Demo<TTextEdit>("Notes").ReadOnly && Demo<TIPAddress>("Server").ReadOnly &&
			Demo<THotKey>("Shortcut").ReadOnly && Demo<TButtonedEdit>("Recipient").ReadOnly;
	}

	void VerifyExample() override
	{
		auto& server = Demo<TIPAddress>("Server");
		DWORD native = 0;
		SendMessageW(server.GetHandle(), IPM_GETADDRESS, 0, reinterpret_cast<LPARAM>(&native));
		if (server.GetAddress() != L"192.0.2.24" || native != MAKEIPADDRESS(192, 0, 2, 24))
			throw std::logic_error("Proof server address differs");
		const auto password = Demo<TTextEdit>("ServerPassword").GetHandle();
		if (!(GetWindowLongPtrW(password, GWL_STYLE) & ES_PASSWORD) || SendMessageW(password, EM_GETPASSWORDCHAR, 0, 0) != L'\u25cf')
			throw std::logic_error("Server password is not masked");

		// Locked shortcut and address fields keep their values when a key arrives, and unlocking them restores entry.
		auto& shortcut = Demo<THotKey>("Shortcut");
		const auto original = shortcut.GetHotKey();
		const auto press = [&shortcut]
		{
			PostMessageW(shortcut.GetHandle(), WM_KEYDOWN, VK_F7, 1);
			PostMessageW(shortcut.GetHandle(), WM_KEYUP, VK_F7, 0xC0000001);
			MSG message{};
			while (PeekMessageW(&message, shortcut.GetHandle(), 0, 0, PM_REMOVE))
			{
				TranslateMessage(&message);
				DispatchMessageW(&message);
			}
		};
		// The digit replaces the selected first octet of the focused address.
		const auto typeDigit = [this, &server]
		{
			SetFocus(server.GetHandle());
			const auto octet = GetFocus();
			SendMessageW(octet, EM_SETSEL, 0, -1);
			PostMessageW(octet, WM_KEYDOWN, L'7', 1);
			PostMessageW(octet, WM_KEYUP, L'7', 0xC0000001);
			TApplication(GetContext()).ProcessMessages();
		};
		const auto readAddress = [&server]
		{
			DWORD address = 0;
			SendMessageW(server.GetHandle(), IPM_GETADDRESS, 0, reinterpret_cast<LPARAM>(&address));
			return address;
		};
		ToggleOption();
		press();
		if (!shortcut.ReadOnly || shortcut.GetHotKey() != original)
			throw std::logic_error("The read-only shortcut field accepted a key");
		typeDigit();
		if (!server.ReadOnly || server.GetAddress() != L"192.0.2.24" || readAddress() != native)
			throw std::logic_error("The read-only proof server address accepted a digit");
		ToggleOption();
		press();
		const auto edited = shortcut.GetHotKey();
		if (shortcut.ReadOnly || !edited || edited->Key != VK_F7)
			throw std::logic_error("The editable shortcut field did not take the key");
		typeDigit();
		if (server.ReadOnly || server.GetAddress() != L"7.0.2.24" || readAddress() != MAKEIPADDRESS(7, 0, 2, 24))
			throw std::logic_error("The editable proof server address did not take the digit");
		shortcut.HotKey = original;
		server.Address = L"192.0.2.24";
		VerifyFilledFields();
		VerifyRecipient();
		VerifyLongLines();
		VerifyGroupedDigits();
	}

	// Deleting the first octet leaves three filled fields and an empty address.
	void VerifyFilledFields()
	{
		auto& server = Demo<TIPAddress>("Server");
		SetFocus(server.GetHandle());
		const auto octet = GetFocus();
		SendMessageW(octet, EM_SETSEL, 0, -1);
		PostMessageW(octet, WM_KEYDOWN, VK_BACK, 1);
		PostMessageW(octet, WM_KEYUP, VK_BACK, 0xC0000001);
		TApplication(GetContext()).ProcessMessages();
		if (server.FilledFieldCount != 3 || !server.GetAddress().empty() || LoggedDetails != L"3 of 4 fields filled")
			throw std::logic_error("Clearing an octet did not report three filled fields");
		server.Address = L"192.0.2.24";
		if (server.FilledFieldCount != 4 || LoggedDetails != L"192.0.2.24")
			throw std::logic_error("The proof server address did not come back");
	}

	// Keys for the open contact menu, posted when the menu reports that it has opened so that its own message loop reads them.
	static void CALLBACK ContactMenuOpened(HWINEVENTHOOK, DWORD, HWND menu, LONG, LONG, DWORD, DWORD)
	{
		for (const WPARAM key : { VK_DOWN, VK_DOWN, VK_RETURN })
		{
			PostMessageW(menu, WM_KEYDOWN, key, 1);
			PostMessageW(menu, WM_KEYUP, key, 0xC0000001);
		}
	}

	// Typed capitals arrive in lower case up to the length limit, the clear button empties the field, and the To button's menu
	// fills in the chosen contact.
	void VerifyRecipient()
	{
		const auto expect = [](bool ok, const char* failure)
		{
			if (!ok)
				throw std::logic_error(failure);
		};
		expect(SendMessageW(Demo<TTextEdit>("ProjectName").GetHandle(), EM_GETLIMITTEXT, 0, 0) == 40, "Project name has no length limit");
		auto& recipient = Demo<TButtonedEdit>("Recipient");
		const auto field = GetDlgItem(recipient.GetHandle(), 1);
		const auto toButton = GetDlgItem(recipient.GetHandle(), 3);
		const auto clearButton = GetDlgItem(recipient.GetHandle(), 4);
		wchar_t cue[40]{};
		SendMessageW(field, EM_GETCUEBANNER, reinterpret_cast<WPARAM>(cue), std::size(cue));
		expect(std::wstring_view(cue) == L"e-mail address" && !IsWindowEnabled(clearButton), "The empty recipient field has no text hint");
		expect(SendMessageW(field, EM_GETLIMITTEXT, 0, 0) == 60, "The recipient field has no length limit");
		for (const wchar_t letter : std::wstring_view(L"Desk@Harbour"))
			SendMessageW(field, WM_CHAR, letter, 1);
		expect(recipient.Text == L"desk@harbour" && LoggedDetails == L"desk@harbour" && IsWindowEnabled(clearButton),
			"Typed capitals did not arrive in lower case");
		SendMessageW(clearButton, BM_CLICK, 0, 0);
		expect(recipient.Text.empty() && !IsWindowEnabled(clearButton) && LoggedDetails == L"Recipient cleared",
			"The clear button did not empty the recipient field");
		VerifyLockedRecipient(field, toButton, clearButton);
		const auto hook = SetWinEventHook(EVENT_SYSTEM_MENUPOPUPSTART, EVENT_SYSTEM_MENUPOPUPSTART, nullptr, ContactMenuOpened, GetCurrentProcessId(),
			GetCurrentThreadId(), WINEVENT_OUTOFCONTEXT);
		SendMessageW(toButton, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(2, 2));
		UnhookWinEvent(hook);
		SendMessageW(toButton, WM_LBUTTONUP, 0, MAKELPARAM(2, 2));
		expect(recipient.Text == L"jonas.berg@harbour-notes.example" && LoggedDetails == L"Send notes to Jonas Berg" && IsWindowEnabled(clearButton),
			"The contact menu did not fill in the second contact");
		SendMessageW(clearButton, BM_CLICK, 0, 0);
	}

	// Read-only fields locks the recipient: typed letters do not arrive and both edit buttons are disabled. Unlocking enables the To button,
	// and the clear button again while the field holds text.
	void VerifyLockedRecipient(HWND field, HWND toButton, HWND clearButton)
	{
		auto& recipient = Demo<TButtonedEdit>("Recipient");
		for (const wchar_t letter : std::wstring_view(L"desk"))
			SendMessageW(field, WM_CHAR, letter, 1);
		ToggleOption();
		SendMessageW(field, WM_CHAR, L'x', 1);
		if (!recipient.ReadOnly || recipient.Text != L"desk" || !(GetWindowLongPtrW(field, GWL_STYLE) & ES_READONLY) || IsWindowEnabled(toButton) ||
			IsWindowEnabled(clearButton))
			throw std::logic_error("The read-only recipient field accepted a letter or kept its buttons");
		ToggleOption();
		if (recipient.ReadOnly || !IsWindowEnabled(toButton) || !IsWindowEnabled(clearButton))
			throw std::logic_error("Unlocking the recipient field did not enable its buttons");
		SendMessageW(clearButton, BM_CLICK, 0, 0);
		if (!recipient.Text.empty() || IsWindowEnabled(clearButton))
			throw std::logic_error("The clear button did not empty the unlocked recipient field");
	}

	// Copies groups its digits with the user's separator. The option shows plain digits, and the arrow keys step a grouped value.
	void VerifyGroupedDigits()
	{
		auto& copies = Demo<TNumericUpDown>("Copies");
		wchar_t separator[8]{};
		GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_STHOUSAND, separator, static_cast<int>(std::size(separator)));
		const auto grouped = [&separator](int thousands, int rest)
		{
			return std::format(L"{}{}{:03}", thousands, separator, rest);
		};
		if (copies.GetEditText() != grouped(12, 500))
			throw std::logic_error("Copies does not group its digits");
		const auto option = Control<TCheckBox>("Views.Example.Options.GroupDigits").GetHandle();
		SendMessageW(option, BM_CLICK, 0, 0);
		if (copies.GetEditText() != L"12500" || LoggedDetails != L"Copies shows 12500")
			throw std::logic_error("Group digits did not show plain digits");
		SendMessageW(option, BM_CLICK, 0, 0);
		// Keys go to the field's edit, which takes the focus when the control is focused.
		SetFocus(copies.GetHandle());
		const auto editor = GetFocus();
		const auto press = [editor](WPARAM key)
		{
			SendMessageW(editor, WM_KEYDOWN, key, 0);
			SendMessageW(editor, WM_KEYUP, key, 0xC0000001);
		};
		if (!IsChild(copies.GetHandle(), editor))
			throw std::logic_error("Focusing Copies did not focus its edit");
		press(VK_UP);
		if (copies.GetEditText() != grouped(13, 0) || LoggedDetails != grouped(13, 0))
			throw std::logic_error("Stepping Copies up did not show a grouped value");
		press(VK_DOWN);
		if (copies.GetEditText() != grouped(12, 500))
			throw std::logic_error("Stepping Copies down did not restore its value");
	}

	// The options switch the native edit between wrapping and sideways scrolling and keep the notes as they are.
	void VerifyLongLines()
	{
		auto& notes = Demo<TTextEdit>("Notes");
		const auto text = notes.GetEditText();
		const auto wrap = Control<TCheckBox>("Views.Example.Options.WrapNotes").GetHandle();
		const auto scrollBar = Control<TCheckBox>("Views.Example.Options.NotesScrollBar").GetHandle();
		const auto expectStyle = [&](bool scrollsSideways, bool bar, const char* failure)
		{
			const auto style = GetWindowLongPtrW(notes.GetHandle(), GWL_STYLE);
			const bool offered = IsWindowEnabled(scrollBar) != FALSE;
			if (bool(style & ES_AUTOHSCROLL) != scrollsSideways || bool(style & WS_HSCROLL) != bar || notes.GetEditText() != text ||
				offered != scrollsSideways)
				throw std::logic_error(failure);
		};
		expectStyle(false, false, "The notes do not wrap long lines");
		SendMessageW(wrap, BM_CLICK, 0, 0);
		expectStyle(true, false, "Turning wrapping off did not scroll long lines sideways");
		SendMessageW(scrollBar, BM_CLICK, 0, 0);
		expectStyle(true, true, "The horizontal scroll bar option did not add the scroll bar");
		SendMessageW(wrap, BM_CLICK, 0, 0);
		if (!notes.HorizontalScroll)
			throw std::logic_error("Wrapping dropped the scroll bar setting");
		expectStyle(false, false, "Wrapping did not hide the horizontal scroll bar");
		SendMessageW(wrap, BM_CLICK, 0, 0);
		expectStyle(true, true, "The scroll bar did not return when wrapping was turned off");
		SendMessageW(scrollBar, BM_CLICK, 0, 0);
		SendMessageW(wrap, BM_CLICK, 0, 0);
		expectStyle(false, false, "The notes did not return to wrapping");
	}
};
