#define PROCESS_CHECK(E)                                                                                                                             \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool Passed = static_cast<bool>(E);                                                                                                    \
		CHECK(Passed);                                                                                                                               \
		if (!Passed)                                                                                                                                 \
			throw TScenarioFailure{};                                                                                                                \
	}                                                                                                                                                \
	while (false)

struct TProcessChildFixture
{
	static inline unsigned Sequence = 0;
	std::filesystem::path Image, Report;
	std::wstring ReadyName, ReleaseName;
	HANDLE Ready = nullptr, Release = nullptr, Independent = nullptr;
	std::vector<std::wstring> Input;
	DWORD Expected;

	explicit TProcessChildFixture(DWORD Code, bool Immediate = false)
		: Expected(Code)
	{
		wchar_t Path[32768];
		const auto Size = GetModuleFileNameW(nullptr, Path, 32768);
		PROCESS_CHECK(Size && Size < 32768);
		Image = std::filesystem::path(Path).parent_path() / L"dcl_async_process_test_child.exe";
		const auto Name = L"DclAsync-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(++Sequence);
		ReadyName = L"Local\\" + Name + L"-ready";
		ReleaseName = L"Local\\" + Name + L"-release";
		Report = std::filesystem::absolute(std::filesystem::path(DCL_TEST_WORK_ROOT)) / (Name + L".bin");
		std::filesystem::create_directories(Report.parent_path());
		std::filesystem::remove(Report);
		Ready = CreateEventW(nullptr, TRUE, FALSE, ReadyName.c_str());
		Release = CreateEventW(nullptr, TRUE, Immediate, ReleaseName.c_str());
		PROCESS_CHECK(Ready && Release);
		Input = { ReadyName, ReleaseName, Report.wstring(), std::to_wstring(Code), L"two words", L"", LR"(a\\"b)", LR"(tail\)", L"\u03a9",
			L"duplicate", L"duplicate", L"" };
	}

	~TProcessChildFixture()
	{
		SetEvent(Release);
		if (Independent)
			CloseHandle(Independent);
		CloseHandle(Ready);
		CloseHandle(Release);
		std::error_code Ignored;
		std::filesystem::remove(Report, Ignored);
	}

	TStringList Arguments() const
	{
		std::vector<std::wstring_view> Views(Input.begin(), Input.end());
		return TStringList(Views);
	}

	void Configure(TAsyncProcess& P) const
	{
		P.Executable = Image.wstring();
		P.Arguments = Arguments();
	}

	void Observe(const std::filesystem::path& Directory, bool Held = true)
	{
		PROCESS_CHECK(WaitForSingleObject(Ready, 30000) == WAIT_OBJECT_0);
		std::ifstream File(Report, std::ios::binary);
		DWORD Header[4]{};
		PROCESS_CHECK(File.read(reinterpret_cast<char*>(Header), sizeof(Header)) && !Header[2] && !Header[3]);
		std::printf("ASYNC_CHILD pid=%lu console_cp=%lu console_window=%lu\n", Header[0], Header[2], Header[3]);
		std::wstring ExpectedText;
		const auto Append = [&](const std::wstring& Value)
		{
			ExpectedText += Value;
			ExpectedText.push_back(0);
		};
		Append(Directory.wstring());
		Append(Image.wstring());
		for (const auto& Arg : Input)
			Append(Arg);
		std::vector<char> Bytes{ std::istreambuf_iterator<char>(File), std::istreambuf_iterator<char>() };
		PROCESS_CHECK(Bytes.size() == ExpectedText.size() * sizeof(wchar_t) && !std::memcmp(Bytes.data(), ExpectedText.data(), Bytes.size()));
		if (Held)
		{
			Independent = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_INFORMATION | PROCESS_DUP_HANDLE, FALSE, Header[0]);
			PROCESS_CHECK(Independent && WaitForSingleObject(Independent, 0) == WAIT_TIMEOUT);
			unsigned Windows = 0;
			EnumThreadWindows(
				Header[1],
				+[](HWND, LPARAM Data) -> BOOL
				{
					++*reinterpret_cast<unsigned*>(Data);
					return TRUE;
				},
				reinterpret_cast<LPARAM>(&Windows));
			std::printf("ASYNC_CHILD_HELD pid=%lu thread_windows=%u\n", Header[0], Windows);
			PROCESS_CHECK(!Windows);
		}
	}

	void Finish()
	{
		PROCESS_CHECK(SetEvent(Release) && WaitForSingleObject(Independent, 30000) == WAIT_OBJECT_0);
		DWORD Code;
		PROCESS_CHECK(GetExitCodeProcess(Independent, &Code) && Code == Expected);
	}
};

MSG NextProcessExit(HWND Window)
{
	MSG Message{};
	PROCESS_CHECK(GetMessageW(&Message, Window, WM_APP, 0xBFFF) > 0 && Message.hwnd == Window && Message.wParam != 0);
	return Message;
}

HWND ProcessReceiver(const std::set<HWND>& Before)
{
	auto Windows = TimerReceivers();
	for (const auto Old : Before)
		Windows.erase(Old);
	PROCESS_CHECK(Windows.size() == 1 && !IsWindowVisible(*Windows.begin()));
	return *Windows.begin();
}

DWORD ParentHandleCount()
{
	DWORD Count = 0;
	PROCESS_CHECK(GetProcessHandleCount(GetCurrentProcess(), &Count));
	return Count;
}

void AsyncProcessLifecycle()
{
	TUiContext Ui;
	TApplication App(Ui);
	const auto Before = TimerReceivers();
	auto Process = MakeComponent<TAsyncProcess>(TConstructionContext(Ui));
	auto& P = *Process;
	PROCESS_CHECK(!P.Running && !P.ExitCode && P.Arguments.GetCount() == 0 && P.Executable.empty() && P.WorkingDirectory.empty());
	P.Cancel();
	P.Executable = L"relative.exe";
	PROCESS_CHECK(Throws<std::invalid_argument>(
		[&]
		{
			P.Execute();
		}));
	TProcessChildFixture First(259), Second(23), Peer(9, true);
	const auto Cwd = std::filesystem::current_path();
	First.Configure(P);
	P.WorkingDirectory = First.Report.parent_path().wstring();
	const auto Thread = GetCurrentThreadId();
	unsigned Calls = 0;
	P.GetOnTerminate().BindRuntime(P,
		[&](TComponent& Sender)
		{
			++Calls;
			PROCESS_CHECK(&Sender == &P && GetCurrentThreadId() == Thread && !P.Running);
			if (Calls == 1)
			{
				PROCESS_CHECK(P.ExitCode == 259);
				P.Execute();
				PROCESS_CHECK(P.Running && !P.ExitCode);
			}
			else
				PROCESS_CHECK(Calls == 2 && P.ExitCode == ERROR_CANCELLED);
		});
	P.Execute();
	const auto Window = ProcessReceiver(Before);
	PROCESS_CHECK(Throws<std::logic_error>(
		[&]
		{
			P.Execute();
		}));
	First.Observe(First.Report.parent_path());
	auto Other = MakeComponent<TAsyncProcess>(TConstructionContext(Ui));
	Peer.Configure(*Other);
	auto Receiver = MakeComponent<TComponent>(TConstructionContext(Ui));
	Other->GetOnTerminate().BindRuntime(*Receiver,
		[](TComponent&)
		{
			PROCESS_CHECK(false);
		});
	Other->Execute();
	Receiver.reset();
	Peer.Observe(Cwd, false);
	auto PeerExit = NextProcessExit(Window);
	DispatchMessageW(&PeerExit);
	PROCESS_CHECK(!Other->Running && Other->ExitCode == 9 && P.Running);
	Second.Configure(P);
	P.WorkingDirectory = L"";
	First.Finish();
	P.Cancel();
	PROCESS_CHECK(P.Running && !P.ExitCode && !Calls);
	auto Old = NextProcessExit(Window);
	DispatchMessageW(&Old);
	DispatchMessageW(&Old);
	PROCESS_CHECK(P.Running && Calls == 1);
	Second.Observe(Cwd);
	P.Cancel();
	P.Cancel();
	auto Canceled = NextProcessExit(Window);
	DispatchMessageW(&Canceled);
	DispatchMessageW(&Canceled);
	PROCESS_CHECK(!P.Running && Calls == 2 && !App.GetLastException());
	P.Executable = (First.Report.parent_path() / L"absent-process-image.exe").wstring();
	const auto CheckMissingImage = [&]
	{
		try
		{
			P.Execute();
			PROCESS_CHECK(false);
		}
		catch (const std::system_error& E)
		{
			PROCESS_CHECK(E.code().value() == ERROR_FILE_NOT_FOUND);
		}
		PROCESS_CHECK(P.ExitCode == ERROR_CANCELLED && !P.Running);
	};
	// Warm the native missing-image path before measuring retained handles.
	CheckMissingImage();
	const auto Handles = ParentHandleCount();
	CheckMissingImage();
	PROCESS_CHECK(ParentHandleCount() == Handles);
	Peer.Configure(P);
	P.GetOnTerminate().BindRuntime(P,
		[&](TComponent&)
		{
			Process.reset();
		});
	P.Execute();
	auto Last = NextProcessExit(Window);
	DispatchMessageW(&Last);
	PROCESS_CHECK(!Process && !App.GetLastException());
}

void CheckDetachedHandles(HANDLE Independent)
{
	const auto Pid = GetProcessId(Independent);

	struct TSnapshot
	{
		HPSS Capture{};
		HPSSWALK Marker{};

		~TSnapshot()
		{
			if (Marker)
				PssWalkMarkerFree(Marker);
			if (Capture)
				PssFreeSnapshot(GetCurrentProcess(), Capture);
		}
	} Scan;

	PROCESS_CHECK(PssCaptureSnapshot(GetCurrentProcess(), PSS_CAPTURE_HANDLES | PSS_CAPTURE_HANDLE_TYPE_SPECIFIC_INFORMATION, 0, &Scan.Capture) ==
		ERROR_SUCCESS);
	PROCESS_CHECK(PssWalkMarkerCreate(nullptr, &Scan.Marker) == ERROR_SUCCESS);
	unsigned Children = 0;
	PSS_HANDLE_ENTRY Entry{};
	DWORD Result;
	while ((Result = PssWalkSnapshot(Scan.Capture, PSS_WALK_HANDLES, Scan.Marker, &Entry, sizeof(Entry))) == ERROR_SUCCESS)
	{
		if (Entry.ObjectType == PSS_OBJECT_TYPE_PROCESS && Entry.TypeSpecificInformation.Process.ProcessId == Pid)
		{
			PROCESS_CHECK(Entry.Handle == Independent);
			++Children;
		}
		PROCESS_CHECK(Entry.ObjectType != PSS_OBJECT_TYPE_THREAD || Entry.TypeSpecificInformation.Thread.ProcessId != Pid);
	}
	PROCESS_CHECK(Result == ERROR_NO_MORE_ITEMS && Children == 1);
}

void AsyncProcessDetach()
{
	const auto Cwd = std::filesystem::current_path();
	for (bool StopSession : { false, true })
		for (bool AlreadyExited : { false, true })
		{
			TUiContext Ui;
			TApplication App(Ui);
			const auto Before = TimerReceivers();
			auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
			Root->Visible = false;
			auto Owner = MakeComponent<TComponent>(TConstructionContext(Ui));
			auto& P = Owner->Create<TAsyncProcess>();
			TProcessChildFixture Child(17);
			Child.Configure(P);
			unsigned Calls = 0;
			P.GetOnTerminate().BindRuntime(*Root,
				[&](TComponent&)
				{
					++Calls;
				});
			P.Execute();
			Child.Observe(Cwd);
			const auto Window = ProcessReceiver(Before);
			const auto QueueExit = [&]
			{
				Child.Finish();
				MSG Pending{};
				while (!PeekMessageW(&Pending, Window, WM_APP, 0xBFFF, PM_NOREMOVE))
					PROCESS_CHECK(WaitMessage());
			};
			if (StopSession && AlreadyExited)
			{
				auto& Events = Root->Create<TApplicationEvents>();
				Events.GetOnIdle().BindRuntime(Events,
					[&](TComponent&, bool&)
					{
						QueueExit();
						Root->Close();
					});
				PROCESS_CHECK(App.Run(*Root) == 0 && !P.Running && !P.ExitCode);
			}
			else if (StopSession)
			{
				PostQuitMessage(19);
				PROCESS_CHECK(App.Run(*Root) == 19 && !P.Running && !P.ExitCode);
			}
			else
			{
				if (AlreadyExited)
					QueueExit();
				Owner.reset();
			}
			if (AlreadyExited)
			{
				MSG Pending{};
				PROCESS_CHECK(PeekMessageW(&Pending, Window, WM_APP, 0xBFFF, PM_REMOVE));
				DispatchMessageW(&Pending);
			}
			else
				PROCESS_CHECK(WaitForSingleObject(Child.Independent, 0) == WAIT_TIMEOUT);
			CheckDetachedHandles(Child.Independent);
			if (!AlreadyExited)
				Child.Finish();
			MSG Extra{};
			PROCESS_CHECK(!PeekMessageW(&Extra, Window, WM_APP, 0xBFFF, PM_REMOVE) && !Calls && !App.GetLastException());
		}
	{
		TUiContext Ui;
		TApplication App(Ui);
		auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
		RealizeHost(*Root, TDesktopPolicy::Hidden);
		auto Outer = RetirementDialog(Ui, *Root), Inner = RetirementDialog(Ui, *Outer);
		auto& Hooks = Root->Create<TApplicationEvents>();
		auto& P = Root->Create<TAsyncProcess>();
		TProcessChildFixture Child(11);
		Child.Configure(P);
		P.Execute();
		Child.Observe(Cwd);
		unsigned Opens = 0, Calls = 0;
		P.GetOnTerminate().BindRuntime(P,
			[&](TComponent&)
			{
				++Calls;
			});
		Hooks.GetOnModalBegin().BindRuntime(Hooks,
			[&](TComponent&)
			{
				if (++Opens == 2)
					Inner->FinishModal(TModalResult::Accepted);
			});
		TModalRetirementActor Actor;
		Actor.Attach(*Outer);
		Actor.Call = [&]
		{
			PROCESS_CHECK(Inner->ShowModal(*Outer, SW_HIDE) == TModalResult::Accepted && P.Running);
			Outer->FinishModal(TModalResult::Accepted);
		};
		Actor.Post();
		PROCESS_CHECK(Outer->ShowModal(*Root, SW_HIDE) == TModalResult::Accepted);
		Actor.CheckError();
		PROCESS_CHECK(!P.Running && !P.ExitCode && !Calls && WaitForSingleObject(Child.Independent, 0) == WAIT_TIMEOUT);
		CheckDetachedHandles(Child.Independent);
		Child.Finish();
	}
	{
		TUiContext Ui;
		TApplication App(Ui);
		auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
		Root->Visible = false;
		auto& P = Root->Create<TAsyncProcess>();
		TProcessChildFixture First(8, true), Replacement(18);
		const auto Before = TimerReceivers();
		First.Configure(P);
		unsigned Calls = 0;
		P.GetOnTerminate().BindRuntime(P,
			[&](TComponent&)
			{
				++Calls;
				Replacement.Configure(P);
				P.Execute();
				throw std::runtime_error("process completion");
			});
		P.Execute();
		const auto Window = ProcessReceiver(Before);
		auto& Hooks = Root->Create<TApplicationEvents>();
		Hooks.GetOnMessage().BindRuntime(Hooks,
			[&](TComponent&, const MSG& Message, bool&)
			{
				PROCESS_CHECK(Message.hwnd != Window);
			});
		PROCESS_CHECK(App.Run(*Root) == 1 && Calls == 1 && !P.Running && !P.ExitCode);
		auto Error = App.GetLastException();
		PROCESS_CHECK(Error);
		try
		{
			std::rethrow_exception(Error);
		}
		catch (const std::runtime_error& E)
		{
			PROCESS_CHECK(std::string_view(E.what()) == "process completion");
		}
		Replacement.Observe(Cwd);
		CheckDetachedHandles(Replacement.Independent);
		Replacement.Finish();
	}
}

#include "async_process_pipe_tests.inc"
#undef PROCESS_CHECK

class TAsyncProcessTestForm final : public TForm
{
public:
	explicit TAsyncProcessTestForm(TConstructionKey Key)
		: TForm(Key)
	{
	}

	unsigned Calls = 0;

	void OutputReady(TComponent& Sender)
	{
		CHECK(Sender.GetOwner() == this);
	}

	void Exited(TComponent& Sender)
	{
		CHECK(Sender.GetOwner() == this);
		++Calls;
	}
};

void AsyncProcessDocument(bool Capture = false)
{
	const auto Receivers = TimerReceivers();
	TUiContext Ui;
	TProcessChildFixture Child(37, true);
	for (auto Mode : { TConstructionMode::Design(), TConstructionMode::Runtime() })
	{
		TLoadCoordinator Load(Ui, Mode);
		auto P = MakeComponent<TAsyncProcess>(Load.GetConstructionContext());
		Child.Configure(*P);
		if (Capture)
			P->OutputCapture = TProcessOutputCapture::Separate;
		CHECK(Throws<std::logic_error>(
			[&]
			{
				P->Execute();
			}));
		Load.Commit();
		if (Mode.GetCreationMode() == TCreationMode::Design)
			CHECK(Throws<std::logic_error>(
				[&]
				{
					P->Execute();
				}));
		CHECK(!P->Running && !P->ExitCode && TimerReceivers() == Receivers && WaitForSingleObject(Child.Ready, 0) == WAIT_TIMEOUT);
	}
	constexpr auto RootId = "00000000000000000000000000000001", ProcessId = "00000000000000000000000000000002";
	TFormNode Root, Process;
	Root.Id = RootId;
	Root.Class = "TForm";
	Root.Name = "ChildHost";
	Root.HasParent = true;
	Root.Components = { ProcessId };
	Root.Properties.emplace_back("Visible", false);
	Process.Id = ProcessId;
	Process.Class = "TAsyncProcess";
	Process.Name = "Child";
	const auto Encode = [](const std::filesystem::path& Text)
	{
		auto Bytes = Text.u8string();
		return std::string(Bytes.begin(), Bytes.end());
	};
	std::vector<std::string> Strings;
	for (const auto& Arg : Child.Input)
		Strings.push_back(Encode(Arg));
	std::vector<std::string_view> Views(Strings.begin(), Strings.end());
	Process.Properties = { { "Executable", Encode(Child.Image) }, { "Arguments", TFormStringList(Views) }, { "WorkingDirectory", std::string(".") } };
	Process.Events.emplace_back("OnTerminate", "ChildExited");
	TFormDocument Document;
	auto& Data = Document.GetData();
	Data.Root = RootId;
	Data.Nodes = { Root, Process };
	Data.ZOrder.emplace_back(RootId);
	const auto Components = GetBuiltinFormComponents();
	const auto& Catalog = Components->GetCatalog();
	auto Invalid = Document;
	Invalid.GetData().Nodes.back().Properties.emplace_back("OutputCapture", std::int64_t{ 5 });
	CHECK(Throws<TFormError>(
		[&]
		{
			(void)NormalizeForm(Invalid, Catalog);
		}));
	if (Capture)
	{
		auto& Node = Document.GetData().Nodes.back();
		Node.Properties.emplace_back("OutputCapture", std::int64_t{ 3 });
		Node.Events.emplace_back("OnReadData", "OutputReady");
	}
	const auto Bytes = WriteForm(Document, Catalog);
	CHECK(Bytes.find("\"Running\"") == Bytes.npos && Bytes.find("\"ExitCode\"") == Bytes.npos);
	TTypedFormRuntimeAdapter<TAsyncProcessTestForm> Adapter(+[](TAsyncProcessTestForm&, THandlerTable<TAsyncProcessTestForm>& Table)
		{
			Table.Register<&TAsyncProcessTestForm::OutputReady>("OutputReady");
			Table.Register<&TAsyncProcessTestForm::Exited>("ChildExited");
		});
	TFormLoadOptions Options;
	Options.Components = Components;
	Options.RuntimeAdapter = &Adapter;
	auto Loaded = Capture ? LoadForm(Ui, Bytes, Options) : LoadForm(Ui, Document, Options);
	auto& P = *Loaded.GetReference<TAsyncProcess>(ProcessId).Get();
	auto& Form = static_cast<TAsyncProcessTestForm&>(Loaded.GetRoot());
	Form.Realize();
	CHECK(P.OutputCapture == (Capture ? TProcessOutputCapture::Separate : TProcessOutputCapture::None));
	CHECK(P.GetOnReadData().GetBindingKind() == (Capture ? TEventBindingKind::Named : TEventBindingKind::Empty));
	CHECK(!Form.Calls && !P.Running && P.Arguments == Child.Arguments() && TimerReceivers() == Receivers && !std::filesystem::exists(Child.Report));
	P.Execute();
	Child.Observe(std::filesystem::current_path(), false);
	const auto Window = ProcessReceiver(Receivers);
	while (P.Running)
		PumpPipe(Window);
	CHECK(Form.Calls == 1 && P.ExitCode == 37 && WriteForm(CaptureForm(Loaded).GetDocument(), Catalog) == Bytes);
}
