class TDispatchPageCheck final : public TDispatchPage
{
public:
	using TDispatchPage::TDispatchPage;

protected:
	bool OptionApplied() override
	{
		return pages == 60;
	}
};
