class TValueEditorPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_ValueEditor::Fields FormFields;

	void ConfigureExample() override
	{
		Demo<TValueListEditor>("Profile").KeyOptions = 0;
	}

	void Handle_OptionClick(TComponent& sender)
	{
		const bool enabled = OptionChecked();
		Demo<TValueListEditor>("Profile").KeyOptions = enabled ? static_cast<TValueKeyOptions>(TValueKeyOption::Edit) : 0;
		Log(sender, L"OnClick", enabled ? L"Keys editable" : L"Fixed keys");
	}

	void Handle_Validate(TComponent& sender, TValueValidateArgs& value)
	{
		value.Allow = !value.Value.empty();
		Log(sender, L"OnValidate", value.Allow ? value.Key + L" = " + value.Value : L"A value is required");
	}
};
