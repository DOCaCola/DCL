using TCapture = TProcessOutputCapture;
using TChannel = TProcessOutputStream;
constexpr TChannel PipeOut = TChannel::StandardOutput, PipeErr = TChannel::StandardError;

struct TPipeTestEvent
{
	HANDLE Handle;

	explicit TPipeTestEvent(const std::wstring& Name, bool Inheritable = false)
	{
		SECURITY_ATTRIBUTES Attributes{ sizeof(SECURITY_ATTRIBUTES), nullptr, Inheritable };
		Handle = CreateEventW(&Attributes, TRUE, FALSE, Name.empty() ? nullptr : Name.c_str());
		PROCESS_CHECK(Handle);
	}

	~TPipeTestEvent()
	{
		CloseHandle(Handle);
	}

	void Signal()
	{
		PROCESS_CHECK(SetEvent(Handle));
	}

	void Wait()
	{
		PROCESS_CHECK(WaitForSingleObject(Handle, 30000) == WAIT_OBJECT_0);
	}

	bool Signaled() const
	{
		return WaitForSingleObject(Handle, 0) == WAIT_OBJECT_0;
	}
};

struct TPipeChild : TProcessChildFixture
{
	TPipeTestEvent Go{ ReadyName + L"-go" }, Done{ ReadyName + L"-done" }, ErrorDone{ ReadyName + L"-stderr" },
		Sentinel{ ReadyName + L"-sentinel", true };

	explicit TPipeChild(std::wstring Mode)
		: TProcessChildFixture(37)
	{
		Input.resize(4);
		Input.push_back(std::move(Mode));
		Input.push_back(std::to_wstring(reinterpret_cast<UINT_PTR>(Sentinel.Handle)));
	}

	~TPipeChild()
	{
		SetEvent(ErrorDone.Handle);
		SetEvent(Go.Handle);
		std::error_code Ignored;
		std::filesystem::remove(Report.wstring() + L".handles", Ignored);
	}

	void Launch(TAsyncProcess& P, TCapture Mode)
	{
		Input.push_back(std::to_wstring(static_cast<int>(Mode)));
		Configure(P);
		P.OutputCapture = Mode;
		P.Execute();
		Observe(std::filesystem::current_path());
		PROCESS_CHECK(!Sentinel.Signaled());
	}

	HANDLE DuplicateWriter()
	{
		std::ifstream File(std::filesystem::path(Report.wstring() + L".handles"), std::ios::binary);
		HANDLE Remote{}, Duplicate{};
		PROCESS_CHECK(File.read(reinterpret_cast<char*>(&Remote), sizeof(Remote)));
		PROCESS_CHECK(DuplicateHandle(Independent, Remote, GetCurrentProcess(), &Duplicate, 0, FALSE, DUPLICATE_SAME_ACCESS));
		return Duplicate;
	}
};

void PumpPipe(HWND Window)
{
	auto M = NextProcessExit(Window);
	DispatchMessageW(&M);
}

std::vector<unsigned char> TakePipe(TAsyncProcess& P, TChannel Stream, std::size_t Limit = 65536)
{
	const auto Available = P.GetNumBytesAvailable(Stream);
	PROCESS_CHECK(Available <= 65536);
	std::vector<unsigned char> Result((std::min)(Available, Limit));
	PROCESS_CHECK(P.ReadAvailable(Stream, std::as_writable_bytes(std::span(Result))) == Result.size());
	return Result;
}

void AppendPipe(std::vector<unsigned char>& Target, std::vector<unsigned char> Part)
{
	Target.insert(Target.end(), Part.begin(), Part.end());
}

void CheckFlood(const std::vector<unsigned char>& Bytes, unsigned Seed)
{
	for (std::size_t I = 0; I < Bytes.size(); ++I)
	{
		if (Bytes[I] != DclProcessFixture::FloodByte(I, Seed))
		{
			PROCESS_CHECK(false);
		}
	}
}

void AsyncProcessPipeModes()
{
	using namespace DclProcessFixture;
	for (auto Mode : { TCapture::StandardOutput, TCapture::StandardError, TCapture::Separate, TCapture::Merged })
	{
		TUiContext Ui;
		TApplication App(Ui);
		const auto Before = TimerReceivers();
		auto P = MakeComponent<TAsyncProcess>(TConstructionContext(Ui));
		const DWORD Thread = GetCurrentThreadId();
		std::vector<unsigned char> Out, Err;
		unsigned Reads = 0, Ends = 0;
		const auto Pull = [&]
		{
			AppendPipe(Out, TakePipe(*P, PipeOut));
			AppendPipe(Err, TakePipe(*P, PipeErr));
		};
		P->GetOnReadData().BindRuntime(*P,
			[&](TComponent& Sender)
			{
				PROCESS_CHECK(&Sender == P.get() && P->Running && !P->ExitCode && !Ends && GetCurrentThreadId() == Thread);
				++Reads;
				PROCESS_CHECK(P->ReadAvailable(PipeOut, {}) == 0);
				if (Mode != TCapture::StandardOutput)
				{
					AppendPipe(Out, TakePipe(*P, PipeOut, 1));
					AppendPipe(Err, TakePipe(*P, PipeErr, 1));
				}
			});
		P->GetOnTerminate().BindRuntime(*P,
			[&](TComponent&)
			{
				PROCESS_CHECK(++Ends == 1 && !P->Running && P->ExitCode == 37 && GetCurrentThreadId() == Thread);
				if (Mode != TCapture::StandardOutput)
					Pull();
			});
		TPipeChild Child(L"short");
		Child.Launch(*P, Mode);
		auto Window = ProcessReceiver(Before);
		P->OutputCapture = TCapture::None;
		Child.Go.Signal();
		Child.Done.Wait();
		if (Mode == TCapture::Separate)
		{
			while (Out.size() < Output.size() || Err.size() < Error.size())
				PumpPipe(Window);
			PROCESS_CHECK(!Ends && P->Running && WaitForSingleObject(Child.Independent, 0) == WAIT_TIMEOUT);
		}
		Child.Finish();
		while (P->Running)
			PumpPipe(Window);
		PROCESS_CHECK(Reads && Ends == 1 && !App.GetLastException());
		if (Mode == TCapture::StandardOutput)
		{
			PROCESS_CHECK(P->GetNumBytesAvailable(PipeOut) == Output.size());
			P->Executable = (Child.Report.parent_path() / L"absent-process-image.exe").wstring();
			P->OutputCapture = TCapture::Separate;
			const auto Fail = [&]
			{
				try
				{
					P->Execute();
					PROCESS_CHECK(false);
				}
				catch (const std::system_error& E)
				{
					PROCESS_CHECK(E.code().value() == ERROR_FILE_NOT_FOUND);
				}
				PROCESS_CHECK(!P->Running && P->GetNumBytesAvailable(PipeOut) == Output.size());
			};
			Fail();
			const auto Handles = ParentHandleCount();
			Fail();
			PROCESS_CHECK(ParentHandleCount() == Handles && P->ExitCode == 37);
			Pull();
		}
		std::vector<unsigned char> ExpectedOut, ExpectedErr;
		if (Mode != TCapture::StandardError)
			ExpectedOut.assign(Output.begin(), Output.end());
		if (Mode == TCapture::Merged)
			ExpectedOut.insert(ExpectedOut.begin() + 3, Error.begin(), Error.end());
		if (Mode == TCapture::StandardError || Mode == TCapture::Separate)
			ExpectedErr.assign(Error.begin(), Error.end());
		PROCESS_CHECK(Out == ExpectedOut && Err == ExpectedErr);
	}
}

void AsyncProcessPressure(bool Cancel)
{
	using namespace DclProcessFixture;
	TUiContext Ui;
	TApplication App(Ui);
	const auto Before = TimerReceivers();
	auto P = MakeComponent<TAsyncProcess>(TConstructionContext(Ui));
	TPipeChild Child(L"flood");
	Child.Launch(*P, TCapture::Separate);
	auto Window = ProcessReceiver(Before);
	std::vector<unsigned char> Out, Err;
	Child.Go.Signal();
	// Exercise an unbound event. Consume stderr even while stdout stays full.
	while (P->GetNumBytesAvailable(PipeOut) < 65536 || Err.size() < FloodSize)
	{
		PumpPipe(Window);
		AppendPipe(Err, TakePipe(*P, PipeErr));
	}
	Child.ErrorDone.Wait();
	PROCESS_CHECK(!Child.Done.Signaled());
	constexpr UINT MarkerId = WM_USER + 73;
	PROCESS_CHECK(PostMessageW(Window, MarkerId, 0, 0));
	MSG Marker{};
	PROCESS_CHECK(GetMessageW(&Marker, Window, MarkerId, MarkerId) > 0 && Marker.message == MarkerId);
	DispatchMessageW(&Marker);
	if (Cancel)
		P->Cancel();
	else
		PROCESS_CHECK(SetEvent(Child.Release));
	AppendPipe(Out, TakePipe(*P, PipeOut));
	while (P->Running)
	{
		PumpPipe(Window);
		AppendPipe(Out, TakePipe(*P, PipeOut));
	}
	PROCESS_CHECK(P->ExitCode == (Cancel ? ERROR_CANCELLED : 37) && !App.GetLastException());
	PROCESS_CHECK(Err.size() == FloodSize && Out.size() >= 65536 && (Cancel || Out.size() == FloodSize));
	CheckFlood(Err, 129);
	CheckFlood(Out, 7);
}

void AsyncProcessPipeOrder()
{
	TUiContext Ui;
	TApplication App(Ui);
	const auto Before = TimerReceivers();
	auto P = MakeComponent<TAsyncProcess>(TConstructionContext(Ui));
	auto Peer = MakeComponent<TAsyncProcess>(TConstructionContext(Ui));
	TPipeChild First(L"short"), Second(L"empty"), Other(L"stdout");
	First.Launch(*P, TCapture::Separate);
	Other.Launch(*Peer, TCapture::Separate);
	auto Window = ProcessReceiver(Before);
	auto Receiver = MakeComponent<TComponent>(TConstructionContext(Ui));
	Peer->GetOnReadData().BindRuntime(*Receiver,
		[](TComponent&)
		{
			PROCESS_CHECK(false);
		});
	Receiver.reset();
	unsigned Ends = 0, Reads = 0;
	bool Inside = false;
	HANDLE Writer = First.DuplicateWriter();
	First.Go.Signal();
	First.Done.Wait();
	First.Finish();
	Other.Go.Signal();
	Other.Done.Wait();
	Other.Finish();
	P->GetOnReadData().BindRuntime(*P,
		[&](TComponent&)
		{
			PROCESS_CHECK(!Ends && P->Running && !Inside);
			Inside = true;
			++Reads;
			MSG M{};
			while (PeekMessageW(&M, Window, WM_APP, 0xBFFF, PM_REMOVE))
				DispatchMessageW(&M);
			PROCESS_CHECK(!Ends && P->Running);
			Inside = false;
		});
	P->GetOnTerminate().BindRuntime(*P,
		[&](TComponent&)
		{
			PROCESS_CHECK(!P->Running && P->ExitCode == 37);
			if (++Ends == 1)
			{
				PROCESS_CHECK(P->GetNumBytesAvailable(PipeOut) == DclProcessFixture::Output.size());
				Second.Launch(*P, TCapture::Merged);
				PROCESS_CHECK(!P->GetNumBytesAvailable(PipeOut));
				Second.Go.Signal();
				Second.Done.Wait();
				Second.Finish();
			}
		});
	while (Peer->Running || !Reads || P->GetNumBytesAvailable(PipeOut) != DclProcessFixture::Output.size())
		PumpPipe(Window);
	PROCESS_CHECK(P->Running && !P->ExitCode && !Ends && Peer->ExitCode == 37);
	PROCESS_CHECK(Peer->GetNumBytesAvailable(PipeOut) == DclProcessFixture::Output.size() && !Peer->GetNumBytesAvailable(PipeErr));
	P->Cancel(); // The direct child has exited, but a separate writer still holds the pipe open.
	PROCESS_CHECK(CloseHandle(Writer));
	while (P->Running)
		PumpPipe(Window);
	PROCESS_CHECK(Ends == 2 && !App.GetLastException());
}

void AsyncProcessPipeCancelTail()
{
	using namespace DclProcessFixture;
	TUiContext Ui;
	TApplication App(Ui);
	auto Before = TimerReceivers();
	auto P = MakeComponent<TAsyncProcess>(TConstructionContext(Ui));
	TPipeChild Child(L"hold");
	Child.Launch(*P, TCapture::Merged);
	auto Window = ProcessReceiver(Before);
	Child.Go.Signal();
	Child.Done.Wait();
	P->Cancel();
	while (P->Running)
		PumpPipe(Window);
	std::vector<unsigned char> Expected(Output.begin(), Output.end());
	Expected.insert(Expected.begin() + 3, Error.begin(), Error.end());
	PROCESS_CHECK(P->ExitCode == ERROR_CANCELLED && TakePipe(*P, PipeOut) == Expected && !App.GetLastException());
}

void AsyncProcessPipes()
{
	{
		TUiContext Ui;
		TApplication App(Ui);
		const auto Before = TimerReceivers();
		TProcessChildFixture Child(0);
		auto P = MakeComponent<TAsyncProcess>(TConstructionContext(Ui));
		P->Executable = Child.Image.wstring();
		const std::array<std::wstring_view, 1> Args{ L"echo-input" };
		P->Arguments = TStringList(Args);
		P->PipeInput = true;
		P->OutputCapture = TCapture::StandardOutput;
		P->Execute();
		const std::array<unsigned char, 4> Bytes{ 0, 1, 128, 255 };
		P->WriteInput(std::as_bytes(std::span(Bytes).first(2)));
		P->WriteInput(std::as_bytes(std::span(Bytes).last(2)));
		P->CloseInput();
		const auto Receiver = ProcessReceiver(Before);
		while (P->Running)
			PumpPipe(Receiver);
		PROCESS_CHECK(P->ExitCode == 0 && std::ranges::equal(TakePipe(*P, PipeOut), Bytes));
	}
	AsyncProcessPipeModes();
	AsyncProcessPipeCancelTail();
	AsyncProcessPressure(false);
	AsyncProcessPressure(true);
	AsyncProcessPipeOrder();
}

void AsyncProcessPipeTeardown()
{
	for (const auto Stop : { false, true })
	{
		TUiContext Ui;
		TApplication App(Ui);
		const auto Before = TimerReceivers();
		auto Owner = MakeComponent<TComponent>(TConstructionContext(Ui));
		auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
		Root->Visible = false;
		auto& P = Owner->Create<TAsyncProcess>();
		TPipeChild Child(L"broken");
		Child.Launch(P, TCapture::Separate);
		const auto Window = ProcessReceiver(Before);
		unsigned Notices = 0;
		P.GetOnReadData().BindRuntime(*Root,
			[&](TComponent&)
			{
				++Notices;
			});
		P.GetOnTerminate().BindRuntime(*Root,
			[&](TComponent&)
			{
				++Notices;
			});
		Child.Go.Signal();
		Child.Done.Wait();
		auto Queued = NextProcessExit(Window); // Hold the real read completion until after retirement.
		if (Stop)
		{
			PostQuitMessage(13);
			PROCESS_CHECK(App.Run(*Root) == 13 && !P.Running && !P.ExitCode && !P.GetNumBytesAvailable(PipeOut));
		}
		else
			Owner.reset();
		DispatchMessageW(&Queued);
		PROCESS_CHECK(!Notices && WaitForSingleObject(Child.Independent, 0) == WAIT_TIMEOUT);
		CheckDetachedHandles(Child.Independent);
		Child.ErrorDone.Signal();
		Child.Finish();
		PROCESS_CHECK(!App.GetLastException());
	}
	{
		TUiContext Ui;
		TApplication App(Ui);
		auto Before = TimerReceivers();
		auto P = MakeComponent<TAsyncProcess>(TConstructionContext(Ui));
		TPipeChild Child(L"hold");
		Child.Launch(*P, TCapture::Merged);
		auto Window = ProcessReceiver(Before);
		P->GetOnReadData().BindRuntime(*P,
			[&](TComponent&)
			{
				P.reset();
			});
		Child.Go.Signal();
		Child.Done.Wait();
		while (P)
			PumpPipe(Window);
		PROCESS_CHECK(WaitForSingleObject(Child.Independent, 0) == WAIT_TIMEOUT && !App.GetLastException());
		CheckDetachedHandles(Child.Independent);
		Child.Finish();
	}
	TUiContext Ui;
	TApplication App(Ui);
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	Root->Visible = false;
	auto& P = Root->Create<TAsyncProcess>();
	auto& Other = Root->Create<TAsyncProcess>();
	TPipeChild First(L"hold"), Peer(L"empty");
	First.Launch(P, TCapture::Merged);
	Peer.Launch(Other, TCapture::Separate);
	P.GetOnReadData().BindRuntime(P,
		[](TComponent&)
		{
			throw std::runtime_error("pipe readiness");
		});
	First.Go.Signal();
	First.Done.Wait();
	PROCESS_CHECK(App.Run(*Root) == 1 && !P.Running && !Other.Running && !P.ExitCode && !Other.ExitCode);
	PROCESS_CHECK(App.GetLastException());
	try
	{
		std::rethrow_exception(App.GetLastException());
	}
	catch (const std::runtime_error& E)
	{
		PROCESS_CHECK(std::string_view(E.what()) == "pipe readiness");
	}
	CheckDetachedHandles(First.Independent);
	CheckDetachedHandles(Peer.Independent);
	Peer.Go.Signal();
	First.Finish();
	Peer.Finish();
}
