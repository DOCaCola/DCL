class TButtonsPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_Buttons::Fields FormFields;
	void Handle_OptionClick(TComponent&);
	void Handle_CommandClick(TComponent&);
	void Handle_StateClick(TComponent&);
	void Handle_AlignClick(TComponent&);
	void Handle_ExportClick(TComponent&);
	void Handle_ExportDropDown(TComponent&);
	void Handle_FormatClick(TComponent&);
	void Handle_PortalClick(TComponent&);
	void Handle_ElevateClick(TComponent&);

private:
	unsigned runs = 0;
	std::wstring exportFormat = L"PDF document";
};

void TButtonsPage::Handle_CommandClick(TComponent& sender)
{
	++runs;
	const auto text = std::format(L"Completed {} {}", runs, runs == 1 ? L"run" : L"runs");
	Demo<TLabel>("Result").Caption = text;
	Log(sender, L"OnClick", text);
}

void TButtonsPage::Handle_StateClick(TComponent& sender)
{
	if (const auto* check = dynamic_cast<TCheckBox*>(&sender))
	{
		constexpr const wchar_t* stateNames[] = { L"Unchecked", L"Checked", L"Partly checked" };
		Log(sender, L"OnClick", stateNames[static_cast<int>(check->GetState())]);
	}
	else
		Log(sender, L"OnClick", static_cast<TRadioButton&>(sender).GetChecked() ? L"Selected" : L"Cleared");
}

void TButtonsPage::Handle_AlignClick(TComponent& sender)
{
	Log(sender, L"OnClick", static_cast<TSpeedButton&>(sender).GetHint());
}

void TButtonsPage::Handle_OptionClick(TComponent& sender)
{
	auto& controls = Control<TPanel>("Views.Example.Demo");
	controls.Enabled = !OptionChecked();
	Log(sender, L"OnClick", controls.Enabled ? L"Controls enabled" : L"Controls disabled");
}

void TButtonsPage::Handle_ExportClick(TComponent& sender)
{
	const auto text = L"Exported as " + exportFormat;
	Demo<TLabel>("Result").Caption = text;
	Log(sender, L"OnClick", text);
}

void TButtonsPage::Handle_ExportDropDown(TComponent& sender)
{
	Log(sender, L"OnDropDownClick", L"Format menu opened");
}

// A format from the menu becomes the button's export format and runs the export at once.
void TButtonsPage::Handle_FormatClick(TComponent& sender)
{
	auto& item = static_cast<TMenuItem&>(sender);
	item.Checked = true;
	exportFormat = item.GetCaption();
	std::erase(exportFormat, L'&');
	Handle_ExportClick(Demo<TButton>("Export"));
}

// A command link shows its caption as a command and CommandLinkHint as a note below it.
void TButtonsPage::Handle_PortalClick(TComponent& sender)
{
	const auto text = std::wstring(L"Published to the press portal");
	Demo<TLabel>("Result").Caption = text;
	Log(sender, L"OnClick", text);
}

// ElevationRequired shows the Windows shield in place of the button image. It is only a cue: the click handler is
// responsible for an operation that needs administrator rights.
void TButtonsPage::Handle_ElevateClick(TComponent& sender)
{
	const bool elevated = static_cast<TCheckBox&>(sender).Checked;
	Demo<TButton>("Publish").ElevationRequired = elevated;
	Demo<TButton>("Portal").ElevationRequired = elevated;
	Log(sender, L"OnClick", elevated ? L"Publishing shows the shield" : L"Publishing needs no shield");
}
