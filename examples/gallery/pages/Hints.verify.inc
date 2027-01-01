class THintsPageCheck final : public THintsPage
{
public:
	using THintsPage::THintsPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TBalloonHint>("Help").Style == TBalloonHintStyle::Standard;
	}

	void VerifyExample() override
	{
		if (!Demo<TTextEdit>("Folder").GetShowHint())
			throw std::logic_error("The export-folder field must show its own hover hint");
	}
};
