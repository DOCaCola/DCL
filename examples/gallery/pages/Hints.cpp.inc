class THintsPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_Hints::Fields FormFields;

	void ConfigureExample() override
	{
		Demo<TBalloonHint>("Help").Style = TBalloonHintStyle::Balloon;
	}

	void Handle_OptionClick(TComponent& sender)
	{
		const bool enabled = OptionChecked();
		Demo<TBalloonHint>("Help").Style = enabled ? TBalloonHintStyle::Standard : TBalloonHintStyle::Balloon;
		Log(sender, L"OnClick", enabled ? L"Standard tip" : L"Balloon tip");
	}

	void Handle_PreviewBalloonClick(TComponent& sender)
	{
		Demo<TBalloonHint>("Help").ShowHint(Demo<TButton>("Preview"), L"Export folder", L"The exported document will be saved here.", 0);
		Log(sender, L"OnClick", L"Showing anchored hint");
	}
};
