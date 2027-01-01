unsigned TMediaPlayer::Flags(bool DefaultWait, bool DefaultNotify)
{
	const bool WaitForCompletion = Wait_.value_or(DefaultWait);
	const bool RequestNotification = Notify_.value_or(DefaultNotify);
	Wait_.reset();
	Notify_.reset();
	return (WaitForCompletion ? MCI_WAIT : 0) | (RequestNotification ? MCI_NOTIFY : 0);
}

void TMediaPlayer::Command(unsigned Message, unsigned Options, void* Parameters)
{
	CheckMutable();
	if (!Device_)
		throw std::logic_error("Open the media device first.");
	Error_ = Detail::MultimediaApi().SendCommand(Device_, Message, Options, reinterpret_cast<DWORD_PTR>(Parameters));
	if (Message != MCI_CLOSE && Message != MCI_WINDOW && Message != MCI_PUT && !(Message == MCI_SET && (Options & MCI_SET_TIME_FORMAT)))
		RefreshButtonMode();
	Invalidate();
}

void TMediaPlayer::Open()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (GetMode() != TCreationMode::Runtime)
		throw std::logic_error("Media devices require runtime mode.");
	if (!GetHandle())
	{
		Realize();
		if (Device_)
			return;
	}
	if (Device_)
		ReleaseDevice();
	MCI_OPEN_PARMSW Open{};
	Open.dwCallback = reinterpret_cast<DWORD_PTR>(GetHandle());
	auto Options = Flags(true, false);
	if (Settings_.DeviceType != TMediaDeviceType::AutoSelect)
	{
		Options |= MCI_OPEN_TYPE;
		Open.lpstrDeviceType = Detail::TMediaAccess::DeviceNames[static_cast<unsigned>(Settings_.DeviceType)];
	}
	if (!Settings_.FileName.empty() || Settings_.DeviceType == TMediaDeviceType::AutoSelect)
	{
		Options |= MCI_OPEN_ELEMENT;
		Open.lpstrElementName = Settings_.FileName.c_str();
	}
	if (Settings_.Shareable)
		Options |= MCI_OPEN_SHAREABLE;
	Error_ = Detail::MultimediaApi().SendCommand(0, MCI_OPEN, Options, reinterpret_cast<DWORD_PTR>(&Open));
	if (Error_)
		throw std::runtime_error("MCI open: " + Detail::Utf8(GetErrorMessage()));
	Device_ = Open.wDeviceID;
	const auto Capability = [&](DWORD Item)
	{
		MCI_GETDEVCAPS_PARMS P{};
		P.dwItem = Item;
		return Detail::MultimediaApi().SendCommand(Device_, MCI_GETDEVCAPS, MCI_WAIT | MCI_GETDEVCAPS_ITEM, reinterpret_cast<DWORD_PTR>(&P)) == 0
			? P.dwReturn
			: DWORD_PTR{};
	};
	Capabilities_.CanPlay = Capability(MCI_GETDEVCAPS_CAN_PLAY) != 0;
	Capabilities_.CanRecord = Capability(MCI_GETDEVCAPS_CAN_RECORD) != 0;
	Capabilities_.CanEject = Capability(MCI_GETDEVCAPS_CAN_EJECT) != 0;
	Capabilities_.UsesWindow = Capability(MCI_GETDEVCAPS_HAS_VIDEO) != 0;
	const auto Type = Capability(MCI_GETDEVCAPS_DEVICE_TYPE);
	Capabilities_.CanStep =
		Type == MCI_DEVTYPE_DIGITAL_VIDEO || Type == MCI_DEVTYPE_ANIMATION || Type == MCI_DEVTYPE_OVERLAY || Type == MCI_DEVTYPE_VCR;
	try
	{
		if (Capabilities_.UsesWindow)
		{
			ApplyDisplay();
			Detail::TMediaAccess::Displays(*ExistingSession(GetContext())).Players.emplace_back(*this);
		}
		if (Settings_.DeviceType == TMediaDeviceType::CDAudio || Settings_.DeviceType == TMediaDeviceType::Videodisc)
			SetTimeFormat(TMediaTimeFormat::TMSF);
		RefreshButtonMode();
	}
	catch (...)
	{
		ReleaseDevice();
		throw;
	}
	Invalidate();
}

TMediaCapabilities TMediaPlayer::GetCapabilities() const
{
	GetContext().CheckThread();
	return Capabilities_;
}

void TMediaPlayer::ReleaseDevice() noexcept
{
	if (Device_)
		Detail::MultimediaApi().SendCommand(std::exchange(Device_, 0), MCI_CLOSE, MCI_WAIT, 0);
	DeviceClosed();
}

TMediaPlayer::~TMediaPlayer() noexcept
{
	ReleaseDevice();
}

void TMediaPlayer::Close()
{
	CheckMutable();
	if (!Device_)
		return;
	MCI_GENERIC_PARMS P{ reinterpret_cast<DWORD_PTR>(GetHandle()) };
	Command(MCI_CLOSE, Flags(true, false), &P);
	if (!Error_)
	{
		Device_ = 0;
		DeviceClosed();
	}
}

void TMediaPlayer::Project(const TSettings& Old)
{
	if (Old == Settings_)
		return;
	if (GetMode() == TCreationMode::Runtime && GetHandle() && Settings_.AutoOpen &&
		(!Old.AutoOpen || Old.FileName != Settings_.FileName || Old.DeviceType != Settings_.DeviceType || Old.Shareable != Settings_.Shareable))
		Open();
	else if (Settings_.AutoEnable && !Old.AutoEnable)
		RefreshButtonMode();
	Invalidate();
}

unsigned TMediaPlayer::Status(unsigned Item, unsigned Options, unsigned Track) const
{
	GetContext().CheckThread();
	if (!Device_)
		throw std::logic_error("Open the media device first.");
	MCI_STATUS_PARMS P{};
	P.dwItem = Item;
	P.dwTrack = Track;
	Error_ = Detail::MultimediaApi().SendCommand(Device_, MCI_STATUS, MCI_WAIT | MCI_STATUS_ITEM | Options, reinterpret_cast<DWORD_PTR>(&P));
	return Error_ ? 0 : static_cast<unsigned>(P.dwReturn);
}

unsigned TMediaPlayer::GetPosition() const
{
	return Status(MCI_STATUS_POSITION);
}

unsigned TMediaPlayer::GetLength() const
{
	return Status(MCI_STATUS_LENGTH);
}

unsigned TMediaPlayer::GetTracks() const
{
	return Status(MCI_STATUS_NUMBER_OF_TRACKS);
}

unsigned TMediaPlayer::GetTrackLength(unsigned Track) const
{
	return Status(MCI_STATUS_LENGTH, MCI_TRACK, Track);
}

unsigned TMediaPlayer::GetTrackPosition(unsigned Track) const
{
	return Status(MCI_STATUS_POSITION, MCI_TRACK, Track);
}

unsigned TMediaPlayer::GetStart() const
{
	return Status(MCI_STATUS_POSITION, MCI_STATUS_START);
}

unsigned TMediaPlayer::ReadMode() const
{
	MCI_STATUS_PARMS P{};
	P.dwItem = MCI_STATUS_MODE;
	const auto Result = Detail::MultimediaApi().SendCommand(Device_, MCI_STATUS, MCI_WAIT | MCI_STATUS_ITEM, reinterpret_cast<DWORD_PTR>(&P));
	const auto Current = !Result && P.dwReturn >= MCI_MODE_NOT_READY && P.dwReturn <= MCI_MODE_OPEN
		? static_cast<TMediaMode>(P.dwReturn - MCI_MODE_NOT_READY)
		: TMediaMode::NotReady;
	if (std::exchange(ButtonMode_, Current) != Current)
		InvalidateRect(GetHandle(), nullptr, FALSE);
	return Result;
}

void TMediaPlayer::RefreshButtonMode()
{
	// Internal mode reads must leave the preceding command's error available to the caller.
	if (Device_ && Settings_.AutoEnable)
		ReadMode();
}

TMediaMode TMediaPlayer::GetMediaMode() const
{
	GetContext().CheckThread();
	if (Device_)
		Error_ = ReadMode();
	return ButtonMode_;
}

void TMediaPlayer::SetPosition(unsigned Value)
{
	MCI_SEEK_PARMS P{ reinterpret_cast<DWORD_PTR>(GetHandle()), Value };
	Command(MCI_SEEK, MCI_TO | Flags(true, false), &P);
}

TMediaTimeFormat TMediaPlayer::GetTimeFormat() const
{
	return static_cast<TMediaTimeFormat>(Status(MCI_STATUS_TIME_FORMAT));
}

void TMediaPlayer::SetTimeFormat(TMediaTimeFormat Value)
{
	if (static_cast<unsigned>(Value) > MCI_FORMAT_TMSF)
		throw std::out_of_range("Invalid media time format.");
	MCI_SET_PARMS P{ reinterpret_cast<DWORD_PTR>(GetHandle()), static_cast<DWORD>(Value) };
	Command(MCI_SET, MCI_SET_TIME_FORMAT | Flags(true, false), &P);
}

TComponentRef<TWinControl> TMediaPlayer::GetDisplay() const
{
	GetContext().CheckThread();
	return Display_;
}

void TMediaPlayer::SetDisplay(TComponentRef<TWinControl> V)
{
	CheckMutable();
	Detail::TMediaAccess::TDisplayWrite Write(*this, V);
	Write.Publish();
	Write.Complete();
}

void TMediaPlayer::ApplyDisplay()
{
	if (!Capabilities_.UsesWindow)
		return;
	if (Display_ && !Display_.Get()->GetHandle())
		Display_.Get()->Realize();
	SetDisplayWindow(Display_ ? Display_.Get()->GetHandle() : nullptr);
}

void TMediaPlayer::DeviceClosed() noexcept
{
	if (Capabilities_.UsesWindow)
	{
		const auto& Displays = ExistingSession(GetContext())->Displays;
		if (Displays)
		{
			auto& Players = static_cast<Detail::TMediaAccess::TDisplays&>(*Displays).Players;
			std::erase_if(Players,
				[&](const auto& P)
				{
					return P.GetIdentity() == GetIdentity();
				});
		}
	}
	Capabilities_ = {};
	ButtonMode_ = TMediaMode::NotReady;
}

void TMediaPlayer::SetDisplayWindow(HWND Window)
{
	MCI_DGV_WINDOW_PARMSW W{};
	W.hWnd = Window;
	Command(MCI_WINDOW, MCI_DGV_WINDOW_HWND | MCI_WAIT, &W);
	if (!Error_ && Destination_ && (Window || !Display_))
		SetDisplayRect(*Destination_);
}

void TMediaPlayer::SetDisplayRect(TPixelBounds Value)
{
	CheckMutable();
	Detail::ValidatePixelBounds(Value);
	Destination_ = Value;
	if (!Capabilities_.UsesWindow)
		return;
	MCI_DGV_PUT_PARMS P{};
	P.rc = { Value.Left, Value.Top, Value.Width, Value.Height };
	Command(MCI_PUT, MCI_DGV_PUT_DESTINATION | MCI_DGV_RECT | MCI_WAIT, &P);
}

TPixelBounds TMediaPlayer::GetDisplayRect() const
{
	GetContext().CheckThread();
	if (!Capabilities_.UsesWindow)
		return Destination_.value_or(TPixelBounds{});
	MCI_DGV_RECT_PARMS P{};
	Error_ = Detail::MultimediaApi().SendCommand(Device_, MCI_WHERE, MCI_DGV_WHERE_DESTINATION | MCI_WAIT, reinterpret_cast<DWORD_PTR>(&P));
	return { P.rc.left, P.rc.top, P.rc.right, P.rc.bottom };
}

bool TMediaPlayer::PreparePlayback()
{
	CheckMutable();
	if (Settings_.AutoRewind && GetPosition() == GetLength())
	{
		MCI_SEEK_PARMS SeekStart{};
		Command(MCI_SEEK, MCI_SEEK_TO_START | MCI_WAIT, &SeekStart);
		return Error_ == 0;
	}
	return true;
}

void TMediaPlayer::Play()
{
	if (!PreparePlayback())
		return;
	MCI_PLAY_PARMS P{ reinterpret_cast<DWORD_PTR>(GetHandle()) };
	Command(MCI_PLAY, Flags(false, true), &P);
}

void TMediaPlayer::Pause()
{
	const auto Message = GetMediaMode() == TMediaMode::Paused ? MCI_RESUME : MCI_PAUSE;
	MCI_GENERIC_PARMS P{ reinterpret_cast<DWORD_PTR>(GetHandle()) };
	Command(Message, Flags(true, false), &P);
}

void TMediaPlayer::Stop()
{
	MCI_GENERIC_PARMS P{ reinterpret_cast<DWORD_PTR>(GetHandle()) };
	Command(MCI_STOP, Flags(true, false), &P);
}

void TMediaPlayer::Rewind()
{
	MCI_SEEK_PARMS P{ reinterpret_cast<DWORD_PTR>(GetHandle()) };
	Command(MCI_SEEK, Flags(true, false) | MCI_SEEK_TO_START, &P);
}

void TMediaPlayer::Skip(bool Forward)
{
	MCI_SEEK_PARMS P{ reinterpret_cast<DWORD_PTR>(GetHandle()) };
	auto Target = Forward ? MCI_SEEK_TO_END : MCI_SEEK_TO_START;
	if (GetTimeFormat() == TMediaTimeFormat::TMSF)
	{
		const auto CurrentPosition = GetPosition();
		unsigned Track = MCI_TMSF_TRACK(CurrentPosition);
		if (Forward)
			Track = std::min(Track + 1, GetTracks());
		else if (Track > 1 && (CurrentPosition & 0xffffff) == (GetTrackPosition(Track) & 0xffffff))
			--Track;
		P.dwTo = GetTrackPosition(Track);
		if (Error_)
			return;
		if (GetMediaMode() == TMediaMode::Playing)
		{
			MCI_PLAY_PARMS Play{ P.dwCallback, P.dwTo };
			Command(MCI_PLAY, Flags(false, true) | MCI_FROM, &Play);
			return;
		}
		Target = MCI_TO;
	}
	Command(MCI_SEEK, Flags(true, false) | Target, &P);
}

void TMediaPlayer::Next()
{
	Skip(true);
}

void TMediaPlayer::Previous()
{
	Skip(false);
}

void TMediaPlayer::Step()
{
	if (!PreparePlayback())
		return;
	MCI_DGV_STEP_PARMS P{ reinterpret_cast<DWORD_PTR>(GetHandle()), 1 };
	Command(MCI_STEP, Flags(true, false) | MCI_DGV_STEP_FRAMES, &P);
}

void TMediaPlayer::Back()
{
	MCI_DGV_STEP_PARMS P{ reinterpret_cast<DWORD_PTR>(GetHandle()), 1 };
	Command(MCI_STEP, Flags(true, false) | MCI_DGV_STEP_FRAMES | MCI_DGV_STEP_REVERSE, &P);
}

void TMediaPlayer::StartRecording()
{
	MCI_RECORD_PARMS P{ reinterpret_cast<DWORD_PTR>(GetHandle()) };
	Command(MCI_RECORD, Flags(false, true), &P);
}

void TMediaPlayer::Eject()
{
	MCI_SET_PARMS P{ reinterpret_cast<DWORD_PTR>(GetHandle()) };
	Command(MCI_SET, Flags(true, false) | MCI_SET_DOOR_OPEN, &P);
}

std::wstring TMediaPlayer::GetErrorMessage() const
{
	GetContext().CheckThread();
	if (!Error_)
		return {};
	wchar_t Text[256]{};
	if (Detail::MultimediaApi().ErrorString(Error_, Text, static_cast<UINT>(std::size(Text))))
		return Text;
	return L"MCI error " + std::to_wstring(Error_);
}

bool TMediaPlayer::NativeMessage(UINT M, WPARAM W, LPARAM L, LRESULT& R)
{
	if (M != MM_MCINOTIFY || GetMode() != TCreationMode::Runtime)
		return false;
	switch (W)
	{
		case MCI_NOTIFY_SUCCESSFUL:
			LastNotify_ = TMediaNotify::Successful;
			break;
		case MCI_NOTIFY_SUPERSEDED:
			LastNotify_ = TMediaNotify::Superseded;
			break;
		case MCI_NOTIFY_ABORTED:
			LastNotify_ = TMediaNotify::Aborted;
			break;
		case MCI_NOTIFY_FAILURE:
			LastNotify_ = TMediaNotify::Failure;
			break;
		default:
			return false;
	}
	if (static_cast<MCIDEVICEID>(L) == Device_)
		RefreshButtonMode();
	Invalidate();
	R = 0;
	Detail::ApplicationCallback(
		[&]
		{
			OnNotify_.Invoke(LastNotify_);
		});
	return true;
}
