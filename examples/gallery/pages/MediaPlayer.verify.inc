class TMediaPlayerPageCheck final : public TMediaPlayerPage
{
public:
	using TMediaPlayerPage::TMediaPlayerPage;

protected:
	bool OptionApplied() override
	{
		return Demo<TMediaPlayer>("Player").TimeFormat == TMediaTimeFormat::Frames;
	}

	// The clip opens as video with one track. In frames, a click on Step moves the position by one frame.
	void VerifyExample() override
	{
		auto& player = Demo<TMediaPlayer>("Player");
		const auto capabilities = player.Capabilities;
		if (!player.DeviceID || !capabilities.CanPlay || !capabilities.CanStep || !capabilities.UsesWindow || capabilities.CanRecord)
			throw std::logic_error(std::format("The press clip did not open as video (error {})", player.Error));
		if (!Demo<TLabel>("CanStep").Caption.starts_with(L"\u2713") || !Demo<TLabel>("CanRecord").Caption.starts_with(L"\u2013"))
			throw std::logic_error("The capability list does not match the device");
		ToggleOption();
		const auto frames = player.TrackLength[1];
		if (player.Tracks != 1 || frames < 2 || frames != player.Length ||
			Demo<TLabel>("Length").Caption != std::format(L"1 track, {} frames", frames))
			throw std::logic_error("The track length in frames is not shown");
		const auto before = player.Position;
		RECT client{};
		GetClientRect(player.GetHandle(), &client);
		// Step is the fifth of the six visible buttons, which share the width equally.
		const auto step = MAKELPARAM(client.right * 9 / 12, client.bottom / 2);
		SendMessageW(player.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, step);
		SendMessageW(player.GetHandle(), WM_LBUTTONUP, 0, step);
		if (player.Position != before + 1 || LoggedDetails != std::format(L"Step at {} frames", before + 1))
			throw std::logic_error("Step did not move the clip by one frame");
		ToggleOption();
		player.Position = 0;
	}
};
