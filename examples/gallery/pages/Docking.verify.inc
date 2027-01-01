class TDockingPageCheck final : public TDockingPage
{
public:
	using TDockingPage::TDockingPage;

protected:
	bool OptionApplied() override
	{
		return tabbed;
	}
};
