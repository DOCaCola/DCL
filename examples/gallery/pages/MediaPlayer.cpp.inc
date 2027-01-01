class TMediaPlayerPage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;
	DclForm_MediaPlayer::Fields FormFields;

	// The clip is the Gallery's own press animation, written to the temporary folder because the media device opens files.
	void EnterPage() override
	{
		auto& player = Demo<TMediaPlayer>("Player");
		player.DeviceType = TMediaDeviceType::AVIVideo;
		player.FileName = WritePressClip().native();
		player.Open();
		ShowCapabilities();
		ShowTrack();
		Demo<TTimer>("Clock").Enabled = true;
	}

	void LeavePage() override
	{
		Demo<TTimer>("Clock").Enabled = false;
		Demo<TMediaPlayer>("Player").Close();
	}

	// TimeFormat sets the unit of every length and position the device reports.
	void Handle_OptionClick(TComponent& sender)
	{
		const bool frames = OptionChecked();
		Demo<TMediaPlayer>("Player").TimeFormat = frames ? TMediaTimeFormat::Frames : TMediaTimeFormat::Milliseconds;
		ShowTrack();
		Log(sender, L"OnClick", frames ? L"Lengths in frames" : L"Lengths in milliseconds");
	}

	void Handle_AutoRewindClick(TComponent& sender)
	{
		const bool rewind = static_cast<TCheckBox&>(sender).Checked;
		Demo<TMediaPlayer>("Player").AutoRewind = rewind;
		Log(sender, L"OnClick", rewind ? L"Play starts from the beginning at the end" : L"Play continues from the position");
	}

	void Handle_PlayerPostClick(TComponent& sender, TMediaButton button)
	{
		static constexpr std::array names{ L"Play", L"Pause", L"Stop", L"Next", L"Prev", L"Step", L"Back", L"Record", L"Eject" };
		ShowTrack();
		Log(sender, L"OnPostClick", std::format(L"{} at {}", names[static_cast<std::size_t>(button)], PositionText()));
	}

	void Handle_PlayerNotify(TComponent& sender, TMediaNotify result)
	{
		ShowTrack();
		Log(sender, L"OnNotify", result == TMediaNotify::Successful ? L"Finished playing" : L"Playing stopped");
	}

	void Handle_ClockTick(TComponent&)
	{
		Demo<TLabel>("Position").Caption = L"Position " + PositionText();
	}

protected:
	// Capabilities are read once when the device opens.
	void ShowCapabilities()
	{
		const auto capabilities = Demo<TMediaPlayer>("Player").Capabilities;
		const auto show = [this](const char* name, bool available, std::wstring_view text)
		{
			Demo<TLabel>(name).Caption = std::format(L"{} {}", available ? L"\u2713" : L"\u2013", text);
		};
		show("CanPlay", capabilities.CanPlay, L"Plays");
		show("CanStep", capabilities.CanStep, L"Steps frame by frame");
		show("UsesWindow", capabilities.UsesWindow, L"Shows video in a window");
		show("CanRecord", capabilities.CanRecord, L"Records");
		show("CanEject", capabilities.CanEject, L"Ejects the medium");
	}

	void ShowTrack()
	{
		const auto& player = Demo<TMediaPlayer>("Player");
		Demo<TLabel>("Length").Caption = std::format(L"{} track, {} {}", player.Tracks, player.TrackLength[1], Unit());
		Demo<TLabel>("Position").Caption = L"Position " + PositionText();
	}

	std::wstring PositionText()
	{
		return std::format(L"{} {}", Demo<TMediaPlayer>("Player").Position, Unit());
	}

	std::wstring_view Unit()
	{
		return Demo<TMediaPlayer>("Player").TimeFormat == TMediaTimeFormat::Frames ? L"frames" : L"ms";
	}

	static std::filesystem::path WritePressClip()
	{
		const auto resource = FindResourceW(nullptr, MAKEINTRESOURCEW(201), L"AVI");
		const auto data = LockResource(LoadResource(nullptr, resource));
		const auto path = std::filesystem::temp_directory_path() / L"DCL Gallery" / L"press.avi";
		std::filesystem::create_directories(path.parent_path());
		const auto file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
		DWORD written = 0;
		WriteFile(file, data, SizeofResource(nullptr, resource), &written, nullptr);
		CloseHandle(file);
		return path;
	}
};
