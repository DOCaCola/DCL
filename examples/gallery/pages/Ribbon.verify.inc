class TRibbonPageCheck final : public TRibbonPage
{
public:
	using TRibbonPage::TRibbonPage;

protected:
	bool OptionApplied() override
	{
		return ribbon->Minimized;
	}

	void VerifyExample() override
	{
		window->Realize();
		for (size_t i = 0; i < ribbon->GetPageCount(); ++i)
		{
			auto& page = ribbon->GetPage(i);
			ribbon->SetActivePage(TComponentRef<TTabSheet>(page));
			if (!page.GetControlCount() || !static_cast<TWinControl&>(page.GetControl(0)).GetHandle())
				throw std::logic_error("Ribbon group did not realize with its page");
		}
		ribbon->SetActivePage(TComponentRef<TTabSheet>(ribbon->GetPage(0)));
		save->Execute();
		if (status->SimpleText != L"Draft saved")
			throw std::logic_error("Ribbon command did not update the document status");
		window->Show();
		VerifyCollapsedGroups();
		VerifyMinimizedRibbon();
		window->Close();
	}

private:
	static void Expect(bool ok, const char* failure)
	{
		if (!ok)
			throw std::logic_error(failure);
	}

	static void Click(HWND target, LPARAM at)
	{
		SendMessageW(target, WM_LBUTTONDOWN, MK_LBUTTON, at);
		SendMessageW(target, WM_LBUTTONUP, 0, at);
	}

	// Clicking a Gallery option activates the Gallery window first, as a mouse click does; an inactive window drops BM_CLICK.
	void ClickOption(HWND option)
	{
		SetActiveWindow(HostForm().GetHandle());
		SendMessageW(option, BM_CLICK, 0, 0);
	}

	void ProcessMessages()
	{
		TApplication(GetContext()).ProcessMessages();
	}

	// F10 shows the KeyTips, and the typed letters choose a page, a group or a command.
	void TypeKeyTips(std::wstring_view keys)
	{
		SendMessageW(window->GetHandle(), WM_KEYDOWN, VK_F10, 0);
		for (const auto key : keys)
			SendMessageW(window->GetHandle(), WM_CHAR, key, 0);
	}

	void PressEscape()
	{
		PostMessageW(GetFocus(), WM_KEYDOWN, VK_ESCAPE, 0);
		ProcessMessages();
	}

	// Runs input and returns how many log entries it added.
	std::size_t LogEntries(const std::function<void()>& input)
	{
		const auto before = LoggedCount;
		input();
		return LoggedCount - before;
	}

	// The narrow desk collapses the last Home groups into buttons. A click and the KeyTips open the Draft group, Escape closes it
	// with the focus back in the draft, and a command chosen in the open group runs once.
	void VerifyCollapsedGroups()
	{
		auto& home = static_cast<Dcl::TRibbonPage&>(ribbon->GetPage(0));
		const auto group = [&home](std::size_t index) -> TRibbonGroup&
		{
			return static_cast<TRibbonGroup&>(home.GetControl(index));
		};
		auto& edition = group(0);
		auto& draft = group(1);
		auto& setup = group(2);
		const auto narrow = Control<TCheckBox>("Views.Example.Options.NarrowDesk").GetHandle();
		ClickOption(narrow);
		ProcessMessages();
		Expect(!edition.Collapsed && draft.Collapsed && setup.Collapsed, "The narrow desk did not collapse its last Home groups");

		SetFocus(document->GetHandle());
		Click(draft.GetHandle(), MAKELPARAM(4, 4));
		Expect(draft.DroppedDown, "Clicking the collapsed Draft group did not open it");
		PressEscape();
		Expect(!draft.DroppedDown && GetFocus() == document->GetHandle(), "Escape did not close the Draft group and return the focus");

		const auto entries = LogEntries(
			[this, &draft]
			{
				TypeKeyTips(L"hd");
				Expect(draft.DroppedDown, "The Draft KeyTip did not open the collapsed group");
				SendMessageW(window->GetHandle(), WM_CHAR, L'c', 0);
			});
		Expect(entries == 1 && LoggedDetails == L"Working copy created" && !draft.DroppedDown,
			"Duplicate draft in the open Draft group did not run once and close the group");

		ClickOption(narrow);
		ProcessMessages();
		Expect(!draft.Collapsed && !setup.Collapsed, "The wide desk did not expand its groups again");
	}

	// With the option on, only the tabs remain. A tab click opens its page temporarily, Escape and a click outside dismiss it, and a
	// command closes the page before it runs once. Ctrl+F1 restores the ribbon.
	void VerifyMinimizedRibbon()
	{
		const auto option = Control<TCheckBox>("Views.Example.Options.Option").GetHandle();
		ClickOption(option);
		Expect(ribbon->Minimized && LoggedDetails == L"Ribbon minimized", "The option did not minimize the ribbon");
		RECT tab{};
		TabCtrl_GetItemRect(ribbon->GetHandle(), 1, &tab);
		const auto review = MAKELPARAM((tab.left + tab.right) / 2, (tab.top + tab.bottom) / 2);
		auto& reviewPage = ribbon->GetPage(1);

		SetFocus(document->GetHandle());
		Click(ribbon->GetHandle(), review);
		Expect(ribbon->GetPagePopupVisible() && ribbon->GetActivePage().Get() == &reviewPage, "A tab click did not open the Review page");
		PressEscape();
		Expect(!ribbon->GetPagePopupVisible() && GetFocus() == document->GetHandle(), "Escape did not dismiss the temporary page");

		Click(ribbon->GetHandle(), review);
		Expect(ribbon->GetPagePopupVisible(), "A second tab click did not open the Review page");
		PostMessageW(document->GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, 0);
		PostMessageW(document->GetHandle(), WM_LBUTTONUP, 0, 0);
		ProcessMessages();
		Expect(!ribbon->GetPagePopupVisible(), "A click outside did not dismiss the temporary page");

		Click(ribbon->GetHandle(), review);
		const auto entries = LogEntries(
			[this]
			{
				TypeKeyTips(L"ra");
			});
		Expect(entries == 1 && LoggedDetails == L"Proof approved" && !ribbon->GetPagePopupVisible(),
			"Approve proof on the temporary page did not close the page and run once");

		BYTE keys[256]{};
		GetKeyboardState(keys);
		const auto control = keys[VK_CONTROL];
		keys[VK_CONTROL] = 0x80;
		SetKeyboardState(keys);
		SetFocus(document->GetHandle());
		PostMessageW(document->GetHandle(), WM_KEYDOWN, VK_F1, 0x003B0001);
		PostMessageW(document->GetHandle(), WM_KEYUP, VK_F1, 0xC03B0001);
		ProcessMessages();
		keys[VK_CONTROL] = control;
		SetKeyboardState(keys);
		Expect(!ribbon->Minimized, "Ctrl+F1 did not restore the ribbon");
		ClickOption(option);
		Expect(!ribbon->Minimized && LoggedDetails == L"Ribbon expanded", "Clearing the option did not keep the ribbon expanded");
	}
};
