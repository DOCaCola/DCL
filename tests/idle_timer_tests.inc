#define IDLE_CHECK(E)                                                                                                                                \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool Passed = static_cast<bool>(E);                                                                                                    \
		CHECK(Passed);                                                                                                                               \
		if (!Passed)                                                                                                                                 \
			throw TScenarioFailure{};                                                                                                                \
	}                                                                                                                                                \
	while (false)

void IdleTimerPump()
{
	using Edge = TIdleTimerAutoEvent;
	TUiContext Ui;
	TApplication App(Ui);
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	RealizeHost(*Root, TDesktopPolicy::Hidden);
	auto& Timer = Root->Create<TIdleTimer>();
	TUiContext ForeignUi;
	auto Foreign = MakeComponent<TForm>(TConstructionContext(ForeignUi));
	RealizeHost(*Foreign, TDesktopPolicy::Hidden);
	auto& End = Root->Create<TIdleTimer>();
	auto& Events = Root->Create<TApplicationEvents>();
	std::string Trace;
	const auto Thread = GetCurrentThreadId();
	IDLE_CHECK(Timer.Enabled && Timer.Interval == 1000 && !Timer.AutoEnabled && Timer.AutoStartEvent == Edge::OnIdle &&
		Timer.AutoEndEvent == Edge::OnUserInput);
	Timer.Interval = 1;
	Timer.AutoEnabled = true;
	Timer.GetOnStartTimer().BindRuntime(*Root,
		[&](TComponent& S)
		{
			IDLE_CHECK(&S == &Timer);
			Trace += 'S';
		});
	Timer.GetOnTimer().BindRuntime(*Root,
		[&](TComponent& S)
		{
			IDLE_CHECK(&S == &Timer && Thread == GetCurrentThreadId() && Trace == "Sii");
			Trace += 'T';
			IDLE_CHECK(PostMessageW(Root->GetHandle(), WM_KEYUP, VK_F8, 0));
		});
	Timer.GetOnStopTimer().BindRuntime(*Root,
		[&](TComponent&)
		{
			Trace += 'U';
			IDLE_CHECK(PostMessageW(Root->GetHandle(), WM_CLOSE, 0, 0));
		});
	End.Interval = UINT32_MAX;
	End.AutoEnabled = true;
	End.AutoStartEvent = Edge::OnIdleEnd;
	End.GetOnTimer().BindRuntime(*Root,
		[](TComponent&)
		{
			IDLE_CHECK(false);
		});
	End.GetOnStartTimer().BindRuntime(*Root,
		[&](TComponent&)
		{
			Trace += 'E';
		});
	End.GetOnStopTimer().BindRuntime(*Root,
		[&](TComponent&)
		{
			Trace += 'e';
		});
	Events.GetOnIdle().BindRuntime(*Root,
		[&](TComponent&, bool& Done)
		{
			if (Trace == "S")
			{
				IDLE_CHECK(PostMessageW(Foreign->GetHandle(), WM_NULL, 0, 0));
				Trace += 'i';
				Done = false;
			}
			else if (Trace == "Si")
				Trace += 'i';
		});
	IDLE_CHECK(App.Run(*Root) == 0 && Trace == "SiiTEUe" && Timer.Enabled && Timer.AutoEnabled);
	IDLE_CHECK(!App.GetLastException() && End.Interval == UINT32_MAX);
}

void IdleTimerChunks()
{
	using Edge = TIdleTimerAutoEvent;
	TUiContext Ui;
	TApplication App(Ui);
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	RealizeHost(*Root, TDesktopPolicy::Hidden);
	auto& Timer = Root->Create<TIdleTimer>();
	IDLE_CHECK(!Timer.FireOnIdle);
	Timer.AutoEnabled = true;
	Timer.Interval = 0;
	Timer.AutoEndEvent = Edge::OnIdleEnd;
	Timer.FireOnIdle = true;
	auto& Unbound = Root->Create<TIdleTimer>();
	Unbound.AutoEnabled = true;
	Unbound.Interval = 0;
	auto& Events = Root->Create<TApplicationEvents>();
	int Pass = 0, Chunks = 0, Ends = 0, Inputs = 0, Updates = 0;
	auto& End = Root->Create<TIdleTimer>();
	End.Interval = UINT32_MAX;
	End.AutoEnabled = true;
	End.AutoStartEvent = Edge::OnIdleEnd;
	End.AutoEndEvent = Edge::OnIdleEnd;
	End.GetOnTimer().BindRuntime(*Root,
		[](TComponent&)
		{
			IDLE_CHECK(false);
		});
	End.GetOnStartTimer().BindRuntime(*Root,
		[&](TComponent&)
		{
			++Ends;
		});
	Events.GetOnIdle().BindRuntime(*Root,
		[&](TComponent&, bool& Done)
		{
			IDLE_CHECK(Done && ++Pass <= 4);
			if (Pass == 1)
				Done = false;
			if (Pass == 3)
			{
				IDLE_CHECK(Chunks == 1 && Inputs == 2 && Ends == 1 && !Timer.FireOnIdle);
				Timer.FireOnIdle = true;
			}
		});
	Events.GetOnMessage().BindRuntime(*Root,
		[&](TComponent&, const MSG& Message, bool&)
		{
			if (Message.message == WM_KEYUP && Message.wParam == VK_F8)
			{
				IDLE_CHECK(Chunks == 1 && Ends == 1 && !Timer.FireOnIdle);
				++Inputs;
			}
		});
	Timer.GetOnTimer().BindRuntime(*Root,
		[&](TComponent& Sender)
		{
			++Chunks;
			IDLE_CHECK(&Sender == &Timer && Pass == Chunks + 1);
			if (Chunks == 1)
			{
				IDLE_CHECK(PostMessageW(Root->GetHandle(), WM_KEYUP, VK_F8, 0));
				IDLE_CHECK(PostMessageW(Root->GetHandle(), WM_KEYUP, VK_F8, 0));
			}
			else if (Chunks == 3)
			{
				Timer.Enabled = false;
				Unbound.FireOnIdle = true;
			}
		});
	auto& Actions = Root->Create<TActionList>();
	auto& Observer = Actions.Add();
	Root->SetActionList(TComponentRef<TActionList>(Actions));
	Observer.GetOnUpdate().BindRuntime(*Root,
		[&](TComponent&)
		{
			++Updates;
			IDLE_CHECK(Chunks == 3 && !Timer.Enabled && Ends == 1);
			IDLE_CHECK(PostMessageW(Root->GetHandle(), WM_CLOSE, 0, 0));
		});
	IDLE_CHECK(App.Run(*Root) == 0 && !App.GetLastException());
	IDLE_CHECK(Pass == 4 && Chunks == 3 && Ends == 2 && Updates == 1);
}

void IdleTimerMatchingEdges()
{
	TUiContext Ui;
	TApplication App(Ui);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	RealizeHost(*Form, TDesktopPolicy::Hidden);
	auto& Timer = Form->Create<TIdleTimer>();
	Timer.AutoEnabled = true;
	Timer.AutoStartEvent = TIdleTimerAutoEvent::OnUserInput;
	Timer.Interval = UINT32_MAX;
	std::string Trace;
	Timer.GetOnTimer().BindRuntime(*Form,
		[](TComponent&)
		{
			IDLE_CHECK(false);
		});
	Timer.GetOnStopTimer().BindRuntime(*Form,
		[&](TComponent&)
		{
			Trace += '-';
		});
	Timer.GetOnStartTimer().BindRuntime(*Form,
		[&](TComponent&)
		{
			Trace += '+';
			IDLE_CHECK(PostMessageW(Form->GetHandle(), Trace.size() == 1 ? WM_KEYUP : WM_CLOSE, VK_F8, 0));
		});
	IDLE_CHECK(PostMessageW(Form->GetHandle(), WM_KEYUP, VK_F8, 0));
	IDLE_CHECK(App.Run(*Form) == 0 && Trace == "+-+" && Timer.Enabled);
}

void IdleTimerManual()
{
	TUiContext Ui;
	const auto Before = TimerReceivers();
	auto Owner = MakeComponent<TComponent>(TConstructionContext(Ui));
	auto& Timer = Owner->Create<TIdleTimer>();
	std::string Trace;
	Timer.Interval = 0;
	Timer.GetOnStartTimer().BindRuntime(*Owner,
		[&](TComponent&)
		{
			Trace += '+';
		});
	Timer.GetOnStopTimer().BindRuntime(*Owner,
		[&](TComponent&)
		{
			Trace += '-';
		});
	Timer.GetOnTimer().BindRuntime(*Owner,
		[&](TComponent&)
		{
			Trace += 'x';
		});
	IDLE_CHECK(Trace.empty() && TimerReceivers() == Before);
	Timer.Interval = 1;
	auto Receivers = TimerReceivers();
	for (auto Window : Before)
		Receivers.erase(Window);
	IDLE_CHECK(Receivers.size() == 1 && Trace == "+");
	const auto Window = *Receivers.begin();
	auto Old = NextTimerMessage(Window);
	Timer.Interval = UINT32_MAX;
	IDLE_CHECK(Timer.Interval == UINT32_MAX && Trace == "+-+");
	Timer.AutoEnabled = true;
	Timer.Enabled = false;
	Timer.Enabled = true;
	DispatchMessageW(&Old);
	IDLE_CHECK(Trace == "+-+-");
	Timer.Interval = 1;
	Timer.AutoEnabled = false;
	auto Replaced = NextTimerMessage(Window);
	auto& Slot = TIdleTimer::StaticClass().FindEvent("OnTimer")->Get(Timer);
	Slot.As<>().BindRuntime(*Owner,
		[&](TComponent&)
		{
			Trace += 'T';
			Owner.reset();
		});
	DispatchMessageW(&Replaced);
	IDLE_CHECK(Trace == "+-+-+-+");
	auto Current = NextTimerMessage(Window);
	DispatchMessageW(&Current);
	IDLE_CHECK(!Owner && Trace == "+-+-+-+T" && TimerReceivers() == Before);
	for (bool AtStart : { false, true })
	{
		auto Other = MakeComponent<TIdleTimer>(TConstructionContext(Ui));
		unsigned Calls = 0;
		auto& Event = AtStart ? Other->GetOnStartTimer() : Other->GetOnStopTimer();
		Event.BindRuntime(*Other,
			[&](TComponent&)
			{
				++Calls;
				Other.reset();
			});
		Other->GetOnTimer().BindRuntime(*Other, [](TComponent&) {});
		if (!AtStart)
			Other->Enabled = false;
		IDLE_CHECK(Calls == 1 && !Other && TimerReceivers() == Before);
	}
}

class TIdleTimerOwner final : public TComponent
{
public:
	explicit TIdleTimerOwner(TConstructionKey Key)
		: TComponent(Key)
	{
		auto& Timer = Create<TIdleTimer>();
		Timer.Interval = 1;
		Timer.GetOnStartTimer().BindRuntime(*this,
			[this](TComponent& S)
			{
				IDLE_CHECK(IsApplicationReady() && static_cast<TIdleTimer&>(S).GetOnTimer().GetReceiver().Get() == this);
				++Starts;
			});
		Timer.GetOnTimer().BindRuntime(*this,
			[this](TComponent&)
			{
				++Ticks;
			});
		IDLE_CHECK(!Starts && !Ticks);
	}

	unsigned Starts = 0, Ticks = 0;
};

void IdleTimerReadiness()
{
	TUiContext Ui;
	const auto Before = TimerReceivers();
	auto Owner = MakeComponent<TIdleTimerOwner>(TConstructionContext(Ui));
	auto Receivers = TimerReceivers();
	for (auto W : Before)
		Receivers.erase(W);
	IDLE_CHECK(Receivers.size() == 1 && Owner->Starts == 0);
	const auto Window = *Receivers.begin();
	auto Ready = NextTimerMessage(Window);
	DispatchMessageW(&Ready);
	auto Tick = NextTimerMessage(Window);
	DispatchMessageW(&Tick);
	IDLE_CHECK(Owner->Starts == 1 && Owner->Ticks == 1);
	Owner.reset();
	IDLE_CHECK(TimerReceivers() == Before);

	auto Timer = MakeComponent<TIdleTimer>(TConstructionContext(Ui));
	Timer->Interval = 1;
	auto Receiver = MakeComponent<TComponent>(TConstructionContext(Ui));
	unsigned Stops = 0, Calls = 0;
	Timer->GetOnStopTimer().BindRuntime(*Timer,
		[&](TComponent&)
		{
			++Stops;
		});
	Timer->GetOnTimer().BindRuntime(*Receiver,
		[&](TComponent&)
		{
			++Calls;
		});
	Receivers = TimerReceivers();
	for (auto W : Before)
		Receivers.erase(W);
	IDLE_CHECK(Receivers.size() == 1);
	auto Old = NextTimerMessage(*Receivers.begin());
	Receiver.reset();
	DispatchMessageW(&Old);
	IDLE_CHECK(!Calls && !Stops);
	auto Stop = NextTimerMessage(*Receivers.begin());
	DispatchMessageW(&Stop);
	DispatchMessageW(&Old);
	IDLE_CHECK(Stops == 1 && Calls == 0);
}

#undef IDLE_CHECK

class TIdleClockForm final : public TForm
{
public:
	explicit TIdleClockForm(TConstructionKey Key)
		: TForm(Key)
	{
	}

	std::string Trace;

	void Started(TComponent&)
	{
		Trace += '+';
	}

	void Stopped(TComponent&)
	{
		Trace += '-';
	}

	void Tick(TComponent& Sender)
	{
		Trace += 'T';
		static_cast<TIdleTimer&>(Sender).Enabled = false;
		CHECK(PostMessageW(GetHandle(), WM_CLOSE, 0, 0));
	}
};

void IdleTimerDocument()
{
	constexpr auto RootId = "00000000000000000000000000000001", ClockId = "00000000000000000000000000000002";
	TFormDocument Document;
	auto& Data = Document.GetData();
	Data.Root = RootId;
	TFormNode Root;
	Root.Id = RootId;
	Root.Class = "TForm";
	Root.Name = "IdleForm";
	Root.HasParent = true;
	Root.Components = { ClockId };
	Root.Properties.emplace_back("Visible", false);
	TFormNode Clock;
	Clock.Id = ClockId;
	Clock.Class = "TIdleTimer";
	Clock.Name = "IdleClock";
	Data.Nodes.push_back(Root);
	Data.Nodes.push_back(Clock);
	Data.ZOrder.emplace_back(RootId);
	TUiContext Ui;
	TFormLoadOptions Options;
	Options.Components = GetBuiltinFormComponents();
	const auto& Catalog = Options.Components->GetCatalog();
	const auto Defaults = NormalizeForm(Document, Catalog);
	CHECK(ReadForm(WriteForm(Document, Catalog), Catalog) == Defaults && Defaults.GetData().Nodes.back().Events.empty());
	for (const auto Name : { "Interval", "AutoStartEvent", "AutoEndEvent" })
	{
		auto Bad = Document;
		Bad.GetData().Nodes.back().Properties.emplace_back(Name, std::int64_t{ -1 });
		CHECK(Throws<TFormError>(
			[&]
			{
				(void)NormalizeForm(Bad, Catalog);
			}));
	}
	auto& Authored = Data.Nodes.back();
	Authored.Properties.emplace_back("Interval", std::int64_t{ 1 });
	Authored.Properties.emplace_back("AutoEnabled", true);
	Authored.Events.emplace_back("OnStartTimer", "Started");
	Authored.Events.emplace_back("OnStopTimer", "Stopped");
	Authored.Events.emplace_back("OnTimer", "Tick");
	const TTypedFormRuntimeAdapter<TIdleClockForm> Adapter(+[](TIdleClockForm&, THandlerTable<TIdleClockForm>& H)
		{
			H.Register<&TIdleClockForm::Started>("Started");
			H.Register<&TIdleClockForm::Stopped>("Stopped");
			H.Register<&TIdleClockForm::Tick>("Tick");
		});
	const auto Before = TimerReceivers();
	Options.RuntimeAdapter = &Adapter;
	auto Missing = Document;
	Missing.GetData().Nodes.back().Events.back().Symbol = "Missing";
	CHECK(Throws<TFormLoadError>(
			  [&]
			  {
				  (void)LoadForm(Ui, Missing, Options);
			  }) &&
		TimerReceivers() == Before);
	auto Loaded = LoadForm(Ui, WriteForm(Document, Catalog), Options);
	auto& Form = static_cast<TIdleClockForm&>(Loaded.GetRoot());
	auto& Bound = *Loaded.GetReference<TIdleTimer>(ClockId).Get();
	CHECK(Bound.AutoEnabled && Bound.GetOnTimer().GetSymbol() == "Tick" && Form.Trace.empty() && TimerReceivers() == Before);
	TApplication App(Ui);
	CHECK(App.Run(Form) == 0 && Form.Trace == "+T-" && !Bound.Enabled && !App.GetLastException());
}
