class TMediaFixtureFile
{
public:
	explicit TMediaFixtureFile(const wchar_t* Extension)
		: Path(std::filesystem::temp_directory_path() / (L"DclMedia" + std::to_wstring(GetCurrentProcessId()) + Extension))
		, Output(Path, std::ios::binary | std::ios::trunc)
	{
		Output.exceptions(std::ios::failbit | std::ios::badbit);
	}

	~TMediaFixtureFile()
	{
		Output.exceptions(std::ios::goodbit);
		if (Output.is_open())
			Output.close();
		std::error_code Error;
		std::filesystem::remove(Path, Error);
	}

	const std::filesystem::path Path;

	void Wave()
	{
		Chunk("RIFF",
			[&]
			{
				Id("WAVE");
				Chunk("fmt ",
					[&]
					{
						PCMWAVEFORMAT Format{ { WAVE_FORMAT_PCM, 1, 8000, 8000, 1 }, 8 };
						Write(Format);
					});
				Chunk("data",
					[&]
					{
						std::array<unsigned char, 800> Samples;
						Samples.fill(128);
						Write(Samples);
					});
			});
		Output.close();
	}

	void Animation()
	{
		Chunk("RIFF",
			[&]
			{
				Id("AVI ");
				Chunk("LIST",
					[&]
					{
						Id("hdrl");
						Chunk("avih",
							[&]
							{
								AVIMAINHEADER H{};
								H.dwMicroSecPerFrame = 50000;
								H.dwTotalFrames = 2;
								H.dwStreams = 1;
								H.dwWidth = H.dwHeight = 4;
								Output.write(
									reinterpret_cast<const char*>(&H.dwMicroSecPerFrame), sizeof(H) - offsetof(AVIMAINHEADER, dwMicroSecPerFrame));
							});
						Chunk("LIST",
							[&]
							{
								Id("strl");
								Chunk("strh",
									[&]
									{
										AVISTREAMHEADER H{};
										H.fccType = streamtypeVIDEO;
										H.fccHandler = mmioFOURCC('D', 'I', 'B', ' ');
										H.dwRate = 20;
										H.dwScale = 1;
										H.dwLength = 2;
										H.rcFrame.right = H.rcFrame.bottom = 4;
										Output.write(reinterpret_cast<const char*>(&H.fccType), sizeof(H) - offsetof(AVISTREAMHEADER, fccType));
									});
								Chunk("strf",
									[&]
									{
										BITMAPINFOHEADER H{ sizeof(H), 4, 4, 1, 24, BI_RGB, 48 };
										Write(H);
									});
							});
					});
				Chunk("LIST",
					[&]
					{
						Id("movi");
						std::array<unsigned char, 48> Pixels{};
						Chunk("00db",
							[&]
							{
								Write(Pixels);
							});
						Pixels.fill(255);
						Chunk("00db",
							[&]
							{
								Write(Pixels);
							});
					});
			});
		Output.close();
	}

private:
	std::ofstream Output;

	void Id(const char* Name)
	{
		Output.write(Name, 4);
	}

	template<class T>
	void Write(const T& Value)
	{
		Output.write(reinterpret_cast<const char*>(&Value), sizeof(Value));
	}

	template<class F>
	void Chunk(const char* Name, F Body)
	{
		Id(Name);
		const auto Size = Output.tellp();
		Write(DWORD{});
		Body();
		const auto End = Output.tellp();
		Output.seekp(Size);
		Write(static_cast<DWORD>(End - Size - std::streamoff{ 4 }));
		Output.seekp(End);
	}
};

class TControlledMedia
{
public:
	TControlledMedia()
		: Previous(Detail::TWidgetTestAccess::ExchangeMediaCommand(Send))
	{
		Device = this;
	}

	~TControlledMedia()
	{
		Detail::TWidgetTestAccess::ExchangeMediaCommand(Previous);
		Device = nullptr;
	}

	bool Supported = false;
	unsigned Calls = 0, CapabilityReads = 0;
	DWORD Mode = MCI_MODE_STOP;
	DWORD Format = MCI_FORMAT_MILLISECONDS;
	DWORD Position = 0;

private:
	inline static thread_local TControlledMedia* Device;
	Detail::TWidgetTestAccess::TMediaCommand Previous;

	static MCIERROR WINAPI Send(MCIDEVICEID, UINT Message, DWORD_PTR Flags, DWORD_PTR Data)
	{
		auto& D = *Device;
		++D.Calls;
		switch (Message)
		{
			case MCI_OPEN:
				reinterpret_cast<MCI_OPEN_PARMSW*>(Data)->wDeviceID = 10;
				return 0;
			case MCI_CLOSE:
			case MCI_WINDOW:
				return 0;
			case MCI_GETDEVCAPS:
			{
				++D.CapabilityReads;
				if (!D.Supported)
					return MCIERR_UNSUPPORTED_FUNCTION;
				auto& P = *reinterpret_cast<MCI_GETDEVCAPS_PARMS*>(Data);
				P.dwReturn = P.dwItem == MCI_GETDEVCAPS_DEVICE_TYPE ? MCI_DEVTYPE_DIGITAL_VIDEO : TRUE;
				return 0;
			}
			case MCI_SET:
				if (!(Flags & MCI_SET_TIME_FORMAT))
					return MCIERR_UNSUPPORTED_FUNCTION;
				D.Format = reinterpret_cast<MCI_SET_PARMS*>(Data)->dwTimeFormat;
				return 0;
			case MCI_SEEK:
				D.Position = reinterpret_cast<MCI_SEEK_PARMS*>(Data)->dwTo;
				return 0;
			case MCI_PLAY:
				D.Mode = MCI_MODE_PLAY;
				return 0;
			case MCI_STATUS:
				return D.Status(Flags, *reinterpret_cast<MCI_STATUS_PARMS*>(Data));
			default:
				return MCIERR_UNSUPPORTED_FUNCTION;
		}
	}

	MCIERROR Status(DWORD_PTR Flags, MCI_STATUS_PARMS& P) const
	{
		if (P.dwItem == MCI_STATUS_MODE)
		{
			P.dwReturn = Mode;
			return 0;
		}
		if (!Supported)
			return MCIERR_UNSUPPORTED_FUNCTION;
		const bool ByTrack = (Flags & MCI_TRACK) != 0;
		if (ByTrack && (P.dwTrack < 1 || P.dwTrack > 2))
			return MCIERR_OUTOFRANGE;
		const auto Units = Format == MCI_FORMAT_FRAMES ? 25u : 1000u;
		switch (P.dwItem)
		{
			case MCI_STATUS_NUMBER_OF_TRACKS:
				P.dwReturn = 2;
				break;
			case MCI_STATUS_LENGTH:
				P.dwReturn = (ByTrack ? P.dwTrack : 3) * Units;
				break;
			case MCI_STATUS_POSITION:
				P.dwReturn = ByTrack ? (P.dwTrack - 1) * Units : Position;
				break;
			case MCI_STATUS_TIME_FORMAT:
				P.dwReturn = Format;
				break;
			default:
				return MCIERR_UNSUPPORTED_FUNCTION;
		}
		return 0;
	}
};

void MediaControls()
{
	TMediaFixtureFile Avi(L".avi"), Wave(L".wav");
	Avi.Animation();
	Wave.Wave();
	TOwnedLease Lease;
	auto& Root = *Lease.Host();
	Root.Name = "MediaForm";
	auto& A = Root.Create<TAnimate>();
	A.SetName("Animation");
	A.Parent = &Root;
	A.FileName = Avi.Path.native();
	A.Timers = true;
	auto& M = Root.Create<TMediaPlayer>();
	M.SetName("Player");
	M.Parent = &Root;
	M.DeviceType = TMediaDeviceType::WaveAudio;
	M.FileName = Wave.Path.native();
	M.AutoOpen = true;
	M.Display = TComponentRef<TWinControl>(Root);
	M.VisibleButtons = MediaButtonBit(TMediaButton::Play) | MediaButtonBit(TMediaButton::Stop);
	int Opens = 0, Closes = 0, Starts = 0, Stops = 0;
	A.GetOnStart().BindRuntime(Root,
		[&](TComponent&)
		{
			++Starts;
		});
	A.GetOnStop().BindRuntime(Root,
		[&](TComponent&)
		{
			++Stops;
		});
	A.GetOnOpen().BindRuntime(Root,
		[&](TComponent&)
		{
			++Opens;
		});
	A.GetOnClose().BindRuntime(Root,
		[&](TComponent&)
		{
			++Closes;
		});
	Root.Realize();
	wchar_t Class[40]{};
	GetClassNameW(A.GetHandle(), Class, 40);
	CHECK(std::wstring_view(Class) == ANIMATE_CLASSW && A.FrameCount == 2 && A.FrameWidth == 4 && A.FrameHeight == 4 && Opens == 1);
	CHECK(Throws<std::runtime_error>(
		[&]
		{
			A.FileName = Wave.Path.native();
		}));
	CHECK(A.FileName == Avi.Path.native() && A.FrameCount == 2 && Closes == 0);
	A.Seek(2);
	const auto DispatchAnimation = [&]
	{
		MSG M{};
		while (PeekMessageW(&M, Root.GetHandle(), WM_COMMAND, WM_COMMAND, PM_REMOVE))
			DispatchMessageW(&M);
	};
	DispatchAnimation();
	const auto BeforeStarts = Starts, BeforeStops = Stops;
	A.Play(1, 2, 0);
	DispatchAnimation();
	CHECK(A.Active);
	A.Stop();
	DispatchAnimation();
	CHECK(Starts == BeforeStarts + 1 && Stops == BeforeStops + 1);
	A.Reset();
	CHECK(!A.Active && Opens == 2 && Closes == 1);
	A.Close();
	CHECK(A.FrameCount == 0 && Closes == 2);
	CHECK(M.DeviceID && M.Mode == TMediaMode::Stopped && M.Length == 100 && M.Error == 0);
	CHECK(M.Capabilities.CanPlay && !M.Capabilities.CanStep && !M.Capabilities.UsesWindow);
	M.VisibleButtons = MediaButtonBit(TMediaButton::Play) | MediaButtonBit(TMediaButton::Pause) | MediaButtonBit(TMediaButton::Stop);
	auto Raw = NativeAccessibleRaw(M);
	const auto CheckButtons = [&](bool Play, bool Pause, bool Stop, const TControlledMedia* Device = nullptr)
	{
		const std::array Expected{ Play, Pause, Stop };
		RECT Client{};
		GetClientRect(M.GetHandle(), &Client);
		TPaintedMemoryDc Picture(Client.right, Client.bottom);
		const auto Calls = Device ? Device->Calls : 0;
		NativeSendMessage(M.GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Picture.Get()), PRF_CLIENT);
		const auto Gray = SystemColor(COLOR_GRAYTEXT);
		CHECK((GetPixel(Picture.Get(), Client.right / 6, Client.bottom / 2) != Gray) == Play);
		CHECK((GetPixel(Picture.Get(), Client.right * 5 / 6, Client.bottom / 2) != Gray) == Stop);
		for (std::size_t I = 0; I < Expected.size(); ++I)
		{
			auto Child = ToolbarChild(*Raw.Get(), I);
			VARIANT Value{};
			CHECK(Child->GetPropertyValue(UIA_IsEnabledPropertyId, &Value) == S_OK && Value.vt == VT_BOOL &&
				(Value.boolVal != VARIANT_FALSE) == Expected[I]);
			VariantClear(&Value);
		}
		std::optional<TMediaButton> Activated;
		M.GetOnClick().BindRuntime(Root,
			[&](TComponent&, TMediaButton B, bool& Run)
			{
				Activated = B;
				Run = false;
			});
		if (Device)
			CHECK(Device->Calls == Calls);
		NativeSendMessage(M.GetHandle(), WM_KEYDOWN, VK_RIGHT, 1);
		if (Device)
			CHECK(Device->Calls == Calls + (M.DeviceID ? 1 : 0));
		NativeSendMessage(M.GetHandle(), WM_KEYDOWN, VK_SPACE, 1);
		CHECK(Activated == (Play ? std::optional{ TMediaButton::Play } : Pause ? std::optional{ TMediaButton::Pause } : std::nullopt));
		M.GetOnClick().Clear();
	};
	CheckButtons(true, false, false);
	M.TimeFormat = TMediaTimeFormat::Samples;
	CHECK(M.Length == 800);
	M.Position = 80;
	CHECK(M.Position == 80);
	int Clicks = 0, Posts = 0;
	M.GetOnClick().BindRuntime(Root,
		[&](TComponent&, TMediaButton B, bool& Run)
		{
			CHECK(B == TMediaButton::Play);
			Run = ++Clicks > 1;
		});
	M.GetOnPostClick().BindRuntime(Root,
		[&](TComponent&, TMediaButton B)
		{
			CHECK(B == TMediaButton::Play);
			++Posts;
		});
	NativeSendMessage(M.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(5, 5));
	NativeSendMessage(M.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(5, 5));
	CHECK(Clicks == 1 && Posts == 0 && M.Position == 80);
	unsigned Notifications = 0;
	M.GetOnNotify().BindRuntime(Root,
		[&](TComponent&, TMediaNotify N)
		{
			CHECK(N == TMediaNotify::Successful);
			++Notifications;
		});
	M.Wait = true;
	M.Notify = true;
	NativeSendMessage(M.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(5, 5));
	NativeSendMessage(M.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(5, 5));
	CHECK(Clicks == 2 && Posts == 1 && M.Error == 0);
	MSG Message{};
	while (PeekMessageW(&Message, M.GetHandle(), MM_MCINOTIFY, MM_MCINOTIFY, PM_REMOVE))
		DispatchMessageW(&Message);
	CHECK(Notifications == 1 && M.NotifyValue == TMediaNotify::Successful);
	M.GetOnClick().Clear();
	CheckButtons(true, false, false);
	M.Close();
	CHECK(!M.DeviceID);
	CheckButtons(false, false, false);
	M.VisibleButtons = MediaButtonBit(TMediaButton::Play) | MediaButtonBit(TMediaButton::Stop);
	A.GetOnStart().Clear();
	A.GetOnStop().Clear();
	A.GetOnOpen().Clear();
	A.GetOnClose().Clear();
	M.GetOnPostClick().Clear();
	M.GetOnNotify().Clear();
	auto Doc = CaptureForm(Root).GetDocument();
	auto Loaded = LoadForm(Root.GetContext(), WriteForm(Doc, GetBuiltinFormComponents()->GetCatalog()));
	auto* Player = dynamic_cast<TMediaPlayer*>(Loaded.GetRoot().FindComponent("Player"));
	auto* Clip = dynamic_cast<TAnimate*>(Loaded.GetRoot().FindComponent("Animation"));
	CHECK(
		Player && Player->FileName == Wave.Path.native() && Player->Display.Get() == &Loaded.GetRoot() && Player->VisibleButtons == M.VisibleButtons);
	CHECK(Clip && Clip->FileName == Avi.Path.native() && Clip->Timers);

	M.AutoOpen = false;
	{
		TControlledMedia Device;
		M.GetOnNotify().BindRuntime(Root,
			[&](TComponent&, TMediaNotify N)
			{
				CHECK(N == TMediaNotify::Successful);
				++Notifications;
			});
		M.VisibleButtons = MediaButtonBit(TMediaButton::Play) | MediaButtonBit(TMediaButton::Pause) | MediaButtonBit(TMediaButton::Stop);
		CHECK(M.Capabilities == TMediaCapabilities{} && M.Mode == TMediaMode::NotReady);
		CHECK(Throws<std::logic_error>(
			[&]
			{
				M.GetTrackLength(1);
			}));
		CHECK(Throws<std::logic_error>(
			[&]
			{
				M.GetTrackPosition(1);
			}));
		CheckButtons(false, false, false, &Device);
		M.Open();
		CHECK(Device.CapabilityReads == 5 && M.Capabilities == TMediaCapabilities{});
		CHECK(M.Tracks == 0 && M.Error == MCIERR_UNSUPPORTED_FUNCTION);
		CHECK(M.TrackLength[1] == 0 && M.Error == MCIERR_UNSUPPORTED_FUNCTION);
		M.Eject();
		CHECK(M.Error == MCIERR_UNSUPPORTED_FUNCTION);
		CheckButtons(false, false, false, &Device);
		CHECK(M.Error == MCIERR_UNSUPPORTED_FUNCTION);
		Device.Supported = true;
		M.DeviceType = TMediaDeviceType::DigitalVideo;
		M.Open();
		const auto Caps = M.GetCapabilities();
		CHECK(Caps.CanPlay && Caps.CanRecord && Caps.CanEject && Caps.CanStep && Caps.UsesWindow);
		CHECK(M.DeviceType == TMediaDeviceType::DigitalVideo && M.TimeFormat == TMediaTimeFormat::Milliseconds && M.Tracks == 2);
		CHECK(M.Length == 3000 && M.TrackLength[1] == 1000 && M.TrackLength[2] == 2000);
		CHECK(M.TrackPosition[1] == 0 && M.Error == 0 && M.TrackPosition[2] == 1000);
		CHECK(M.TrackPosition[0] == 0 && M.Error == MCIERR_OUTOFRANGE);
		CHECK(M.TrackLength[3] == 0 && M.Error == MCIERR_OUTOFRANGE);
		M.TimeFormat = TMediaTimeFormat::Frames;
		M.Wait = true;
		M.Notify = true;
		CHECK(M.TimeFormat == TMediaTimeFormat::Frames && M.Length == 75 && M.TrackLength[2] == 50 && M.TrackPosition[2] == 25);
		CHECK(M.Wait && M.Notify && Notifications == 1);
		M.Position = M.TrackPosition[2];
		CHECK(!M.Wait && !M.Notify);
		CHECK(M.Position == 25 && Device.Position == 25);
		CheckButtons(true, false, false, &Device);
		M.Play();
		CheckButtons(false, true, true, &Device);
		Device.Mode = MCI_MODE_STOP;
		NativeSendMessage(M.GetHandle(), MM_MCINOTIFY, MCI_NOTIFY_SUCCESSFUL, M.DeviceID);
		CheckButtons(true, false, false, &Device);
		Device.Mode = MCI_MODE_NOT_READY;
		CHECK(M.Mode == TMediaMode::NotReady);
		CheckButtons(false, false, false, &Device);
		CHECK(Device.CapabilityReads == 10 && M.Capabilities == Caps && Notifications == 2);
		M.Close();
		CHECK(M.Capabilities == TMediaCapabilities{});
		M.DeviceType = TMediaDeviceType::CDAudio;
		M.Open();
		CHECK(M.TimeFormat == TMediaTimeFormat::TMSF);
		M.Close();
		M.GetOnNotify().Clear();
	}
	M.DeviceType = TMediaDeviceType::AVIVideo;
	M.FileName = Avi.Path.native();
	const TPixelBounds Destination{ 1, 2, 5, 6 };
	M.DisplayRect = Destination;
	M.Open();
	CHECK(M.Error == 0 && M.GetDisplayRect() == Destination);
	M.ReleaseHandle();
	CHECK(!M.DeviceID && M.Capabilities == TMediaCapabilities{});
}
