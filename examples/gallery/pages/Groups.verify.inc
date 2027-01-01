class TGroupsPageCheck final : public TGroupsPage
{
public:
	using TGroupsPage::TGroupsPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TCategoryPanel>("Categories.Notifications").Collapsed;
	}
};
