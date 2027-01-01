class TKeyboardPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_Keyboard::Fields FormFields;

	void EnterPage() override
	{
		auto& input = Demo<TTextEdit>("Entry.Input");
		SetFocus(input.GetHandle());
		const auto end = input.GetEditText().size();
		input.SetSelection({ end, end });
	}

	void Handle_OptionClick(TComponent& sender)
	{
		const bool enabled = OptionChecked();
		Demo<TTouchKeyboard>("Keys").Layout = enabled ? TTouchKeyboardLayout::NumPad : TTouchKeyboardLayout::Standard;
		Log(sender, L"OnClick", enabled ? L"Numeric keypad on" : L"Numeric keypad off");
	}

	void Handle_InputEdited(TComponent& s)
	{
		Log(s, L"OnEditChange", Demo<TTextEdit>("Entry.Input").GetEditText());
	}

	void Handle_CopiesChanged(TComponent& sender)
	{
		Log(sender, L"OnValueChanged", static_cast<TNumericUpDown&>(sender).GetEditText());
	}

	void Handle_FieldEntered(TComponent& sender)
	{
		const std::wstring field = sender.GetName() == "Input" ? L"Proof label" : L"Copies";
		Control<TLabel>("Views.Example.Options.FocusField").Caption = field;
		Log(sender, L"OnEnter", L"Keys type into " + field);
	}
};
