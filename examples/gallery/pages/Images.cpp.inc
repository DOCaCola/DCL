class TImagesPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_Images::Fields FormFields;

	void ConfigureExample() override
	{
		Select();
	}

	void Handle_OptionClick(TComponent& sender)
	{
		const bool enabled = OptionChecked();
		Demo<TImage>("Print").Stretch = enabled;
		Log(sender, L"OnClick", enabled ? L"Enlarge image on" : L"Enlarge image off");
	}

	static constexpr std::array titles{ L"Harbour at dusk", L"Alpine lake", L"Botanical study", L"Bauhaus composition" };
	std::size_t current = 0;

	void Select()
	{
		auto designs = Demo<TImageList>("Designs").GetImages();
		const auto& asset = designs.GetAsset(current);
		Demo<TImage>("Print").Picture = TImageCollection(std::span(&asset, 1));
		Demo<TLabel>("Caption").Caption = std::format(L"{}  ({} of {})", titles[current], current + 1, titles.size());
	}

	void Handle_NextPrintClick(TComponent& s)
	{
		current = (current + 1) % titles.size();
		Select();
		Log(s, L"OnClick", titles[current]);
	}
};
