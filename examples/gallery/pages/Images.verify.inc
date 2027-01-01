class TImagesPageCheck final : public TImagesPage
{
public:
	using TImagesPage::TImagesPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TImage>("Print").Stretch;
	}
};
