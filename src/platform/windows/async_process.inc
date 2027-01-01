namespace Detail
{
#include "async_process_pipe.inc"

	struct TProcessRun
	{
		TProcessHandle Process;
		std::unique_ptr<TProcessWriter> Input;
		std::array<std::unique_ptr<TProcessReader>, 2> Readers;
		TProcessWait Exit;
		std::optional<DWORD> ExitCode;
		bool CancelRequested = false, InHandler = false, Notify = false, RefreshPosted = false;

		TProcessRun(HWND Window, UINT_PTR Token)
			: Exit({ Window, Token, TProcessWake::Exit })
		{
		}

		void Refresh() noexcept
		{
			if (RefreshPosted)
				return;
			RefreshPosted = true;
			TProcessPost{ Exit.Post.Window, Exit.Post.Token, TProcessWake::Refresh }.Send();
		}

		void Configure(TProcessOutputCapture Mode, TProcessStartup& Startup, bool PipeInput)
		{
			if (PipeInput)
				Input = std::make_unique<TProcessWriter>(TProcessPost{ Exit.Post.Window, Exit.Post.Token, TProcessWake::Input }, Startup.ChildInput);
			for (std::size_t I = 0; I < Readers.size(); ++I)
			{
				if (Mode == TProcessOutputCapture::None || (I == 0 && Mode == TProcessOutputCapture::StandardError) ||
					(I == 1 && Mode != TProcessOutputCapture::Separate && Mode != TProcessOutputCapture::StandardError))
					continue;
				TProcessPost Post{ Exit.Post.Window, Exit.Post.Token, I == 0 ? TProcessWake::Output : TProcessWake::Error };
				Readers[I] = std::make_unique<TProcessReader>(Post, Startup.Writers[I]);
			}
			Startup.Configure(Mode);
			for (auto& Reader : Readers)
				if (Reader)
					Reader->Start();
		}

		bool HasExited() const
		{
			const auto Result = WaitForSingleObject(Process.get(), 0);
			if (Result == WAIT_FAILED)
				NativeError("Check child process exit");
			return Result == WAIT_OBJECT_0;
		}
	};

	struct TAsyncProcessState
	{
		explicit TAsyncProcessState(TAsyncProcess& Source)
			: Owner(Source)
			, Terminated(Source)
			, ReadData(Source)
		{
		}

		TComponentRef<TAsyncProcess> Owner;
		std::wstring Image, Directory;
		TStringList Args;
		TEvent<> Terminated, ReadData;
		bool PipeInput = false;
		std::int64_t Capture = 0;
		std::array<std::unique_ptr<TProcessFifo>, 2> Tail;

		TProcessFifo* Buffer(TProcessOutputStream Stream) const
		{
			if (Stream != TProcessOutputStream::StandardOutput && Stream != TProcessOutputStream::StandardError)
				throw std::invalid_argument("Invalid process output stream.");
			const auto Index = static_cast<std::size_t>(Stream);
			if (!Run)
				return Tail[Index].get();
			const auto& Reader = Run->Readers[Index];
			return Reader ? Reader->Fifo.get() : nullptr;
		}

		std::shared_ptr<TNativeSession> Session;
		std::unique_ptr<TProcessRun> Run;
		std::optional<std::uint32_t> Result;

		template<auto Field>
		static std::unique_ptr<TPreparedPropertyWrite> Prepare(
			TComponent& Source, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
		{
			auto& Slot = (*DescriptorReceiver<TAsyncProcess>(Source).State_).*Field;
			using V = std::remove_cvref_t<decltype(Slot)>;
			return std::make_unique<TPreparedStoredField<V>>(Source, Slot, std::get<V>(Values.front()));
		}

		void Retire() noexcept
		{
			if (Run)
			{
				Session->ProcessRuns.erase(Run->Exit.Post.Token);
				Run.reset();
			}
		}
	};

	void DetachProcesses(TNativeSession& Session) noexcept
	{
		// Retirement joins only callbacks which post to the UI. It never waits for child exit.
		while (!Session.ProcessRuns.empty())
			Session.ProcessRuns.begin()->second->Retire();
	}

	struct TProcessPumpLifetime
	{
		TNativeSession* OuterSession;

		~TProcessPumpLifetime()
		{
			if (OuterSession)
				DetachProcesses(*OuterSession);
		}
	};

	void DispatchProcessWake(TNativeSession& Session, UINT_PTR Token, LPARAM Reason)
	{
		const auto Found = Session.ProcessRuns.find(Token);
		if (Found == Session.ProcessRuns.end())
			return;
		auto& State = *Found->second;
		if (!State.Owner)
			return;
		auto& Run = *State.Run;
		switch (static_cast<TProcessWake>(Reason))
		{
			case TProcessWake::Exit:
			{
				if (!Run.HasExited())
					return;
				DWORD Code;
				if (!GetExitCodeProcess(Run.Process.get(), &Code))
					NativeError("Read child exit code");
				Run.ExitCode = Code;
				break;
			}
			case TProcessWake::Output:
			case TProcessWake::Error:
			{
				auto& Reader = Run.Readers[Reason == static_cast<LPARAM>(TProcessWake::Output) ? 0 : 1];
				if (!Reader)
					return;
				if (Reader->Collect())
					Run.Notify = true;
				break;
			}
			case TProcessWake::Input:
				if (Run.Input)
					Run.Input->Collect();
				break;
			case TProcessWake::Refresh:
				Run.RefreshPosted = false;
				break;
			default:
				return;
		}
		for (auto& Reader : Run.Readers)
			if (Reader)
				Reader->Start();
		if (Run.InHandler)
			return;
		if (std::exchange(Run.Notify, false) &&
			std::ranges::any_of(Run.Readers,
				[](const auto& Reader)
				{
					return Reader && Reader->Fifo->Size;
				}))
		{
			Run.InHandler = true;
			State.ReadData.Invoke();
			if (!Session.ProcessRuns.contains(Token))
				return;
			Run.InHandler = false;
			if (Run.Notify)
			{
				Run.Refresh();
				return;
			}
		}
		if (!Run.ExitCode ||
			std::ranges::any_of(Run.Readers,
				[](const auto& Reader)
				{
					return Reader && !Reader->Eof;
				}))
			return;
		State.Result = Run.ExitCode;
		for (std::size_t I = 0; I < Run.Readers.size(); ++I)
			if (Run.Readers[I])
				State.Tail[I] = std::move(Run.Readers[I]->Fifo);
		State.Retire();
		State.Terminated.Invoke();
	}

	void AppendProcessArgument(std::wstring& Command, std::wstring_view Value)
	{
		Command.append(L" \"");
		std::size_t Backslashes = 0;
		for (const auto Ch : Value)
		{
			if (Ch == L'\\')
			{
				++Backslashes;
			}
			else
			{
				if (Ch == L'"')
					Command.append(Backslashes + 1, L'\\');
				Command.append(Backslashes, L'\\');
				Command.push_back(Ch);
				Backslashes = 0;
			}
		}
		Command.append(2 * Backslashes, L'\\');
		Command.push_back(L'"');
	}
} // namespace Detail

TAsyncProcess::TAsyncProcess(TConstructionKey Key)
	: TComponent(Key)
	, State_(std::make_unique<Detail::TAsyncProcessState>(*this))
{
}

TAsyncProcess::~TAsyncProcess() noexcept = default;

void TAsyncProcess::PrepareDisposal() noexcept
{
	State_->Retire();
	TComponent::PrepareDisposal();
}

bool TAsyncProcess::GetPipeInput() const
{
	GetContext().CheckThread();
	return State_->PipeInput;
}

void TAsyncProcess::SetPipeInput(bool Value)
{
	CheckMutable();
	State_->PipeInput = Value;
}

void TAsyncProcess::WriteInput(std::span<const std::byte> Bytes)
{
	CheckMutable();
	auto& Run = State_->Run;
	if (!Run || !Run->Input || Run->Input->Closing)
		throw std::logic_error("The process input pipe is closed.");
	if (!Bytes.empty())
	{
		Run->Input->Pending.emplace_back(Bytes.begin(), Bytes.end());
		Run->Input->Start();
	}
}

void TAsyncProcess::CloseInput()
{
	CheckMutable();
	if (State_->Run && State_->Run->Input)
	{
		State_->Run->Input->Closing = true;
		State_->Run->Input->Start();
	}
}

void TAsyncProcess::Execute()
{
	CheckMutable();
	auto& S = *State_;
	if (!IsApplicationReady() || S.Run)
		throw std::logic_error("Execute requires an idle, ready Runtime process component.");
	if (!S.Session)
		S.Session = Detail::TNativeSession::Acquire(GetContext());
	auto& Session = *S.Session;
	if (Session.Error || (Session.Stopped && (Session.RunningId || !Session.Modals.empty())))
		throw std::logic_error("The application session has stopped.");
	if (!std::filesystem::path(S.Image).is_absolute() || S.Image.find(L'"') != S.Image.npos)
		throw std::invalid_argument("Executable must be a fully qualified image path.");
	std::wstring Command = L"\"" + S.Image + L"\"";
	for (const auto& Arg : S.Args.GetValues())
		Detail::AppendProcessArgument(Command, Arg);
	const auto Directory = S.Directory.empty() ? std::filesystem::path{} : std::filesystem::absolute(S.Directory);
	if (!Session.Timers)
		Session.Timers = std::make_unique<Detail::TTimerService>(Session);
	static thread_local UINT_PTR NextToken = 1;
	if (!NextToken)
		throw std::overflow_error("Child process run identities exhausted.");
	const auto Token = NextToken++;
	auto Run = std::make_unique<Detail::TProcessRun>(Session.Timers->EnsureWindow(), Token);
	Detail::TProcessStartup Startup;
	const bool Redirect = S.PipeInput || S.Capture != static_cast<std::int64_t>(TProcessOutputCapture::None);
	if (Redirect)
		Run->Configure(static_cast<TProcessOutputCapture>(S.Capture), Startup, S.PipeInput);
	Session.ProcessRuns.emplace(Token, &S);
	PROCESS_INFORMATION Child{};
	if (!CreateProcessW(S.Image.c_str(), Command.data(), nullptr, nullptr, Redirect, CREATE_NO_WINDOW | (Redirect ? EXTENDED_STARTUPINFO_PRESENT : 0),
			nullptr, Directory.empty() ? nullptr : Directory.c_str(), &Startup.Info.StartupInfo, &Child))
	{
		const auto Error = GetLastError();
		Session.ProcessRuns.erase(Token);
		throw std::system_error(static_cast<int>(Error), std::system_category(), "Launch child process");
	}
	Run->Process.reset(Child.hProcess);
	if (!CloseHandle(Child.hThread))
		FatalNativeCleanup();
	S.Tail = {};
	S.Result.reset();
	S.Run = std::move(Run);
	SetThreadpoolWait(S.Run->Exit.Wait, S.Run->Process.get(), nullptr);
}

void TAsyncProcess::Cancel()
{
	CheckMutable();
	const auto& Run = State_->Run;
	if (!Run || Run->CancelRequested || Run->HasExited())
		return;
	if (TerminateProcess(Run->Process.get(), ERROR_CANCELLED))
	{
		Run->CancelRequested = true;
		return;
	}
	const auto Error = GetLastError();
	if (!Run->HasExited())
		throw std::system_error(static_cast<int>(Error), std::system_category(), "Cancel child process");
}

std::wstring_view TAsyncProcess::GetExecutable() const
{
	GetContext().CheckThread();
	return State_->Image;
}

std::wstring_view TAsyncProcess::GetWorkingDirectory() const
{
	GetContext().CheckThread();
	return State_->Directory;
}

TStringList TAsyncProcess::GetArguments() const
{
	GetContext().CheckThread();
	return State_->Args;
}

TProcessOutputCapture TAsyncProcess::GetOutputCapture() const
{
	GetContext().CheckThread();
	return static_cast<TProcessOutputCapture>(State_->Capture);
}

void TAsyncProcess::SetOutputCapture(TProcessOutputCapture Value)
{
	CheckMutable();
	if (Value < TProcessOutputCapture::None || Value > TProcessOutputCapture::Merged)
		throw std::invalid_argument("Invalid process output capture mode.");
	State_->Capture = static_cast<std::int64_t>(Value);
}

std::size_t TAsyncProcess::GetNumBytesAvailable(TProcessOutputStream Stream) const
{
	GetContext().CheckThread();
	const auto* Fifo = State_->Buffer(Stream);
	return Fifo ? Fifo->Size : 0;
}

std::size_t TAsyncProcess::ReadAvailable(TProcessOutputStream Stream, std::span<std::byte> Destination)
{
	CheckMutable();
	auto* Fifo = State_->Buffer(Stream);
	const auto Count = Fifo ? Fifo->Read(Destination) : 0;
	if (Count && State_->Run)
	{
		State_->Run->Notify |= Fifo->Size != 0;
		State_->Run->Refresh();
	}
	return Count;
}

TEvent<>& TAsyncProcess::GetOnReadData() noexcept
{
	return State_->ReadData;
}

bool TAsyncProcess::GetRunning() const
{
	GetContext().CheckThread();
	return bool(State_->Run);
}

std::optional<std::uint32_t> TAsyncProcess::GetExitCode() const
{
	GetContext().CheckThread();
	return State_->Result;
}

TEvent<>& TAsyncProcess::GetOnTerminate() noexcept
{
	return State_->Terminated;
}

void TAsyncProcess::SetExecutable(std::wstring_view Value)
{
	CheckMutable();
	Detail::ValidateWidgetText(Value);
	State_->Image = Value;
}

void TAsyncProcess::SetWorkingDirectory(std::wstring_view Value)
{
	CheckMutable();
	Detail::ValidateWidgetText(Value);
	State_->Directory = Value;
}

void TAsyncProcess::SetArguments(const TStringList& Value)
{
	CheckMutable();
	Detail::ValidateListItems(Value.GetValues());
	State_->Args = Value;
}

const TClassIdentity& TAsyncProcess::StaticIdentity()
{
	static const TClassIdentity Identity("TAsyncProcess", &TComponent::StaticIdentity());
	return Identity;
}

const TClassIdentity& TAsyncProcess::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TAsyncProcess::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TAsyncProcess;
		using S = Detail::TAsyncProcessState;
		constexpr auto Stored = TPropertyRole::PersistentValue;
		constexpr auto Text = +[](const TPropertyValue& V)
		{
			Detail::ValidateWidgetText(std::get<std::wstring>(V));
		};
		const TPropertyChoice Choices[]{ { std::int64_t{ 0 }, L"None" }, { std::int64_t{ 1 }, L"StandardOutput" },
			{ std::int64_t{ 2 }, L"StandardError" }, { std::int64_t{ 3 }, L"Separate" }, { std::int64_t{ 4 }, L"Merged" } };
		return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(),
			{ MakeProperty<C, bool, &C::GetPipeInput, &C::SetPipeInput>(
				  "PipeInput", nullptr, Stored, nullptr, L"Provide a writable standard input pipe on the next launch.", {}, S::Prepare<&S::PipeInput>)
					.WithCategory(TPropertyCategory::Behavior),
				MakeProperty<C, std::wstring, &C::GetExecutable, &C::SetExecutable>(
					"Executable", nullptr, Stored, Text, L"Fully qualified application path used when Execute is called.", {}, S::Prepare<&S::Image>)
					.WithCategory(TPropertyCategory::Behavior),
				MakeProperty<C, TStringList, &C::GetArguments, &C::SetArguments>(
					"Arguments", nullptr, Stored,
					[](const TPropertyValue& V)
					{
						Detail::ValidateListItems(std::get<TStringList>(V).GetValues());
					},
					L"Ordered arguments passed to the application, one per item.", {}, S::Prepare<&S::Args>)
					.WithCategory(TPropertyCategory::Behavior)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::StringList)),
				MakeProperty<C, std::wstring, &C::GetWorkingDirectory, &C::SetWorkingDirectory>("WorkingDirectory", nullptr, Stored, Text,
					L"Starting directory of the child process. Empty inherits the current directory.", {}, S::Prepare<&S::Directory>)
					.WithCategory(TPropertyCategory::Behavior),
				TPropertyDescriptor(
					"OutputCapture", TValueKind::Integer,
					[](const TComponent& Source) -> TPropertyValue
					{
						return static_cast<std::int64_t>(Detail::DescriptorReceiver<C>(Source).GetOutputCapture());
					},
					[](TComponent& Source, const TPropertyValue& Value)
					{
						Detail::DescriptorReceiver<C>(Source).SetOutputCapture(static_cast<TProcessOutputCapture>(std::get<std::int64_t>(Value)));
					},
					nullptr, Stored,
					[](const TPropertyValue& Value)
					{
						const auto Mode = std::get<std::int64_t>(Value);
						if (Mode < 0 || Mode > 4)
							throw std::invalid_argument("Invalid process output capture mode.");
					},
					nullptr,
					[](TComponent& Source)
					{
						(void)Detail::DescriptorReceiver<C>(Source);
					},
					L"Output streams captured on the next launch. Merged sends both streams to standard output.", Choices,
					TReferenceLoadPhase::References, nullptr, S::Prepare<&S::Capture>)
					.WithCategory(TPropertyCategory::Behavior) },
			{ MakeEvent<C, &C::GetOnTerminate>("OnTerminate", L"The child exited and its exit code is available. Sender is the process component.")
					.WithCategory(TPropertyCategory::Behavior),
				MakeEvent<C, &C::GetOnReadData>("OnReadData", L"Captured bytes are ready to read. Sender is the process component.")
					.WithCategory(TPropertyCategory::Behavior) },
			TClassConstruction::Concrete,
			{ { "PipeInput", false }, { "Executable", std::wstring{} }, { "Arguments", TStringList{} }, { "WorkingDirectory", std::wstring{} },
				{ "OutputCapture", std::int64_t{ 0 } } });
	}();
	return Type;
}
