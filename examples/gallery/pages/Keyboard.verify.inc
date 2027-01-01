class TKeyboardPageCheck final : public TKeyboardPage
{
public:
	using TKeyboardPage::TKeyboardPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TTouchKeyboard>("Keys").Layout == TTouchKeyboardLayout::NumPad;
	}

	void VerifyExample() override
	{
		const HWND keys = Demo<TTouchKeyboard>("Keys").GetHandle();
		RECT client{};
		GetClientRect(keys, &client);
		// The middle of the standard layout is a letter key.
		const LPARAM middle = MAKELPARAM(client.right / 2, client.bottom / 2);
		for (const auto& [path, name] : { std::pair{ "Entry.Input", L"Proof label" }, { "Entry.Copies", L"Copies" } })
		{
			const HWND field = Demo<TWinControl>(path).GetHandle();
			SetFocus(field);
			SendMessageW(keys, WM_LBUTTONDOWN, MK_LBUTTON, middle);
			SendMessageW(keys, WM_LBUTTONUP, 0, middle);
			const HWND focus = GetFocus();
			if ((focus != field && !IsChild(field, focus)) || Control<TLabel>("Views.Example.Options.FocusField").Caption != name)
				throw std::logic_error("A touch keyboard key took the focus from the field it types into");
		}
		SetFocus(Demo<TTextEdit>("Entry.Input").GetHandle());
	}
};
