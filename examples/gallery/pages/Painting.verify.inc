class TPaintingPageCheck final : public TPaintingPage
{
public:
	using TPaintingPage::TPaintingPage;

protected:
	bool OptionApplied() override
	{
		return cross;
	}
};
