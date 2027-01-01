namespace Detail
{
	struct TAviStream
	{
		HMMIO Handle = nullptr;

		~TAviStream()
		{
			if (Handle)
				Detail::MultimediaApi().CloseStream(Handle, 0);
		}

		AVIMAINHEADER Header() const
		{
			MMCKINFO File{}, List{}, Chunk{};
			File.fccType = mmioFOURCC('A', 'V', 'I', ' ');
			List.fccType = mmioFOURCC('h', 'd', 'r', 'l');
			Chunk.ckid = mmioFOURCC('a', 'v', 'i', 'h');
			AVIMAINHEADER Header{};
			constexpr LONG Bytes = sizeof(Header) - offsetof(AVIMAINHEADER, dwMicroSecPerFrame);
			if (!Handle || Detail::MultimediaApi().Descend(Handle, &File, nullptr, MMIO_FINDRIFF) ||
				Detail::MultimediaApi().Descend(Handle, &List, &File, MMIO_FINDLIST) ||
				Detail::MultimediaApi().Descend(Handle, &Chunk, &List, MMIO_FINDCHUNK) || Chunk.cksize < Bytes ||
				Detail::MultimediaApi().ReadStream(Handle, reinterpret_cast<char*>(&Header.dwMicroSecPerFrame), Bytes) != Bytes ||
				!Header.dwTotalFrames || Header.dwTotalFrames > 65535 || !Header.dwWidth || !Header.dwHeight || Header.dwWidth > INT_MAX ||
				Header.dwHeight > INT_MAX)
				throw std::runtime_error("Cannot read the animation's AVI main header.");
			return Header;
		}
	};
} // namespace Detail

void TAnimate::OpenClip(bool Replace)
{
	if (Opened_ && !Replace)
		return;
	if (GetMode() != TCreationMode::Runtime)
		throw std::logic_error("Playback requires a runtime animation.");
	if (!GetHandle())
	{
		if (Settings_.FileName.empty() && !Settings_.ResID && Settings_.ResName.empty())
			throw std::logic_error("Select an AVI file or resource before playing.");
		Realize();
		return;
	}
	auto Requested = Settings_;

	struct TModule
	{
		HMODULE Value = nullptr;

		~TModule()
		{
			if (Value)
				FreeLibrary(Value);
		}
	} Loaded;

	Detail::TAviStream Stream;
	HMODULE Module = nullptr;
	LPCWSTR Source = nullptr;
	if (!Requested.FileName.empty())
	{
		Source = Requested.FileName.c_str();
		Stream.Handle = Detail::MultimediaApi().OpenStream(Requested.FileName.data(), nullptr, MMIO_READ | MMIO_DENYWRITE);
	}
	else
	{
		if (!Requested.ResID && Requested.ResName.empty())
			throw std::logic_error("Select an AVI file or resource before playing.");
		Module = ResourceHandle_ ? ResourceHandle_ : GetModuleHandleW(nullptr);
		if (!Requested.ResourceModule.empty())
		{
			Loaded.Value = LoadLibraryExW(Requested.ResourceModule.c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
			if (!Loaded.Value)
				NativeError("Load animation resource module");
			Module = Loaded.Value;
		}
		Source = Requested.ResID ? MAKEINTRESOURCEW(Requested.ResID) : Requested.ResName.c_str();
		const auto Resource = FindResourceW(Module, Source, L"AVI");
		if (!Resource)
			NativeError("Find AVI resource");
		const auto Data = LoadResource(Module, Resource);
		if (!Data)
			NativeError("Load AVI resource");
		MMIOINFO Info{};
		Info.fccIOProc = FOURCC_MEM;
		Info.pchBuffer = static_cast<HPSTR>(LockResource(Data));
		Info.cchBuffer = Detail::CheckedIntegerCast<LONG>(SizeofResource(Module, Resource));
		Stream.Handle = Detail::MultimediaApi().OpenStream(nullptr, &Info, MMIO_READ);
	}
	const auto Header = Stream.Header();
	if (Requested.StartFrame > static_cast<int>(Header.dwTotalFrames) || Requested.StopFrame > static_cast<int>(Header.dwTotalFrames))
		throw std::out_of_range("Animation frame exceeds the clip length.");
	if (Opened_)
	{
		const TComponentRef<TAnimate> Self(*this);
		ReleaseClip(true);
		if (!Self || Opened_ || Settings_ != Requested || !GetHandle())
			return;
	}
	if (!SendMessageW(GetHandle(), ACM_OPENW, reinterpret_cast<WPARAM>(Module), reinterpret_cast<LPARAM>(Source)))
		throw std::runtime_error("The animation control could not open this AVI clip.");
	LoadedModule_ = std::exchange(Loaded.Value, nullptr);
	Count_ = static_cast<int>(Header.dwTotalFrames);
	Width_ = static_cast<int>(Header.dwWidth);
	Height_ = static_cast<int>(Header.dwHeight);
	Opened_ = true;
	if (Settings_.StartFrame != 1)
		SendMessageW(GetHandle(), ACM_PLAY, 1, MAKELPARAM(Settings_.StartFrame - 1, Settings_.StartFrame - 1));
	Detail::ApplicationCallback(
		[&]
		{
			OnOpen_.Invoke();
		});
}

void TAnimate::ReleaseClip(bool Announce)
{
	if (!Opened_)
		return;
	Opened_ = false;
	Playing_ = false;
	if (Announce && GetHandle())
		SendMessageW(GetHandle(), ACM_OPENW, 0, 0);
	if (LoadedModule_)
		FreeLibrary(std::exchange(LoadedModule_, nullptr));
	Count_ = Width_ = Height_ = 0;
	if (Announce)
		Detail::ApplicationCallback(
			[&]
			{
				OnClose_.Invoke();
			});
}

TAnimate::~TAnimate() noexcept
{
	if (Opened_ && GetHandle())
		SendMessageW(GetHandle(), ACM_OPENW, 0, 0);
	ReleaseClip(false);
}

std::optional<TContentColorDefaults> TAnimate::GetContentColorDefaults() const
{
	return TContentColorDefaults{ TSystemColor::ControlFace, TSystemColor::ControlText };
}

HMODULE TAnimate::GetResHandle() const
{
	GetContext().CheckThread();
	return ResourceHandle_;
}

void TAnimate::SetResHandle(HMODULE Module)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (ResourceHandle_ == Module && Settings_.ResourceModule.empty())
		return;
	ResourceHandle_ = Module;
	Settings_.ResourceModule.clear();
	if (Opened_ && Settings_.FileName.empty())
		Reset();
}

void TAnimate::Project(const TSettings& Previous)
{
	if (!GetHandle() || GetMode() != TCreationMode::Runtime || Settings_ == Previous)
		return;
	if (Settings_.Timers != Previous.Timers || Settings_.Center != Previous.Center || Settings_.Transparent != Previous.Transparent)
	{
		RecreateHandle();
		return;
	}
	const TComponentRef<TAnimate> Self(*this);
	if (Settings_.FileName != Previous.FileName || Settings_.ResID != Previous.ResID || Settings_.ResName != Previous.ResName ||
		Settings_.ResourceModule != Previous.ResourceModule)
	{
		if (Settings_.FileName.empty() && !Settings_.ResID && Settings_.ResName.empty())
		{
			Settings_.Active = false;
			ReleaseClip(true);
			return;
		}
		OpenClip(true);
		if (!Self || !Opened_)
			return;
	}
	if (Settings_.Active)
		Play();
	else if (Previous.Active)
		Stop();
	else if (Opened_ && Settings_.StartFrame != Previous.StartFrame)
		Seek(Settings_.StartFrame);
}

void TAnimate::Play()
{
	CheckMutable();
	Play(Settings_.StartFrame, Settings_.StopFrame, Settings_.Repetitions);
}

void TAnimate::Play(int First, int Last, int Count)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	const TComponentRef<TAnimate> Self(*this);
	OpenClip();
	if (!Self || !Opened_)
		return;
	if (!Last)
		Last = Count_;
	if (First < 1 || Last < First || Last > Count_ || Count < 0)
		throw std::out_of_range("Invalid animation playback range.");
	if (!SendMessageW(GetHandle(), ACM_PLAY, Count ? Count : static_cast<WPARAM>(-1), MAKELPARAM(First - 1, Last - 1)))
		throw std::runtime_error("Could not start the animation.");
	Settings_.Active = true;
}

void TAnimate::Stop()
{
	CheckMutable();
	Settings_.Active = false;
	if (Opened_)
	{
		SendMessageW(GetHandle(), ACM_STOP, 0, 0);
		SendMessageW(GetHandle(), ACM_PLAY, 1, MAKELPARAM(Settings_.StartFrame - 1, Settings_.StartFrame - 1));
	}
}

void TAnimate::Seek(int Frame)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	const TComponentRef<TAnimate> Self(*this);
	OpenClip();
	if (!Self || !Opened_)
		return;
	if (Frame < 1 || Frame > Count_)
		throw std::out_of_range("Invalid animation frame.");
	SendMessageW(GetHandle(), ACM_PLAY, 1, MAKELPARAM(Frame - 1, Frame - 1));
	Settings_.Active = false;
}

void TAnimate::Reset()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	const TComponentRef<TAnimate> Self(*this);
	ReleaseClip(true);
	if (Self)
		Seek(1);
}

void TAnimate::Close()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Settings_.Active = false;
	ReleaseClip(true);
}

void TAnimate::NotifyPlayback(bool Started)
{
	if (Started == Playing_)
		return;
	Playing_ = Started;
	Settings_.Active = Started;
	Detail::ApplicationCallback(
		[&]
		{
			(Started ? OnStart_ : OnStop_).Invoke();
		});
}
