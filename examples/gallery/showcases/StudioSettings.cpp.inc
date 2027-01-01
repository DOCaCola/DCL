class TStudioSettingsDialog final : public TShowcaseWindow
{
public:
	using TShowcaseWindow::TShowcaseWindow;
	DclForm_StudioSettings::Fields FormFields;

	bool Modal() const override
	{
		return true;
	}

	void Configure(TStudioSession& session) override
	{
		settings = &session.Settings;
		FormFields.Field_Accept.Get()->GetOnClick().BindRuntime(*this,
			[this](TComponent&)
			{
				Accept();
			});
	}

	void Opened() override
	{
		Name().Text = settings->DisplayName;
		Totals().Checked = settings->ShowTotals;
		Alerts().Checked = settings->CapacityAlert;
		Message().Visible = false;
		SelectPage(0);
	}

	void VerifyExample() override
	{
		Name().Text = L"   ";
		Accept();
		Require(!Message().GetCaption().empty(), "Missing settings validation");
		SelectPage(1);
		Alerts().Checked = false;
		Name().Text = L"Verification operator";
		Accept();
		Require(settings->DisplayName == L"Verification operator" && !settings->CapacityAlert, "Settings were not accepted");
	}

private:
	void SelectPage(size_t i)
	{
		auto& pages = *FormFields.Field_Pages.Get();
		pages.SetActivePage(TComponentRef<TTabSheet>(pages.GetPage(i)));
	}

	TStudioSettings* settings{};

	TTextEdit& Name()
	{
		return *GetFormComponent<TTextEdit>(*this, "Pages.General.Profile.UserName").Get();
	}

	TLabel& Message()
	{
		return *GetFormComponent<TLabel>(*this, "Pages.General.Validation").Get();
	}

	TCheckBox& Totals()
	{
		return *GetFormComponent<TCheckBox>(*this, "Pages.General.Profile.Remember").Get();
	}

	TCheckBox& Alerts()
	{
		return *GetFormComponent<TCheckBox>(*this, "Pages.Alerts.NotificationGroup.Alert").Get();
	}

	void Accept()
	{
		const auto name = Name().GetEditText();
		auto begin = name.find_first_not_of(L" \t\r\n");
		if (begin == name.npos)
		{
			SelectPage(0);
			Message().Visible = true;
			Message().Caption = L"Enter a display name to save these settings.";
			SetFocus(Name().GetHandle());
			return;
		}
		*settings = { name.substr(begin, name.find_last_not_of(L" \t\r\n") - begin + 1), Totals().Checked, Alerts().Checked };
		FinishModal(TModalResult::Accepted);
	}
};
