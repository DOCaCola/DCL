class TAnimationPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_Animation::Fields FormFields;

	void EnterPage() override
	{
		ShowClipFor(*Demo<TAnimate>("Frames").GetWindowDpi());
		ApplyIndicatorColor();
		Play(true);
	}

	void LeavePage() override
	{
		Play(false);
	}

	void PresentationChanged(const TPresentationChange& change) override
	{
		TExamplePage::PresentationChanged(change);
		if ((change.Flags & TPresentationChangeFlags::Colors) != TPresentationChangeFlags::None)
			ApplyIndicatorColor();
	}

	void Handle_OptionClick(TComponent& sender)
	{
		const bool enabled = OptionChecked();
		for (auto* name : indicators)
			Demo<TActivityIndicator>(name).IndicatorSize = enabled ? TActivityIndicatorSize::XLarge : TActivityIndicatorSize::Large;
		Log(sender, L"OnClick", enabled ? L"Extra large indicators on" : L"Extra large indicators off");
	}

	// Moving the window to a monitor with another scale resizes the control, so the page swaps in the clip drawn for the
	// new scale and the frames stay sharp.
	void Handle_FramesDpiChanged(TComponent& sender, TDpi, TDpi dpi)
	{
		ShowClipFor(dpi);
		Log(sender, L"OnDpiChanged", std::format(L"{} at {} DPI", Demo<TLabel>("ClipLabel").GetCaption(), dpi.Value));
	}

	void Handle_PlayPauseClick(TComponent& s)
	{
		const bool playing = !Demo<TAnimate>("Frames").Active;
		Demo<TAnimate>("Frames").Active = playing;
		ShowClipState();
		Log(s, L"OnClick", playing ? L"Clip playing" : L"Clip paused");
	}

private:
	static constexpr std::array indicators{ "Dots", "Sector", "Ring" };

	// The Gallery's AVI resources hold the press run drawn for these display scales.
	struct TClip
	{
		int Percent, ResID;
	};

	static constexpr std::array<TClip, 4> clips{ { { 100, 201 }, { 125, 202 }, { 150, 203 }, { 200, 204 } } };

	// Picks the largest clip that fits the control at this scale. The control centers it between two drawn scales.
	void ShowClipFor(TDpi dpi)
	{
		const int percent = MulDiv(dpi.Value, 100, 96);
		TClip chosen = clips[0];
		for (const auto& clip : clips)
		{
			if (clip.Percent <= percent)
				chosen = clip;
		}
		Demo<TAnimate>("Frames").ResID = chosen.ResID;
		Demo<TLabel>("ClipLabel").Caption = std::format(L"Press run, drawn for {}%", chosen.Percent);
	}

	void Play(bool running)
	{
		Demo<TAnimate>("Frames").Active = running;
		for (auto* name : indicators)
			Demo<TActivityIndicator>(name).Animate = running;
		ShowClipState();
	}

	void ShowClipState()
	{
		const bool playing = Demo<TAnimate>("Frames").Active;
		Demo<TButton>("Play").Caption = playing ? L"Pause clip" : L"Play clip";
		Demo<TLabel>("ClipState").Caption = playing ? L"The clip loops while the page is open." : L"The clip is paused.";
	}

	void ApplyIndicatorColor()
	{
		const auto color = TApplication(GetContext()).IsDarkModeEnabled() ? TActivityIndicatorColor::White : TActivityIndicatorColor::Black;
		for (auto* name : indicators)
			Demo<TActivityIndicator>(name).IndicatorColor = color;
	}
};
