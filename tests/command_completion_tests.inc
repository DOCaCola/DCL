void CommandCompletionFoundation()
{
	const auto InitialFailures = Failures;
	TFixture F;
	auto& S = *F.Shell;
	auto& Actions = *S.GetActionList().Get();
	auto& Probe = Actions.Add();
	unsigned Updates = 0;
	Probe.GetOnUpdate().BindRuntime(S,
		[&](TComponent&)
		{
			++Updates;
			CHECK(!Access::CommandBusy(S) && Access::CompletingCommand(S));
		});
	Access::CommandWork(S, [] {});
	CHECK(Updates == 1 && !Access::CommandBusy(S) && !Access::CompletingCommand(S));
	Updates = 0;
	Access::CommandWork(S,
		[&]
		{
			CHECK(Access::CommandBusy(S));
			Access::CommandWork(S, [] {});
			Access::CommandWork(S, [] {}, true);
			CHECK(Updates == 0);
		});
	CHECK(Updates == 1 && !Access::CommandBusy(S));
	Updates = 0;
	bool Reentered = false;
	Probe.GetOnUpdate().BindRuntime(S,
		[&](TComponent&)
		{
			++Updates;
			CHECK(!Access::CommandBusy(S));
			if (!std::exchange(Reentered, true))
				Access::CommandWork(S, [] {});
		});
	Access::CommandWork(S, [] {});
	CHECK(Reentered && Updates == 1 && !Access::CommandBusy(S) && !Access::CompletingCommand(S));
	Probe.GetOnUpdate().BindRuntime(S,
		[&](TComponent&)
		{
			++Updates;
			CHECK(!Access::CommandBusy(S));
		});
	Updates = 0;
	Access::CommandWork(S, [] {}, true);
	CHECK(Updates == 0 && !Access::CommandBusy(S));
	bool Original = false;
	try
	{
		Access::CommandWork(S,
			[]
			{
				throw std::runtime_error("command body retained");
			});
	}
	catch (const std::runtime_error& E)
	{
		Original = std::string_view(E.what()) == "command body retained";
	}
	CHECK(Original && Updates == 1 && !Access::CommandBusy(S));
	Updates = 0;
	F.Click(K::Pointer);
	CHECK(Updates == 1 && !Access::CommandBusy(S));
	const auto Before = Access::DeferredReceipts(S, TDeferredFailureSource::Status);
	F.Control<TStatusBar>("StatusBar").SetPanelText(1, L"stale selection");
	Updates = 0;
	Original = false;
	try
	{
		Access::CommandWork(S,
			[&]
			{
				Access::DirtySelectionStatus(S);
				Detail::TBarTestAccess::Fail(Detail::TBarFault::StatusPublish);
				throw std::runtime_error("command body retained through status failure");
			});
	}
	catch (const std::runtime_error& E)
	{
		Original = std::string_view(E.what()) == "command body retained through status failure";
	}
	std::printf("COMMAND_COMPLETION_STATUS original=%d updates=%u receipts_before=%llu after=%llu active=%d dirty=%d fatal=%d\n", Original, Updates,
		Before, Access::DeferredReceipts(S, TDeferredFailureSource::Status), Access::Canvas(S).IsViewActive(), Access::SelectionStatusDirty(S),
		F.App.GetLastException() != nullptr);
	CHECK(Original && Updates == 1 && Access::DeferredReceipts(S, TDeferredFailureSource::Status) == Before + 1);
	CHECK(Access::Canvas(S).IsViewActive() && !F.Control<TStatusBar>("StatusBar").HandleAllocated() && Access::DeferredOutputDirty(S) &&
		!F.App.GetLastException());
	Probe.GetOnUpdate().Clear();
	Actions.Erase(Probe);
	DeferredDesignerPump(S,
		[&]
		{
			return Access::DeferredViewsCurrent(S) && Access::Ready(S);
		});
	CHECK(!Access::CommandBusy(S) && !F.App.GetLastException());
	if (Failures != InitialFailures)
		throw TScenarioFailure{};
	std::puts(
		"7S_COMMAND_COMPLETION normal=1 nested=1 readonly=0 unwind=1 native_action=1 busy_restored=1 status_failure=independent original=retained");
}

void CommandCompletionExpectedError()
{
	TFixture F;
	auto& S = *F.Shell;
	const auto WindowsMessage = [](DWORD Code)
	{
		wchar_t Text[1024];
		const auto N = FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, Code, 0, Text, 1024, nullptr);
		std::wstring Message(Text, N);
		Message.erase(Message.find_last_not_of(L" \t\r\n\v\f") + 1);
		return Message;
	};
	const auto Describe = [](const auto& Error)
	{
		return ErrorText(std::make_exception_ptr(Error));
	};
	const std::error_code Denied(ERROR_ACCESS_DENIED, std::system_category());
	const auto Ending = L"; system error 5. " + WindowsMessage(ERROR_ACCESS_DENIED);
	CHECK(Describe(std::runtime_error("Diagnostic ✓ 中")) == L"Diagnostic ✓ 中");
	CHECK(Describe(Dcl::Detail::TFileOperationError("Read", L"文.dclForm", ERROR_ACCESS_DENIED)) == L"Read: 文.dclForm" + Ending);
	CHECK(Describe(Dcl::Detail::TClipboardError(ERROR_ACCESS_DENIED, "OpenClipboard")) == L"OpenClipboard" + Ending);
	CHECK(Describe(std::system_error(Denied)) == L"Native operation failed" + Ending);
	CHECK(Describe(std::system_error(Denied, "Open: 文")) == L"Open: 文" + Ending);
	CHECK(Describe(std::system_error(E_OUTOFMEMORY, std::system_category(), "Create")) ==
		L"Create; system error 0x8007000E. " + WindowsMessage(static_cast<DWORD>(E_OUTOFMEMORY)));
	CHECK(WindowsMessage(EXCEPTION_ACCESS_VIOLATION).empty());
	CHECK(Describe(std::system_error(static_cast<int>(EXCEPTION_ACCESS_VIOLATION), std::system_category(), "Fault")) ==
		L"Fault; system error 0xC0000005.");
	const std::error_code Generic(EINVAL, std::generic_category());
	CHECK(Describe(std::system_error(Generic, "Check")) == L"Check; generic error " + std::to_wstring(EINVAL) + L". " + Wide(Generic.message()));
	CHECK(Describe(std::filesystem::filesystem_error("Read", L"文.txt", Denied)) == L"Read: 文.txt" + Ending);
	CHECK(Describe(std::filesystem::filesystem_error("Rename", L"文.txt", L"Été.txt", Denied)) == L"Rename: 文.txt -> Été.txt" + Ending);

	struct TCustomError : std::system_error
	{
		using std::system_error::system_error;

		const char* what() const noexcept override
		{
			return "Another: detail";
		}
	};

	CHECK(Describe(TCustomError(Denied)) == L"Another: detail" + Ending);

	const std::string Ansi = "Read \xff";
	wchar_t Decoded[16];
	CHECK(MultiByteToWideChar(CP_ACP, 0, Ansi.c_str(), -1, Decoded, 16) > 0);
	CHECK(Describe(std::runtime_error(Ansi)) == Decoded);
	const auto Native = std::make_exception_ptr(std::system_error(Denied, Ansi));
	CHECK(ErrorText(Native) == Decoded + Ending);
	Access::CommandWork(S,
		[&]
		{
			Access::ExpectedError(S, Native);
		});
	CHECK(Access::OperationError(S) == Native && F.Status().find(L"system error 5") != std::wstring::npos);
	CHECK(!Access::CommandBusy(S) && !F.App.GetLastException());
	const auto Before = Access::DeferredReceipts(S, TDeferredFailureSource::Status);
	std::exception_ptr Original;
	try
	{
		throw std::invalid_argument("initiating command refusal survives Status");
	}
	catch (...)
	{
		Original = std::current_exception();
	}
	Access::CommandWork(S,
		[&]
		{
			Detail::TBarTestAccess::Fail(Detail::TBarFault::StatusPublish);
			Access::ExpectedError(S, Original);
		});
	bool Retained = false;
	try
	{
		std::rethrow_exception(Access::OperationError(S));
	}
	catch (const std::invalid_argument& E)
	{
		Retained = std::string_view(E.what()) == "initiating command refusal survives Status";
	}
	CHECK(Retained && Access::DeferredReceipts(S, TDeferredFailureSource::Status) == Before + 1 &&
		!F.Control<TStatusBar>("StatusBar").HandleAllocated() && !Access::CommandBusy(S) && !F.App.GetLastException());
	DeferredDesignerPump(S,
		[&]
		{
			return Access::DeferredViewsCurrent(S) && Access::Ready(S);
		});
}

struct TActionBatchRetirement
{
	static constexpr UINT Fence = WM_APP + 0x7D9;
	HWND Window, Root;
	unsigned Retirements = 0, Fences = 0;

	explicit TActionBatchRetirement(TToolBar& Bar, TForm& Form)
		: Window(Bar.GetHandle())
		, Root(Form.GetHandle())
	{
		CHECK(SetWindowSubclass(Window, Observe, 0x7D9, reinterpret_cast<DWORD_PTR>(this)));
		CHECK(SetWindowSubclass(Root, Observe, 0x7D9, reinterpret_cast<DWORD_PTR>(this)));
	}

	~TActionBatchRetirement()
	{
		if (Window)
			CHECK(RemoveWindowSubclass(Window, Observe, 0x7D9));
		CHECK(RemoveWindowSubclass(Root, Observe, 0x7D9));
	}

	static LRESULT CALLBACK Observe(HWND H, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& S = *reinterpret_cast<TActionBatchRetirement*>(Data);
		if (H == S.Root && M == Fence)
		{
			++S.Fences;
			return 0;
		}
		const auto Result = DefSubclassProc(H, M, W, L);
		if (M == WM_NCDESTROY)
		{
			RemoveWindowSubclass(H, Observe, Id);
			if (H == S.Window)
			{
				++S.Retirements;
				S.Window = nullptr;
			}
		}
		return Result;
	}
};

void CommandCompletionActionUpdateBatch()
{
	const auto InitialFailures = Failures;

	struct TActionUpdateBatchTag
	{
	};

	TNativeFixtureLease<TActionUpdateBatchTag> F;
	auto& Form = *F.Host();
	auto& Actions = Form.Create<TActionList>();
	Form.SetActionList(TComponentRef<TActionList>(Actions));
	auto& First = Actions.Add();
	First.Caption = L"First before";
	auto& Second = Actions.Add();
	Second.Caption = L"Second before";
	auto& Tools = Form.Create<TToolBar>();
	Tools.Parent = &Form;
	Tools.SetShowCaptions(true);
	auto& FirstItem = Tools.AddItem(TToolBarButtonStyle::Push);
	FirstItem.SetAction(TComponentRef<TAction>(First));
	auto& SecondItem = Tools.AddItem(TToolBarButtonStyle::Push);
	SecondItem.SetAction(TComponentRef<TAction>(Second));
	auto& Status = Form.Create<TStatusBar>();
	Status.Parent = &Form;
	Status.SetPanels(std::array{ TStatusBarPanel{ L"Unrelated batch status", 160 } });
	RealizeHost(Form, TDesktopPolicy::Hidden);
	const auto Old = Tools.GetHandle(), StatusWindow = Status.GetHandle();
	const auto Generation = Detail::TFormTestAccess::NativeWindowGeneration(Tools);
	TActionBatchRetirement Trace(Tools, Form);
	unsigned FirstUpdates = 0, SecondUpdates = 0, Order = 0, Executions = 0, Reports = 0;
	bool Typed = false;
	std::exception_ptr Original;
	First.GetOnUpdate().BindRuntime(Form,
		[&](TComponent&)
		{
			++FirstUpdates;
			CHECK((Order++ % 2) == 0);
			First.Caption = L"First after";
			First.Enabled = false;
			First.Hint = L"First batch hint";
		});
	Second.GetOnUpdate().BindRuntime(Form,
		[&](TComponent&)
		{
			++SecondUpdates;
			CHECK((Order++ % 2) == 1);
			Second.Caption = L"Second after";
			Second.Enabled = false;
			Second.Hint = L"Second batch hint";
		});
	for (auto* Action : { &First, &Second })
		Action->GetOnExecute().BindRuntime(Form,
			[&](TComponent&)
			{
				++Executions;
			});
	F.App().GetOnDeferredFailure().BindRuntime(Form,
		[&](std::exception_ptr Error, TDeferredFailureSource Source)
		{
			++Reports;
			if (!Original)
				Original = Error;
			CHECK(Source == TDeferredFailureSource::ToolBars && Error == Original);
			try
			{
				std::rethrow_exception(Error);
			}
			catch (const std::runtime_error& E)
			{
				Typed = std::string_view(E.what()) == "Injected native bar operation failed.";
			}
		});
	Detail::TBarTestAccess::Fail(Detail::TBarFault::ToolBarPublish);
	Detail::TFormAccess::UpdateCommandsNoThrow(Form);
	const auto Pending = Detail::TCommandTestAccess::ObservePending(Form);
	const bool Current = Tools.HandleAllocated();
	std::printf(
		"ACTION_UPDATE_BATCH first=%u second=%u order=%u reports=%u typed=%d retired=%u current=%d old=%p new=%p generation=%llu/%llu failed=%d pending=%d status_same=%d fatal=%d\n",
		FirstUpdates, SecondUpdates, Order, Reports, Typed, Trace.Retirements, Current, Old, Current ? Tools.GetHandle() : nullptr, Generation,
		Detail::TFormTestAccess::NativeWindowGeneration(Tools), Pending.Failed, Pending.Pending, Status.GetHandle() == StatusWindow,
		F.App().GetLastException() != nullptr);
	CHECK(FirstUpdates == 1 && SecondUpdates == 1 && Order == 2 && Reports == 1 && Typed && !Executions);
	CHECK(First.GetCaption() == L"First after" && !First.GetEnabled() && First.GetHint() == L"First batch hint");
	CHECK(Second.GetCaption() == L"Second after" && !Second.GetEnabled() && Second.GetHint() == L"Second batch hint");
	CHECK(Trace.Retirements == 1 && !Tools.HandleAllocated() && Pending.Failed && !Pending.Pending);
	CHECK(Status.GetHandle() == StatusWindow && !F.App().GetLastException());
	CHECK(F.App().GetLastDeferredFailure() && F.App().GetLastDeferredFailure()->Exception == Original);
	if (Failures != InitialFailures)
		throw TScenarioFailure{};
	Detail::TFormTestAccess::WithPump(
		Form,
		+[](TForm& Root, Detail::TPumpFrame& Pump, void* Data)
		{
			auto& Trace = *static_cast<TActionBatchRetirement*>(Data);
			int Quit = 0;
			CHECK(PostMessageW(Root.GetHandle(), TActionBatchRetirement::Fence, 0, 0));
			while (!Trace.Fences)
				CHECK(Detail::TFormTestAccess::PumpStep(Root, Pump, Quit));
		},
		&Trace);
	const auto Recovered = Detail::TCommandTestAccess::ObservePending(Form);
	CHECK(Tools.HandleAllocated() && !Recovered.Failed && !Recovered.Pending && Reports == 1 && !Executions);
	CHECK(Detail::TFormTestAccess::NativeWindowGeneration(Tools) > Generation);
	CHECK(F.App().GetLastDeferredFailure()->Exception == Original && Status.GetHandle() == StatusWindow && !F.App().GetLastException());
	wchar_t Text[64]{};
	SendMessageW(Tools.GetHandle(), TB_GETBUTTONTEXTW, FirstItem.GetNativeCommandId(), reinterpret_cast<LPARAM>(Text));
	CHECK(std::wstring_view(Text) == L"First after");
	SendMessageW(Tools.GetHandle(), TB_GETBUTTONTEXTW, SecondItem.GetNativeCommandId(), reinterpret_cast<LPARAM>(Text));
	CHECK(std::wstring_view(Text) == L"Second after");
	CHECK((SendMessageW(Tools.GetHandle(), TB_GETSTATE, FirstItem.GetNativeCommandId(), 0) & TBSTATE_ENABLED) == 0);
	CHECK((SendMessageW(Tools.GetHandle(), TB_GETSTATE, SecondItem.GetNativeCommandId(), 0) & TBSTATE_ENABLED) == 0);
	CHECK(FirstUpdates == SecondUpdates && Order == FirstUpdates + SecondUpdates);
	F.App().GetOnDeferredFailure().Clear();
	if (Failures != InitialFailures)
		throw TScenarioFailure{};
	std::puts(
		"ACTION_UPDATE_BATCH_CERTIFIED callbacks=ordered_once_at_return canonical=retained first_cause=1 retirement=through_return recovery=natural_latest command_replay=0");
}

void CommandCompletionActionFailure()
{
	CommandCompletionActionUpdateBatch();
	const auto InitialFailures = Failures;
	TFixture F;
	F.Place();
	auto& S = *F.Shell;
	auto& Actions = *S.GetActionList().Get();
	auto& Probe = Actions.Add();
	unsigned Updates = 0;
	Probe.GetOnUpdate().BindRuntime(S,
		[&](TComponent&)
		{
			++Updates;
			CHECK(!Access::CommandBusy(S));
		});
	const auto Before = Access::DeferredReceipts(S, TDeferredFailureSource::ToolBars);
	const auto Root = F.Root();
	bool Original = false;
	try
	{
		Access::CommandWork(S,
			[&]
			{
				F.Session().Select(std::array<std::string_view, 1>{ Root });
				Detail::TBarTestAccess::Fail(Detail::TBarFault::ToolBarPublish);
				throw std::runtime_error("command body retained through action publication");
			});
	}
	catch (const std::runtime_error& E)
	{
		Original = std::string_view(E.what()) == "command body retained through action publication";
	}
	std::printf("COMMAND_COMPLETION_ACTIONS original=%d updates=%u receipts_before=%llu after=%llu toolbar=%d active=%d fatal=%d\n", Original,
		Updates, Before, Access::DeferredReceipts(S, TDeferredFailureSource::ToolBars), F.Control<TToolBar>("Toolbar").HandleAllocated(),
		Access::Canvas(S).IsViewActive(), F.App.GetLastException() != nullptr);
	CHECK(Original && Updates == 1 && Access::DeferredReceipts(S, TDeferredFailureSource::ToolBars) == Before + 1);
	CHECK(!F.Control<TToolBar>("Toolbar").HandleAllocated() && Access::Canvas(S).IsViewActive() && !F.App.GetLastException());
	Probe.GetOnUpdate().Clear();
	Actions.Erase(Probe);
	DeferredDesignerPump(S,
		[&]
		{
			return Access::DeferredViewsCurrent(S) && Access::Ready(S);
		});
	CHECK(!Access::CommandBusy(S) && !F.App.GetLastException());
	if (Failures != InitialFailures)
		throw TScenarioFailure{};
}

void CommandCompletionDisposal()
{
	TFixture F;
	auto& S = *F.Shell;
	const TComponentRef<TDesignerShell> Weak(S);
	auto& Probe = S.GetActionList().Get()->Add();
	unsigned Updates = 0;
	Probe.GetOnUpdate().BindRuntime(S,
		[&](TComponent&)
		{
			++Updates;
			F.Shell.reset();
		});
	bool Original = false;
	try
	{
		Access::CommandWork(S,
			[]
			{
				throw std::runtime_error("command body retained through disposal");
			});
	}
	catch (const std::runtime_error& E)
	{
		Original = std::string_view(E.what()) == "command body retained through disposal";
	}
	CHECK(Original && Updates == 1 && !Weak && !F.Shell && !F.App.GetLastException());
}

void CommandCompletionModelReentry()
{
	TFixture F;
	F.Place();
	auto& S = *F.Shell;
	const auto Root = F.Root();
	auto& Actions = *S.GetActionList().Get();
	auto& Probe = Actions.Add();
	unsigned Updates = 0;
	bool Selected = false;
	Probe.GetOnUpdate().BindRuntime(S,
		[&](TComponent&)
		{
			++Updates;
			CHECK(!Access::CommandBusy(S));
			if (!std::exchange(Selected, true))
				F.Session().Select(std::array<std::string_view, 1>{ Root });
		});
	Access::CommandWork(S, [] {});
	CHECK(Updates == 1 && Selected && Access::Selected(S) == Root && !Access::CommandBusy(S) && !Access::CompletingCommand(S));
	Probe.GetOnUpdate().Clear();
	Actions.Erase(Probe);
	Access::Settle(S);
	CHECK(!F.App.GetLastException());
}
