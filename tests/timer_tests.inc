#define TIMER_CHECK(E)                                                                                                                               \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool Ok = static_cast<bool>(E);                                                                                                        \
		CHECK(Ok);                                                                                                                                   \
		if (!Ok)                                                                                                                                     \
			throw TScenarioFailure{};                                                                                                                \
	}                                                                                                                                                \
	while (false)

std::set<HWND> TimerReceivers()
{
	std::set<HWND> Result;
	HWND Window = nullptr;
	while ((Window = FindWindowExW(HWND_MESSAGE, Window, L"Dcl.Native.Timer", nullptr)))
	{
		DWORD Process = 0;
		if (GetWindowThreadProcessId(Window, &Process) == GetCurrentThreadId() && Process == GetCurrentProcessId())
			Result.insert(Window);
	}
	return Result;
}

MSG NextTimerMessage(HWND Receiver)
{
	MSG Message{};
	TIMER_CHECK(GetMessageW(&Message, Receiver, WM_TIMER, WM_TIMER) > 0);
	TIMER_CHECK(Message.hwnd == Receiver && Message.message == WM_TIMER && Message.wParam != 0);
	return Message;
}

void TimerRuntime()
{
	const auto Before = TimerReceivers();
	TUiContext Ui;
	auto Owner = MakeComponent<TComponent>(TConstructionContext(Ui));
	auto& Timer = Owner->Create<TTimer>();
	TIMER_CHECK(Timer.Enabled && Timer.Interval == 1000 && Timer.GetOnTimer().GetBindingKind() == TEventBindingKind::Empty);
	Timer.Interval = 0;
	unsigned Calls = 0;
	const auto Thread = GetCurrentThreadId();
	auto Tick = [&](TComponent& Sender)
	{
		TIMER_CHECK(&Sender == &Timer && GetCurrentThreadId() == Thread);
		++Calls;
	};
	Timer.GetOnTimer().BindRuntime(*Owner, Tick);
	TIMER_CHECK(Timer.Enabled && TimerReceivers() == Before);
	Timer.Interval = USER_TIMER_MINIMUM;
	const auto After = TimerReceivers();
	std::vector<HWND> NewReceivers;
	std::set_difference(After.begin(), After.end(), Before.begin(), Before.end(), std::back_inserter(NewReceivers), std::less<HWND>{});
	TIMER_CHECK(NewReceivers.size() == 1);
	const auto Receiver = NewReceivers.front();
	TIMER_CHECK(!IsWindowVisible(Receiver));
	auto Old = NextTimerMessage(Receiver);
	Timer.Interval = USER_TIMER_MINIMUM;
	Timer.Enabled = true;
	DispatchMessageW(&Old);
	TIMER_CHECK(Calls == 1);
	Timer.Interval = 0;
	DispatchMessageW(&Old);
	TIMER_CHECK(Timer.Enabled && Calls == 1);
	Timer.Interval = UINT32_MAX;
	DispatchMessageW(&Old);
	TIMER_CHECK(Calls == 1 && Timer.Interval == UINT32_MAX);
	Timer.Interval = USER_TIMER_MINIMUM;
	auto Rebound = NextTimerMessage(Receiver);
	auto& Event = TTimer::StaticClass().FindEvent("OnTimer")->Get(Timer);
	Event.As<>().BindRuntime(*Owner,
		[&](TComponent&)
		{
			++Calls;
			Timer.Enabled = false;
		});
	DispatchMessageW(&Rebound);
	TIMER_CHECK(Calls == 1);
	auto Live = NextTimerMessage(Receiver);
	TIMER_CHECK(Live.wParam != Rebound.wParam && Live.wParam != Old.wParam);
	DispatchMessageW(&Live);
	DispatchMessageW(&Live);
	TIMER_CHECK(Calls == 2 && !Timer.Enabled);
	auto Target = MakeComponent<TComponent>(TConstructionContext(Ui));
	Event.As<>().BindRuntime(*Target, Tick);
	Timer.Enabled = true;
	auto Expired = NextTimerMessage(Receiver);
	Target.reset();
	DispatchMessageW(&Expired);
	TIMER_CHECK(Calls == 2);
	Event.As<>().BindRuntime(*Owner, Tick);
	auto Cleared = NextTimerMessage(Receiver);
	Event.Clear();
	DispatchMessageW(&Cleared);
	TIMER_CHECK(Calls == 2);
	auto Other = MakeComponent<TTimer>(TConstructionContext(Ui));
	Other->Interval = UINT32_MAX;
	Other->GetOnTimer().BindRuntime(*Other,
		[&](TComponent&)
		{
			++Calls;
		});
	Timer.GetOnTimer().BindRuntime(*Owner, Tick);
	TIMER_CHECK(TimerReceivers() == After && Other->Interval == UINT32_MAX);
	auto First = NextTimerMessage(Receiver);
	Timer.Enabled = false;
	DispatchMessageW(&First);
	TIMER_CHECK(Calls == 2);
	Other->Interval = USER_TIMER_MINIMUM;
	Other->GetOnTimer().BindRuntime(*Owner,
		[&](TComponent&)
		{
			++Calls;
			Owner.reset();
			Other.reset();
		});
	const auto Shared = NextTimerMessage(Receiver);
	TIMER_CHECK(TimerReceivers() == After && Shared.wParam != Cleared.wParam);
	DispatchMessageW(&Shared);
	TIMER_CHECK(!Owner && !Other && Calls == 3 && TimerReceivers() == Before);
	auto Replacement = MakeComponent<TTimer>(TConstructionContext(Ui));
	Replacement->Interval = USER_TIMER_MINIMUM;
	Replacement->GetOnTimer().BindRuntime(*Replacement,
		[&](TComponent&)
		{
			++Calls;
		});
	auto Receivers = TimerReceivers();
	for (auto W : Before)
		Receivers.erase(W);
	TIMER_CHECK(Receivers.size() == 1);
	const auto ReplacementTick = NextTimerMessage(*Receivers.begin());
	SendMessageW(*Receivers.begin(), WM_TIMER, Shared.wParam, 0);
	TIMER_CHECK(Calls == 3 && ReplacementTick.wParam != Shared.wParam);
	DispatchMessageW(&ReplacementTick);
	TIMER_CHECK(Calls == 4);
}

class TConstructingTimerOwner final : public TComponent
{
public:
	explicit TConstructingTimerOwner(TConstructionKey Key)
		: TComponent(Key)
	{
		const auto Before = TimerReceivers();
		auto& Timer = Create<TTimer>();
		Timer.Interval = USER_TIMER_MINIMUM;
		Timer.GetOnTimer().BindRuntime(*this,
			[this](TComponent& Sender)
			{
				++Calls;
				static_cast<TTimer&>(Sender).Enabled = false;
			});
		TIMER_CHECK(!IsApplicationReady() && TimerReceivers() == Before);
	}

	unsigned Calls = 0;
};

void TimerConstruction()
{
	const auto Before = TimerReceivers();
	TUiContext Ui;
	auto Owner = MakeComponent<TConstructingTimerOwner>(TConstructionContext(Ui));
	auto Receivers = TimerReceivers();
	for (auto W : Before)
		Receivers.erase(W);
	TIMER_CHECK(Receivers.size() == 1 && Owner->IsApplicationReady());
	auto Message = NextTimerMessage(*Receivers.begin());
	DispatchMessageW(&Message);
	TIMER_CHECK(Owner->Calls == 1);
}

void TimerLoading()
{
	const auto Before = TimerReceivers();
	TUiContext Ui;
	for (const auto Mode : { TConstructionMode::Design(), TConstructionMode::Runtime() })
	{
		TLoadCoordinator Load(Ui, Mode);
		// A frame document is never realized as a form; its timer starts when the load commits.
		auto Root = MakeComponent<TFrame>(Load.GetConstructionContext());
		auto& Timer = Root->Create<TTimer>();
		Timer.Interval = USER_TIMER_MINIMUM;
		unsigned Calls = 0;
		Timer.GetOnTimer().BindRuntime(*Root,
			[&](TComponent&)
			{
				++Calls;
				Timer.Enabled = false;
			});
		TIMER_CHECK(TimerReceivers() == Before);
		Load.Commit();
		auto Current = TimerReceivers();
		for (auto W : Before)
			Current.erase(W);
		if (Mode.GetCreationMode() == TCreationMode::Runtime)
		{
			TIMER_CHECK(Current.size() == 1);
			const auto M = NextTimerMessage(*Current.begin());
			DispatchMessageW(&M);
			TIMER_CHECK(Calls == 1);
		}
		else
		{
			TIMER_CHECK(Current.empty() && Calls == 0);
		}
	}
	TLoadCoordinator Aborted(Ui);
	auto Root = MakeComponent<TForm>(Aborted.GetConstructionContext());
	auto& Timer = Root->Create<TTimer>();
	Timer.GetOnTimer().BindRuntime(*Root, [](TComponent&) {});
	Aborted.Abort();
	TIMER_CHECK(TimerReceivers() == Before);
}

class TTimerTestForm final : public TForm
{
public:
	explicit TTimerTestForm(TConstructionKey Key)
		: TForm(Key)
	{
	}

	unsigned Calls = 0;

	void ClockTick(TComponent& Sender)
	{
		TIMER_CHECK(Sender.GetOwner() == this);
		++Calls;
		static_cast<TTimer&>(Sender).Enabled = false;
	}
};

void TimerDocument()
{
	constexpr auto RootId = "00000000000000000000000000000001", TimerId = "00000000000000000000000000000002";
	TFormDocument Document;
	auto& D = Document.GetData();
	D.Root = RootId;
	TFormNode Root;
	Root.Id = RootId;
	Root.Class = "TForm";
	Root.Name = "ClockForm";
	Root.HasParent = true;
	Root.Components = { TimerId };
	TFormNode Timer;
	Timer.Id = TimerId;
	Timer.Class = "TTimer";
	Timer.Name = "Clock";
	D.Nodes.push_back(Root);
	D.Nodes.push_back(Timer);
	D.ZOrder.emplace_back(RootId);
	const auto Components = GetBuiltinFormComponents();
	const auto& Catalog = Components->GetCatalog();
	const auto Normal = NormalizeForm(Document, Catalog);
	const auto Bytes = WriteForm(Document, Catalog);
	TIMER_CHECK(ReadForm(Bytes, Catalog) == Normal && WriteForm(Normal, Catalog) == Bytes && Normal.GetData().Nodes.back().Events.empty());
	TIMER_CHECK(Bytes.find("\"Interval\"") == Bytes.npos);
	TUiContext Ui;
	TFormLoadOptions Options;
	Options.Components = Components;
	auto Loaded = LoadForm(Ui, Normal, Options);
	auto Clock = Loaded.GetReference<TTimer>(TimerId);
	TIMER_CHECK(Clock.Get()->Enabled && Clock.Get()->Interval == 1000);
	for (auto N : { std::int64_t{ -1 }, std::int64_t{ UINT32_MAX } + 1 })
	{
		auto Invalid = Document;
		Invalid.GetData().Nodes.back().Properties.emplace_back("Interval", N);
		TIMER_CHECK(Throws<TFormError>(
			[&]
			{
				(void)NormalizeForm(Invalid, Catalog);
			}));
	}
	Clock.Get()->Interval = UINT32_MAX;
	Clock.Get()->Enabled = false;
	auto Saved = CaptureForm(Loaded).GetDocument();
	auto Again = LoadForm(Ui, WriteForm(Saved, Catalog), Options);
	auto Copy = Again.GetReference<TTimer>(TimerId);
	TIMER_CHECK(!Copy.Get()->Enabled && Copy.Get()->Interval == UINT32_MAX);

	const auto Before = TimerReceivers();
	auto Named = Document;
	Named.GetData().Nodes.front().Properties.emplace_back("Visible", false);
	auto& ClockNode = Named.GetData().Nodes.back();
	ClockNode.Properties.emplace_back("Interval", std::int64_t{ 1 });
	ClockNode.Events.emplace_back("OnTimer", "ClockTick");
	const TTypedFormRuntimeAdapter<TTimerTestForm> Adapter(+[](TTimerTestForm&, THandlerTable<TTimerTestForm>& Handlers)
		{
			Handlers.Register<&TTimerTestForm::ClockTick>("ClockTick");
		});
	Options.RuntimeAdapter = &Adapter;
	auto Bad = Named;
	Bad.GetData().Nodes.back().Events.front().Symbol = "MissingTick";
	TIMER_CHECK(Throws<TFormLoadError>(
					[&]
					{
						(void)LoadForm(Ui, Bad, Options);
					}) &&
		TimerReceivers() == Before);
	auto Compiled = LoadForm(Ui, Named, Options);
	auto& Form = static_cast<TTimerTestForm&>(Compiled.GetRoot());
	auto& Bound = *Compiled.GetReference<TTimer>(TimerId).Get();
	TIMER_CHECK(Bound.GetOnTimer().GetBindingKind() == TEventBindingKind::Named && TimerReceivers().size() == Before.size() + 1);
	Form.Realize();
	TIMER_CHECK(!IsWindowVisible(Form.GetHandle()) && Bound.Interval == 1);
	auto Receivers = TimerReceivers();
	for (auto Receiver : Before)
		Receivers.erase(Receiver);
	TIMER_CHECK(Receivers.size() == 1);
	const auto Message = NextTimerMessage(*Receivers.begin());
	DispatchMessageW(&Message);
	TIMER_CHECK(Form.Calls == 1 && !Bound.Enabled && Bound.Interval == 1);
}

template<class TClock>
void TimerAllocation()
{
}

#undef TIMER_CHECK
