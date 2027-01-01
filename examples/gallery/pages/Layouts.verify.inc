class TLayoutsPageCheck final : public TLayoutsPage
{
public:
	using TLayoutsPage::TLayoutsPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TFlowPanel>("Deck.Topics.Flow").FlowStyle == TFlowStyle::RightLeftTopBottom;
	}
};
