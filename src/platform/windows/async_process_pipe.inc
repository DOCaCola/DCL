// Included in the native process implementation's Detail namespace.
enum class TProcessWake : LPARAM
{
	Exit,
	Output,
	Error,
	Refresh,
	Input
};

struct TProcessPost
{
	HWND Window;
	UINT_PTR Token;
	TProcessWake Reason;

	void Send() const noexcept
	{
		if (!PostMessageW(Window, TTimerService::ProcessMessage, Token, static_cast<LPARAM>(Reason)))
			FatalNativeCleanup();
	}

	static void CALLBACK Post(PTP_CALLBACK_INSTANCE, void* Context, PTP_WAIT, TP_WAIT_RESULT) noexcept
	{
		static_cast<const TProcessPost*>(Context)->Send();
	}
};

struct TProcessWait
{
	TProcessPost Post;
	PTP_WAIT Wait;

	explicit TProcessWait(TProcessPost PostValue)
		: Post(PostValue)
		, Wait(CreateThreadpoolWait(TProcessPost::Post, &Post, nullptr))
	{
		if (!Wait)
			NativeError("Create process notification wait");
	}

	TProcessWait(const TProcessWait&) = delete;

	void Disarm() noexcept
	{
		SetThreadpoolWait(Wait, nullptr, nullptr);
	}

	~TProcessWait()
	{
		Disarm();
		WaitForThreadpoolWaitCallbacks(Wait, TRUE);
		CloseThreadpoolWait(Wait);
	}
};

struct TProcessHandleCloser
{
	void operator()(HANDLE Handle) const noexcept
	{
		if (!CloseHandle(Handle))
			FatalNativeCleanup();
	}
};

using TProcessHandle = std::unique_ptr<void, TProcessHandleCloser>;

TProcessHandle ProcessFile(HANDLE Handle, const char* Operation)
{
	if (Handle == INVALID_HANDLE_VALUE)
		NativeError(Operation);
	return TProcessHandle(Handle);
}

struct TProcessFifo
{
	std::array<std::byte, 64 * 1024> Bytes;
	std::size_t Head = 0, Size = 0;

	void Append(std::span<const std::byte> Data) noexcept
	{
		const auto Tail = (Head + Size) % Bytes.size();
		const auto First = (std::min)(Bytes.size() - Tail, Data.size());
		std::copy_n(Data.begin(), First, Bytes.begin() + Tail);
		std::copy(Data.begin() + First, Data.end(), Bytes.begin());
		Size += Data.size();
	}

	std::size_t Read(std::span<std::byte> Target) noexcept
	{
		const auto Count = (std::min)(Size, Target.size());
		if (!Count)
			return 0;
		const auto First = (std::min)(Bytes.size() - Head, Count);
		std::copy_n(Bytes.begin() + Head, First, Target.begin());
		std::copy_n(Bytes.begin(), Count - First, Target.begin() + First);
		Head = (Head + Count) % Bytes.size();
		Size -= Count;
		return Count;
	}
};

struct TProcessPipe
{
	TProcessHandle Pipe, Event;
	OVERLAPPED Operation{};
	TProcessWait Signal;
	bool Busy = false;

	TProcessPipe(TProcessPost Post, DWORD Direction, TProcessHandle& Child)
		: Signal(Post)
	{
		GUID Id;
		const auto Status = CoCreateGuid(&Id);
		if (FAILED(Status))
			throw std::system_error(static_cast<int>(Status), std::system_category(), "Create process pipe identity");
		wchar_t Text[40];
		StringFromGUID2(Id, Text, 40);
		const std::wstring Name = std::wstring(LR"(\\.\pipe\Dcl-)") + Text;
		Pipe = ProcessFile(CreateNamedPipeW(Name.c_str(), Direction | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE,
							   PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, 0, 16 * 1024, 0, nullptr),
			"Create process pipe");
		SECURITY_ATTRIBUTES Inherit{ sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE };
		Child = ProcessFile(
			CreateFileW(Name.c_str(), Direction == PIPE_ACCESS_INBOUND ? GENERIC_WRITE : GENERIC_READ, 0, &Inherit, OPEN_EXISTING, 0, nullptr),
			"Open child pipe endpoint");
		Event.reset(CreateEventW(nullptr, TRUE, FALSE, nullptr));
		if (!Event)
			NativeError("Create process pipe event");
		Operation.hEvent = Event.get();
		// The child endpoint is already connected by CreateFileW.
		if (!ConnectNamedPipe(Pipe.get(), &Operation) && GetLastError() != ERROR_PIPE_CONNECTED)
			NativeError("Connect process pipe");
	}

	void Cancel() noexcept
	{
		Signal.Disarm();
		if (Busy)
		{
			if (!CancelIoEx(Pipe.get(), &Operation) && GetLastError() != ERROR_NOT_FOUND)
				FatalNativeCleanup();
			DWORD Ignored;
			// Even if cancellation lost the race, wait for the kernel to release Operation and Transfer.
			GetOverlappedResult(Pipe.get(), &Operation, &Ignored, TRUE);
		}
	}
};

struct TProcessReader : TProcessPipe
{
	std::unique_ptr<TProcessFifo> Fifo = std::make_unique<TProcessFifo>();
	std::array<std::byte, 16 * 1024> Transfer;
	bool Eof = false;

	TProcessReader(TProcessPost Post, TProcessHandle& Writer)
		: TProcessPipe(Post, PIPE_ACCESS_INBOUND, Writer)
	{
	}

	void Start()
	{
		if (Busy || Eof || Fifo->Size == Fifo->Bytes.size())
			return;
		Operation = {};
		Operation.hEvent = Event.get();
		if (!ResetEvent(Event.get()))
			NativeError("Reset process pipe event");
		const auto Space = static_cast<DWORD>((std::min)(Transfer.size(), Fifo->Bytes.size() - Fifo->Size));
		Busy = true;
		if (ReadFile(Pipe.get(), Transfer.data(), Space, nullptr, &Operation))
		{
			Signal.Post.Send();
			return;
		}
		const auto Error = GetLastError();
		if (Error == ERROR_IO_PENDING)
		{
			SetThreadpoolWait(Signal.Wait, Event.get(), nullptr);
			return;
		}
		Busy = false;
		if (Error == ERROR_BROKEN_PIPE)
			Eof = true;
		else
			throw std::system_error(static_cast<int>(Error), std::system_category(), "Start process pipe read");
	}

	bool Collect()
	{
		if (!Busy)
			return false;
		DWORD Count = 0;
		if (!GetOverlappedResult(Pipe.get(), &Operation, &Count, FALSE))
		{
			const auto Error = GetLastError();
			if (Error == ERROR_IO_INCOMPLETE)
				return false;
			Busy = false;
			if (Error == ERROR_BROKEN_PIPE)
			{
				Eof = true;
				return false;
			}
			throw std::system_error(static_cast<int>(Error), std::system_category(), "Read process output");
		}
		Busy = false;
		Fifo->Append(std::span(Transfer).first(Count));
		return Count != 0;
	}

	~TProcessReader()
	{
		Cancel();
	}
};

struct TProcessWriter : TProcessPipe
{
	std::deque<std::vector<std::byte>> Pending;
	std::size_t Offset = 0;
	bool Closing = false;

	TProcessWriter(TProcessPost Post, TProcessHandle& Reader)
		: TProcessPipe(Post, PIPE_ACCESS_OUTBOUND, Reader)
	{
	}

	~TProcessWriter()
	{
		Cancel();
	}

	void Start()
	{
		if (Busy)
			return;
		if (Pending.empty())
		{
			if (Closing)
				Pipe.reset();
			return;
		}
		Operation = {};
		Operation.hEvent = Event.get();
		if (!ResetEvent(Event.get()))
			NativeError("Reset process input event");
		const auto Bytes = std::span(Pending.front()).subspan(Offset);
		const auto Count = static_cast<DWORD>((std::min)(Bytes.size(), std::size_t{ 65536 }));
		if (WriteFile(Pipe.get(), Bytes.data(), Count, nullptr, &Operation))
		{
			Busy = true;
			Signal.Post.Send();
			return;
		}
		if (GetLastError() == ERROR_IO_PENDING)
		{
			Busy = true;
			SetThreadpoolWait(Signal.Wait, Event.get(), nullptr);
			return;
		}
		FinishError(GetLastError());
	}

	void FinishError(DWORD Error)
	{
		Closing = true;
		Pending.clear();
		Pipe.reset();
		if (Error != ERROR_BROKEN_PIPE && Error != ERROR_NO_DATA)
			throw std::system_error(Error, std::system_category(), "Write process input");
	}

	void Collect()
	{
		if (!Busy)
			return;
		DWORD Count{};
		if (!GetOverlappedResult(Pipe.get(), &Operation, &Count, FALSE))
		{
			const auto Error = GetLastError();
			if (Error == ERROR_IO_INCOMPLETE)
				return;
			Busy = false;
			FinishError(Error);
			return;
		}
		Busy = false;
		Offset += Count;
		if (Offset == Pending.front().size())
		{
			Pending.pop_front();
			Offset = 0;
		}
		Start();
	}
};

struct TProcessStartup
{
	STARTUPINFOEXW Info{};
	std::array<TProcessHandle, 2> Writers;
	TProcessHandle ChildInput, NullOutput;
	std::vector<std::byte> Storage;

	TProcessStartup()
	{
		Info.StartupInfo.cb = sizeof(STARTUPINFOW);
	}

	~TProcessStartup()
	{
		if (Info.lpAttributeList)
			DeleteProcThreadAttributeList(Info.lpAttributeList);
	}

	void Configure(TProcessOutputCapture Mode)
	{
		SECURITY_ATTRIBUTES Inherit{ sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE };
		const auto Null = [&](DWORD Access)
		{
			return ProcessFile(CreateFileW(L"NUL", Access, FILE_SHARE_READ | FILE_SHARE_WRITE, &Inherit, OPEN_EXISTING, 0, nullptr),
				"Open child standard NUL handle");
		};
		if (!ChildInput)
			ChildInput = Null(GENERIC_READ);
		if (!Writers[0] || (!Writers[1] && Mode != TProcessOutputCapture::Merged))
			NullOutput = Null(GENERIC_WRITE);
		auto& Standard = Info.StartupInfo;
		Standard.cb = sizeof(Info);
		Standard.dwFlags = STARTF_USESTDHANDLES;
		Standard.hStdInput = ChildInput.get();
		Standard.hStdOutput = Writers[0] ? Writers[0].get() : NullOutput.get();
		Standard.hStdError = Mode == TProcessOutputCapture::Merged ? Standard.hStdOutput : (Writers[1] ? Writers[1].get() : NullOutput.get());
		ChildHandles = { Standard.hStdInput, Standard.hStdOutput, Standard.hStdError };
		SIZE_T Bytes = 0;
		InitializeProcThreadAttributeList(nullptr, 1, 0, &Bytes);
		if (GetLastError() != ERROR_INSUFFICIENT_BUFFER)
			NativeError("Size child handle list");
		Storage.resize(Bytes);
		auto List = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(Storage.data());
		if (!InitializeProcThreadAttributeList(List, 1, 0, &Bytes))
			NativeError("Initialize child handle list");
		Info.lpAttributeList = List;
		// The attribute value must remain live until process creation returns.
		const auto Count = Standard.hStdOutput == Standard.hStdError ? 2U : 3U;
		if (!UpdateProcThreadAttribute(List, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, ChildHandles.data(), Count * sizeof(HANDLE), nullptr, nullptr))
			NativeError("Set child handle list");
	}

	std::array<HANDLE, 3> ChildHandles{};
};
