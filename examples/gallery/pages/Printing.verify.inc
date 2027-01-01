class TPrintingPageCheck final : public TPrintingPage
{
public:
	using TPrintingPage::TPrintingPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TPrintDialog>("Settings").Copies == 2;
	}
};
