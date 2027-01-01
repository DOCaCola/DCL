class TPagesTabsPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_PagesTabs::Fields FormFields;

	void ConfigureExample() override
	{
		authoredPages = Demo<TPageControl>("Notebook").GetPageCount();
	}

	void Handle_OptionClick(TComponent& sender)
	{
		const bool enabled = OptionChecked();
		auto& tabs = Demo<TPageControl>("Notebook");
		tabs.SetActivePage(TComponentRef<TTabSheet>(tabs.GetPage(enabled ? 1 : 0)));
		Log(sender, L"OnClick", enabled ? L"History selected" : L"Overview selected");
	}

	void Handle_PageChanged(TComponent& sender)
	{
		auto& pages = static_cast<TPageControl&>(sender);
		if (auto page = pages.GetActivePage())
		{
			Control<TCheckBox>("Views.Example.Options.Option").Checked = page.Get() == &pages.GetPage(1);
			Log(sender, L"OnPageChange", page.Get()->GetCaption());
		}
	}

	void Handle_QueueChanged(TComponent& sender)
	{
		static constexpr std::wstring_view stories[][2] = { { L"Cover story: The harbour at dusk", L"Interview: the last ferry captain" },
			{ L"Feature: Island light", L"Column: Notes from the quay" }, { L"Map: The coastal path", L"Review: Night ferry" } };
		const auto& queue = static_cast<TTabControl&>(sender);
		const auto index = queue.GetTabIndex();
		Demo<TListBox>("QueuePane.QueueItems").SetItems(stories[index], TIndexSet{});
		Log(sender, L"OnChange", queue.GetTabs().GetItem(index));
	}

	// AddPage appends, so the drafts added here always follow the pages stored in the form.
	void Handle_AddTabsClick(TComponent& sender)
	{
		auto& notebook = Demo<TPageControl>("Notebook");
		for (int added = 0; added < 2; ++added)
		{
			const auto draft = notebook.GetPageCount() - authoredPages + 1;
			auto& page = notebook.AddPage(std::format(L"Draft {}", draft));
			auto& note = page.Create<TLabel>();
			note.Caption =
				std::format(L"Draft {} was added from code with AddPage. Remove two tabs erases the last two drafts with ErasePage.", draft);
			note.WordWrap = true;
			note.AutoSize = true;
			note.Parent = &page;
			note.SetGeometry(TChildGeometry{ { 12, 12 }, 330, 40 });
			auto& saved = page.Create<TCheckBox>();
			saved.Caption = L"Draft saved";
			saved.Parent = &page;
			saved.SetGeometry(TChildGeometry{ { 12, 64 }, 160, 24 });
			draftSaved.emplace_back(saved);
		}
		Control<TButton>("Views.Example.Options.RemoveTabs").Enabled = true;
		Log(sender, L"OnClick", std::format(L"Added two drafts, {} pages", notebook.GetPageCount()));
	}

	void Handle_RemoveTabsClick(TComponent& sender)
	{
		auto& notebook = Demo<TPageControl>("Notebook");
		for (int removed = 0; removed < 2; ++removed)
		{
			notebook.ErasePage(notebook.GetPage(notebook.GetPageCount() - 1));
			draftSaved.pop_back();
		}
		Control<TButton>("Views.Example.Options.RemoveTabs").Enabled = notebook.GetPageCount() > authoredPages;
		Log(sender, L"OnClick", std::format(L"Removed two drafts, {} pages", notebook.GetPageCount()));
	}

	// OnPageChanging runs before the user leaves the shown page with the mouse, the keyboard or accessibility tools.
	// Setting allow to false keeps the page and the focus where they are. The option binds and clears the handler.
	void Handle_ConfirmDraftsClick(TComponent& sender)
	{
		auto& changing = Demo<TPageControl>("Notebook").GetOnPageChanging();
		const bool confirm = static_cast<TCheckBox&>(sender).Checked;
		if (confirm)
		{
			changing.BindRuntime(*this,
				[this](TComponent& pages, bool& allow)
				{
					KeepUnsavedDraft(static_cast<TPageControl&>(pages), allow);
				});
		}
		else
		{
			changing.Clear();
		}
		Log(sender, L"OnClick", confirm ? L"Unsaved drafts stay open" : L"Pages change freely");
	}

	void KeepUnsavedDraft(TPageControl& notebook, bool& allow)
	{
		const auto shown = notebook.GetActivePage();
		for (std::size_t draft = 0; draft < draftSaved.size(); ++draft)
		{
			if (shown.Get() == &notebook.GetPage(authoredPages + draft) && !draftSaved[draft].Get()->Checked)
			{
				allow = false;
				Log(notebook, L"OnPageChanging", std::format(L"{} is not saved and stays open", shown.Get()->GetCaption()));
			}
		}
	}

	// TabVisible removes the header only. The sheet keeps its controls, and code can still show it. Hiding the shown
	// header moves to the next visible page, or to the previous one at the end.
	void Handle_HideHistoryClick(TComponent& sender)
	{
		const bool hide = static_cast<TCheckBox&>(sender).Checked;
		Demo<TTabSheet>("Notebook.History").TabVisible = !hide;
		Log(sender, L"OnClick", hide ? L"History tab hidden" : L"History tab shown");
	}

protected:
	std::size_t authoredPages = 0;
	std::vector<TComponentRef<TCheckBox>> draftSaved;
};
