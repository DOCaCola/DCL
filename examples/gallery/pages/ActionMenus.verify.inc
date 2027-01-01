class TActionMenusPageCheck final : public TActionMenusPage
{
public:
	using TActionMenusPage::TActionMenusPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TActionManager>("Manager").ColorMap.Get() == &Demo<TTwilightColorMap>("Twilight");
	}

	void VerifyExample() override
	{
		auto window = BuildWindow();
		window->Realize();
		if (!FindWindowExW(window->GetHandle(), nullptr, nullptr, nullptr))
			throw std::logic_error("Missing action menu bar");
		VerifyShortcutHints();
	}

	// Pointing at Save draft gives the bar that command's hint. The option takes the shortcut out of the short part and puts it back.
	void VerifyShortcutHints()
	{
		auto& bar = Demo<TActionToolBar>("Bar");
		const auto item = bar.GetItemRect(bar.ActionBar.Get()->GetItem(0));
		SendMessageW(bar.GetHandle(), WM_MOUSEMOVE, 0, MAKELPARAM((item.left + item.right) / 2, (item.top + item.bottom) / 2));
		const auto option = Control<TCheckBox>("Views.Example.Options.HintShortCuts").GetHandle();
		const auto expectHint = [&bar](const wchar_t* hint, const char* failure)
		{
			if (bar.Hint != hint)
				throw std::logic_error(failure);
		};
		expectHint(L"Save draft (Ctrl+Shift+S)|Keep the article as a draft", "The Save draft hint does not show its shortcut");
		SendMessageW(option, BM_CLICK, 0, 0);
		expectHint(L"Save draft|Keep the article as a draft", "Turning off Shortcuts in hints kept the shortcut");
		if (LoggedDetails != L"Hints without shortcuts")
			throw std::logic_error("Turning off Shortcuts in hints was not logged");
		SendMessageW(option, BM_CLICK, 0, 0);
		expectHint(L"Save draft (Ctrl+Shift+S)|Keep the article as a draft", "Shortcuts in hints did not restore the shortcut");
		SendMessageW(bar.GetHandle(), WM_MOUSELEAVE, 0, 0);
	}
};
