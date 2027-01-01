class TAnimationPageCheck final : public TAnimationPage
{
public:
	using TAnimationPage::TAnimationPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TActivityIndicator>("Dots").IndicatorSize == TActivityIndicatorSize::XLarge;
	}

	void VerifyExample() override
	{
		auto& clip = Demo<TAnimate>("Frames");
		auto& play = Demo<TButton>("Play");
		if (!clip.Active || !Demo<TActivityIndicator>("Ring").Animate)
			throw std::logic_error("Opening the page did not start the animation");
		// The width of each clip is in its AVI main header. The page shows the widest clip the control can hold.
		const auto clipWidth = [](int id)
		{
			const auto resource = FindResourceW(nullptr, MAKEINTRESOURCEW(id), L"AVI");
			const auto data = static_cast<const BYTE*>(LockResource(LoadResource(nullptr, resource)));
			return static_cast<int>(*reinterpret_cast<const DWORD*>(data + 64));
		};
		RECT client{};
		GetClientRect(clip.GetHandle(), &client);
		const int id = clip.ResID;
		if (id < 201 || id > 204 || clipWidth(id) > client.right || (id < 204 && clipWidth(id + 1) <= client.right))
			throw std::logic_error("The page did not show the widest clip drawn for the window's scale");
		SendMessageW(play.GetHandle(), BM_CLICK, 0, 0);
		if (clip.Active || play.Caption != L"Play clip")
			throw std::logic_error("Pause clip did not pause the clip");
		SendMessageW(play.GetHandle(), BM_CLICK, 0, 0);
		if (!clip.Active || play.Caption != L"Pause clip")
			throw std::logic_error("Play clip did not resume the clip");
	}
};
