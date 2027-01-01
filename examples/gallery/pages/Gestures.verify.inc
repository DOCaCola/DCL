class TGesturesPageCheck final : public TGesturesPage
{
public:
	using TGesturesPage::TGesturesPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TGesturePreview>("Preview").Animate;
	}

	// The studio set arrives once, a drawn stroke becomes a custom gesture, and sharing adds only that new gesture to the studio library.
	void VerifyExample() override
	{
		const auto expect = [](bool ok, const char* failure)
		{
			if (!ok)
				throw std::logic_error(failure);
		};
		auto& mine = Demo<TGestureManager>("Manager");
		auto& studio = Demo<TGestureManager>("StudioManager");
		const auto studioSet = studio.CustomGestures;
		const auto click = [this](std::string_view button)
		{
			SendMessageW(Demo<TButton>(button).GetHandle(), BM_CLICK, 0, 0);
		};
		expect(mine.CustomGestures.GetCount() == 0 && studioSet.GetCount() == 3, "The gesture libraries do not start with the stored sets");
		click("GetStudio");
		expect(mine.CustomGestures == studioSet && Demo<TGestureListView>("List").SelectedGestureID == -101 &&
				LoggedDetails == L"3 added, 0 already present",
			"Add studio gestures did not import the studio set");
		click("GetStudio");
		expect(mine.CustomGestures == studioSet && LoggedDetails == L"0 added, 3 already present",
			"A second import did not skip the identical gestures");

		const auto recorder = Demo<TGestureRecorder>("Recorder").GetHandle();
		SendMessageW(recorder, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(12, 60));
		for (const auto [x, y] : { std::pair{ 40, 20 }, { 70, 60 }, { 100, 20 } })
			SendMessageW(recorder, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(x, y));
		SendMessageW(recorder, WM_LBUTTONUP, 0, MAKELPARAM(130, 60));
		expect(mine.CustomGestures.GetCount() == 4 && LoggedDetails == L"5 points", "Drawing on the recorder did not add a custom gesture");
		click("ShareMine");
		expect(studio.CustomGestures.GetCount() == 4 && studio.CustomGestures.GetValues()[3] == mine.CustomGestures.GetValues()[3] &&
				Demo<TGestureListView>("StudioList").SelectedGestureID == mine.CustomGestures.GetValues()[3].GestureID &&
				LoggedDetails == L"1 added, 3 already present",
			"Share my gestures did not add the drawn gesture to the studio library");
		mine.CustomGestures = TGestureDefinitions{};
		studio.CustomGestures = studioSet;
	}
};
