class TAppSamplesPage final : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_AppSamples::Fields FormFields;

	bool HasOptions() const override
	{
		return false;
	}

	// Each button carries the name of the sample it opens. The Gallery window loads a sample on its first launch and keeps
	// it, so launching it again brings the same window to the front. The settings dialog is modal.
	void Handle_SampleClick(TComponent& sender)
	{
		Log(sender, L"OnClick", std::format(L"Open {}", static_cast<TButton&>(sender).GetCaption()));
		OpenSample(sender.GetName());
	}
};
