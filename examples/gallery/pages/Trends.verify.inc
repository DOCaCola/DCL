class TTrendsPageCheck final : public TTrendsPage
{
public:
	using TTrendsPage::TTrendsPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TTrendGraph>("Graph").Rendering == TTrendRendering::Aliased;
	}
};
