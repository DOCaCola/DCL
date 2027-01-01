class TPrintingPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_Printing::Fields FormFields;

	void Handle_OptionClick(TComponent& sender)
	{
		const bool enabled = OptionChecked();
		Demo<TPrintDialog>("Settings").Copies = enabled ? 2 : 1;
		Demo<TLabel>("Summary").Caption = enabled ? L"Two proof copies" : L"One proof copy";
		Log(sender, L"OnClick", enabled ? L"Two copies on" : L"Two copies off");
	}

	void Open(TComponent& sender, TCommonDialog& dialog)
	{
		if (dialog.Execute(HostForm()))
			Log(sender, L"OnClick", L"Settings accepted");
	}

	void Handle_PrintSettingsClick(TComponent& s)
	{
		Open(s, Demo<TPrintDialog>("Settings"));
	}

	void Handle_PageSetupClick(TComponent& s)
	{
		Open(s, Demo<TPageSetupDialog>("Margins"));
	}

	void Handle_PrinterSetupClick(TComponent& s)
	{
		Open(s, Demo<TPrinterSetupDialog>("Device"));
	}
};
