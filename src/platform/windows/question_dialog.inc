namespace Detail
{
	namespace
	{
		constexpr int QuestionSave = 0xD01, QuestionDontSave = 0xD02;
		thread_local void (*QuestionCreatedActor)(HWND, const TQuestionOptions&) = nullptr;

		struct TQuestionState
		{
			std::shared_ptr<TModalFrame> Frame;
			TQuestionOptions Options;
			std::exception_ptr Error;
			bool Quit = false;
			int QuitCode = 0;
			HHOOK Retrieval = nullptr;
			TQuestionState* Previous = nullptr;
			static thread_local TQuestionState* Current;

			static void Cancel(HWND Window, void*) noexcept
			{
				SendMessageW(Window, TDM_CLICK_BUTTON, IDCANCEL, 0);
			}

			static LRESULT CALLBACK Retrieved(int Code, WPARAM W, LPARAM L)
			{
				if (Code >= 0 && W == PM_REMOVE && Current)
				{
					const auto& Message = *reinterpret_cast<const MSG*>(L);
					if (Message.message == WM_QUIT && !Current->Quit)
					{
						Current->Quit = true;
						Current->QuitCode = static_cast<int>(Message.wParam);
					}
				}
				return CallNextHookEx(nullptr, Code, W, L);
			}

			static HRESULT CALLBACK Callback(HWND Window, UINT Notification, WPARAM, LPARAM, LONG_PTR Data) noexcept
			{
				auto& State = *reinterpret_cast<TQuestionState*>(Data);
				try
				{
					if (Notification == TDN_CREATED)
					{
						State.Frame->PublishNativeWindow(Window, Cancel, &State);
						if (State.Frame->Result)
							State.Frame->CancelNativeWindow();
						else if (auto Actor = std::exchange(QuestionCreatedActor, nullptr))
							Actor(Window, State.Options);
					}
					if (Notification == TDN_DESTROYED)
						State.Frame->ClearNativeWindow();
				}
				catch (...)
				{
					if (!State.Error)
						State.Error = std::current_exception();
					SendMessageW(Window, TDM_CLICK_BUTTON, IDCANCEL, 0);
				}
				return S_OK;
			}
		};

		thread_local TQuestionState* TQuestionState::Current = nullptr;
		const TASKDIALOG_BUTTON QuestionButtons[] = { { QuestionSave, L"Save" }, { QuestionDontSave, L"Don't Save" }, { IDCANCEL, L"Cancel" } };

		TASKDIALOGCONFIG QuestionConfiguration(HWND Owner, const TQuestionOptions& Options, TQuestionState* State)
		{
			TASKDIALOGCONFIG Config{ sizeof(Config) };
			Config.hwndParent = Owner;
			Config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW;
			Config.pszWindowTitle = Options.Title.c_str();
			Config.pszMainInstruction = Options.Instruction.c_str();
			Config.pszContent = Options.Content.c_str();
			Config.cButtons = 3;
			Config.pButtons = QuestionButtons;
			Config.nDefaultButton = Options.Default == TQuestionResult::Save ? QuestionSave
				: Options.Default == TQuestionResult::DontSave               ? QuestionDontSave
																			 : IDCANCEL;
			Config.pfCallback = TQuestionState::Callback;
			Config.lpCallbackData = reinterpret_cast<LONG_PTR>(State);
			return Config;
		}

	}

	const TDialogTestAccess* TDialogTestAccess::Presentation = nullptr;

	TASKDIALOGCONFIG TQuestionTestAccess::Configuration(const TQuestionOptions& Options)
	{
		return QuestionConfiguration(nullptr, Options, nullptr);
	}

	void TQuestionTestAccess::Created(void (*Actor)(HWND, const TQuestionOptions&))
	{
		QuestionCreatedActor = Actor;
	}
}

namespace Detail
{
	namespace
	{
		// MessageBox has no initialization callback. Capture its dialog so owner retirement can end the native loop.
		struct TMessageBoxWindow
		{
			static thread_local TMessageBoxWindow* Current;
			TMessageBoxWindow* Previous;
			TModalFrame& Frame;
			HHOOK Hook;

			explicit TMessageBoxWindow(TModalFrame& Active)
				: Previous(Current)
				, Frame(Active)
				, Hook(SetWindowsHookExW(WH_CBT, Observe, nullptr, GetCurrentThreadId()))
			{
				if (!Hook)
					NativeError("SetWindowsHookExW message box");
				Current = this;
			}

			~TMessageBoxWindow()
			{
				Current = Previous;
				if (!UnhookWindowsHookEx(Hook))
					FatalNativeCleanup();
			}

			static void Cancel(HWND Window, void*) noexcept
			{
				EndDialog(Window, IDCANCEL);
			}

			static LRESULT CALLBACK Observe(int Code, WPARAM W, LPARAM L) noexcept
			{
				HWND Window = reinterpret_cast<HWND>(W);
				if (Current)
				{
					auto& Frame = Current->Frame;
					if (Code == HCBT_ACTIVATE && !Frame.NativeWindow() && GetWindow(Window, GW_OWNER) == Frame.OwnerWindow &&
						GetClassLongPtrW(Window, GCW_ATOM) == 32770)
					{
						Frame.PublishNativeWindow(Window, Cancel, nullptr);
						if (DarkModeEnabled())
							ApplyDarkMessageBox(Window);
						if (Frame.Result)
							Frame.CancelNativeWindow();
					}
					else if (Code == HCBT_DESTROYWND && Window == Frame.NativeWindow())
						Frame.ClearNativeWindow();
				}
				return CallNextHookEx(nullptr, Code, W, L);
			}
		};

		thread_local TMessageBoxWindow* TMessageBoxWindow::Current = nullptr;
	}
}

int TApplication::MessageBox(std::wstring_view Text, std::wstring_view Caption, UINT Flags)
{
	TDispatchScope Dispatch(Context_);
	TControl::ValidateCaption(Text);
	TControl::ValidateCaption(Caption);
	const std::wstring Body(Text), BoxTitle(Caption);
	if (const auto* Test = Detail::TDialogTestAccess::Presentation)
		Test->MessageBoxOptions(Flags);
	const HWND Active = GetActiveWindow();
	const auto Show = [&](HWND Owner)
	{
		Detail::TCallbackLoopBarrier Barrier;
		Detail::TNativeCommandDrain::TNativeLoop Drain(Detail::NativeCommandDrain);
		const int Result = ::MessageBoxW(Owner, Body.c_str(), BoxTitle.c_str(), Flags);
		if (!Result)
			NativeError("MessageBoxW");
		return Result;
	};
	TComponentRef<TForm> Owner;
	for (const auto& Ref : Session_->Forms)
		if (const auto Endpoint = Ref.lock(); Active && Endpoint && Endpoint->Window == Active)
		{
			Owner = Endpoint->Self;
			break;
		}
	if (!Owner)
		return Show(Active);
	const auto Frame = Detail::TFormAccess::BeginNativeDialog(*Owner.Get());

	struct TModalGuard
	{
		const std::shared_ptr<Detail::TModalFrame>& Frame;

		~TModalGuard()
		{
			Detail::TFormAccess::EndNativeDialog(Frame);
		}
	} Guard{ Frame };

	Detail::TMessageBoxWindow Window(*Frame);
	Detail::TDialogHandoffScope::Enter(*Owner.Get());
	return Show(Frame->OwnerWindow);
}

TQuestionResult AskSaveChanges(TForm& Owner, const TQuestionOptions& Options)
{
	TDispatchScope Dispatch(Owner.GetContext());
	TControl::ValidateCaption(Options.Title);
	TControl::ValidateCaption(Options.Instruction);
	TControl::ValidateCaption(Options.Content);
	if (Options.Default != TQuestionResult::Save && Options.Default != TQuestionResult::DontSave && Options.Default != TQuestionResult::Cancel)
		throw std::invalid_argument("Question default must be an offered choice.");
	if (!Owner.HandleAllocated() || !IsWindowVisible(Owner.GetHandle()) || !IsWindowEnabled(Owner.GetHandle()))
		throw std::logic_error("Native question requires a visible enabled Runtime owner.");
	Detail::TQuestionState State;
	State.Options = Options;
	auto Frame = Detail::TFormAccess::BeginNativeDialog(Owner);
	State.Frame = Frame;

	struct TCleanup
	{
		Detail::TQuestionState& State;

		~TCleanup() noexcept
		{
			if (State.Retrieval && !UnhookWindowsHookEx(State.Retrieval))
				FatalNativeCleanup();
			Detail::TQuestionState::Current = State.Previous;
			try
			{
				Detail::TFormAccess::EndNativeDialog(State.Frame);
			}
			catch (...)
			{
				FatalNativeCleanup();
			}
			if (State.Quit)
				PostQuitMessage(State.QuitCode);
		}
	} Cleanup{ State };

	State.Previous = std::exchange(Detail::TQuestionState::Current, &State);
	State.Retrieval = SetWindowsHookExW(WH_GETMESSAGE, Detail::TQuestionState::Retrieved, nullptr, GetCurrentThreadId());
	if (!State.Retrieval)
		NativeError("Question retrieval hook");
	const auto Config = Detail::QuestionConfiguration(Frame->OwnerWindow, State.Options, &State);
	Detail::TDialogHandoffScope::Enter(Owner);
	int Button = 0;
	const HRESULT Result = [&]
	{
		Detail::TCallbackLoopBarrier Barrier;
		Detail::TNativeCommandDrain::TNativeLoop Drain(Detail::NativeCommandDrain);
		return TaskDialogIndirect(&Config, &Button, nullptr, nullptr);
	}();
	if (State.Error)
		std::rethrow_exception(State.Error);
	if (FAILED(Result))
		throw std::system_error(static_cast<int>(Result), std::system_category(), "TaskDialogIndirect");
	MSG PendingQuit{};
	const bool QuitPending = PeekMessageW(&PendingQuit, nullptr, WM_QUIT, WM_QUIT, PM_NOREMOVE) != FALSE;
	if (State.Quit || QuitPending || Frame->Result || !Detail::EndpointCurrent(Frame->Owner, Frame->OwnerWindow, Frame->OwnerGeneration))
		return TQuestionResult::Aborted;
	if (Button == Detail::QuestionSave)
		return TQuestionResult::Save;
	if (Button == Detail::QuestionDontSave)
		return TQuestionResult::DontSave;
	if (Button == IDCANCEL)
		return TQuestionResult::Cancel;
	throw std::runtime_error("Question returned an unknown native button.");
}
