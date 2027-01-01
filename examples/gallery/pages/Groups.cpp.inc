class TGroupsPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_Groups::Fields FormFields;

	void Handle_OptionClick(TComponent& sender)
	{
		const bool enabled = OptionChecked();
		Demo<TCategoryPanel>("Categories.Notifications").Collapsed = enabled;
		Log(sender, L"OnClick", enabled ? L"Notifications collapsed" : L"Notifications expanded");
	}

	void Handle_Changed(TComponent& sender)
	{
		auto& check = static_cast<TCheckBox&>(sender);
		Log(sender, L"OnClick", check.Checked ? L"Enabled" : L"Disabled");
	}

	void Handle_ActionClicked(TComponent& sender, int index)
	{
		Log(sender, L"OnButtonClicked", static_cast<TButtonGroup&>(sender).GetItem(index).GetCaption());
	}
};
