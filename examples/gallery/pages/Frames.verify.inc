class TFramesPageCheck final : public TFramesPage
{
public:
	using TFramesPage::TFramesPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TTextEdit>("Reviewer.ContactName").ReadOnly;
	}
};
