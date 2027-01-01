class TPagesTabsPageCheck final : public TPagesTabsPage
{
public:
	using TPagesTabsPage::TPagesTabsPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TPageControl>("Notebook").GetActivePage().Get() == &Demo<TPageControl>("Notebook").GetPage(1);
	}

	void VerifyExample() override
	{
		const auto expect = [](bool ok, const char* failure)
		{
			if (!ok)
				throw std::logic_error(failure);
		};
		auto& notebook = Demo<TPageControl>("Notebook");
		const auto tabs = notebook.GetHandle();
		for (int index : { 0, 1 })
		{
			TCITEMW item{};
			item.mask = TCIF_IMAGE;
			expect(TabCtrl_GetItem(tabs, index, &item) && item.iImage == index, "Notebook tab shows no image");
		}

		// Add two tabs appends two drafts, Remove two tabs erases them again and keeps the stored pages.
		const auto addTabs = Control<TButton>("Views.Example.Options.AddTabs").GetHandle();
		const auto removeTabs = Control<TButton>("Views.Example.Options.RemoveTabs").GetHandle();
		const auto stored = notebook.GetPageCount();
		const auto pageCount = [&](std::size_t expected)
		{
			return notebook.GetPageCount() == expected && TabCtrl_GetItemCount(tabs) == static_cast<int>(expected);
		};
		expect(IsWindowEnabled(addTabs) && !IsWindowEnabled(removeTabs), "Remove two tabs is enabled without drafts");
		SendMessageW(addTabs, BM_CLICK, 0, 0);
		expect(pageCount(stored + 2) && notebook.GetPage(stored + 1).Caption == L"Draft 2" && IsWindowEnabled(removeTabs),
			"Add two tabs did not append two drafts");
		// Removing the shown draft moves the selection to a remaining page.
		notebook.SetActivePage(TComponentRef<TTabSheet>(notebook.GetPage(stored + 1)));
		SendMessageW(removeTabs, BM_CLICK, 0, 0);
		expect(pageCount(stored) && IsWindowEnabled(addTabs) && !IsWindowEnabled(removeTabs), "Remove two tabs did not erase the drafts");
		const auto shownPage = notebook.GetActivePage();
		expect(shownPage && TabCtrl_GetCurSel(tabs) >= 0 && &notebook.GetPage(TabCtrl_GetCurSel(tabs)) == shownPage.Get(),
			"Removing the shown draft left no selected page");
		notebook.SetActivePage(TComponentRef<TTabSheet>(notebook.GetPage(0)));

		VerifyDraftConfirmation();
		VerifyHiddenTab();
	}

private:
	static void Expect(bool ok, const char* failure)
	{
		if (!ok)
			throw std::logic_error(failure);
	}

	void ClickButton(const char* name)
	{
		SendMessageW(Control<TButton>(std::format("Views.Example.Options.{}", name)).GetHandle(), BM_CLICK, 0, 0);
	}

	void ClickOption(const char* name)
	{
		SendMessageW(Control<TCheckBox>(std::format("Views.Example.Options.{}", name)).GetHandle(), BM_CLICK, 0, 0);
	}

	static void ClickHeader(HWND tabs, int index)
	{
		RECT header{};
		TabCtrl_GetItemRect(tabs, index, &header);
		const auto at = MAKELPARAM((header.left + header.right) / 2, (header.top + header.bottom) / 2);
		SendMessageW(tabs, WM_LBUTTONDOWN, MK_LBUTTON, at);
		SendMessageW(tabs, WM_LBUTTONUP, 0, at);
	}

	// Posts Ctrl+Tab to the focused control as the keyboard does and lets the application process it.
	void PressControlTab()
	{
		BYTE keys[256]{};
		GetKeyboardState(keys);
		const auto control = keys[VK_CONTROL];
		keys[VK_CONTROL] = 0x80;
		SetKeyboardState(keys);
		const auto focus = GetFocus();
		PostMessageW(focus, WM_KEYDOWN, VK_TAB, 1);
		PostMessageW(focus, WM_KEYUP, VK_TAB, 0xC0000001);
		TApplication(GetContext()).ProcessMessages();
		keys[VK_CONTROL] = control;
		SetKeyboardState(keys);
	}

	// With Confirm leaving a draft on, a header click, an arrow key on the strip and Ctrl+Tab keep an unsaved draft
	// and the focus, and each refusal is logged. Once Draft saved is checked, the same input leaves the draft.
	void VerifyDraftConfirmation()
	{
		auto& notebook = Demo<TPageControl>("Notebook");
		const auto tabs = notebook.GetHandle();
		ClickButton("AddTabs");
		ClickOption("ConfirmDrafts");
		auto& draft = notebook.GetPage(authoredPages);
		notebook.SetActivePage(TComponentRef<TTabSheet>(draft));
		const auto saved = draftSaved.front().Get()->GetHandle();
		const auto kept = [&](HWND focus)
		{
			return notebook.GetActivePage().Get() == &draft && TabCtrl_GetCurSel(tabs) == static_cast<int>(authoredPages) && GetFocus() == focus &&
				LoggedDetails == L"Draft 1 is not saved and stays open";
		};
		SetFocus(saved);
		LoggedDetails.clear();
		ClickHeader(tabs, 0);
		Expect(kept(saved), "A header click left the unsaved draft");
		LoggedDetails.clear();
		PressControlTab();
		Expect(kept(saved), "Ctrl+Tab left the unsaved draft");
		SetFocus(tabs);
		LoggedDetails.clear();
		SendMessageW(tabs, WM_KEYDOWN, VK_LEFT, 0);
		Expect(kept(tabs), "The Left key left the unsaved draft");

		SendMessageW(saved, BM_CLICK, 0, 0);
		PressControlTab();
		Expect(notebook.GetActivePage().Get() == &notebook.GetPage(authoredPages + 1) && LoggedDetails == L"Draft 2",
			"Ctrl+Tab did not leave the saved draft");
		notebook.SetActivePage(TComponentRef<TTabSheet>(draft));
		ClickHeader(tabs, 0);
		Expect(
			notebook.GetActivePage().Get() == &notebook.GetPage(0) && LoggedDetails == L"Overview", "A header click did not leave the saved draft");
		ClickOption("ConfirmDrafts");
		ClickButton("RemoveTabs");
	}

	// Hiding the shown History header moves to the next visible page, or back to Overview at the end of the strip. The
	// hidden sheet keeps its controls, and showing it again restores its header.
	void VerifyHiddenTab()
	{
		auto& notebook = Demo<TPageControl>("Notebook");
		const auto tabs = notebook.GetHandle();
		auto& history = Demo<TTabSheet>("Notebook.History");
		auto& topic = Demo<TLabel>("Notebook.History.Topic");
		const auto headers = [tabs](int count, int selected)
		{
			return TabCtrl_GetItemCount(tabs) == count && TabCtrl_GetCurSel(tabs) == selected;
		};
		const auto secondHeader = [tabs]
		{
			wchar_t text[32]{};
			TCITEMW item{};
			item.mask = TCIF_TEXT;
			item.pszText = text;
			item.cchTextMax = static_cast<int>(std::size(text));
			TabCtrl_GetItem(tabs, 1, &item);
			return std::wstring(text);
		};

		notebook.SetActivePage(TComponentRef<TTabSheet>(history));
		const auto topicWindow = topic.GetHandle();
		ClickOption("HideHistory");
		Expect(!history.TabVisible && notebook.GetActivePage().Get() == &notebook.GetPage(0) && headers(1, 0) && notebook.GetPageCount() == 2 &&
				LoggedDetails == L"History tab hidden",
			"Hiding the last header did not move back to Overview");
		Expect(topic.GetHandle() == topicWindow && IsWindow(topicWindow) && topic.Caption.starts_with(L"History lists"),
			"The hidden History sheet lost its controls");
		ClickOption("HideHistory");
		Expect(history.TabVisible && headers(2, 0) && secondHeader() == L"History", "Showing History did not restore its header");

		ClickButton("AddTabs");
		notebook.SetActivePage(TComponentRef<TTabSheet>(history));
		ClickOption("HideHistory");
		Expect(notebook.GetActivePage().Get() == &notebook.GetPage(2) && headers(3, 1) && secondHeader() == L"Draft 1",
			"Hiding History did not move on to the next header");
		ClickOption("HideHistory");
		Expect(headers(4, 2) && secondHeader() == L"History", "Showing History did not put its header back in place");
		ClickButton("RemoveTabs");
		notebook.SetActivePage(TComponentRef<TTabSheet>(notebook.GetPage(0)));
	}
};
