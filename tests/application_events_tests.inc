void ApplicationEventsRuntime()
{
	TUiContext Ui, OtherUi;
	TApplication App(Ui), OtherApp(OtherUi);
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	RealizeHost(*Root, TDesktopPolicy::Hidden);
	auto Peer = MakeComponent<TForm>(TConstructionContext(Ui));
	RealizeHost(*Peer, TDesktopPolicy::Hidden);
	auto& First = Root->Create<TApplicationEvents>();
	auto Owner = MakeComponent<TComponent>(TConstructionContext(Ui));
	auto& Removed = Owner->Create<TApplicationEvents>();
	auto& Last = Peer->Create<TApplicationEvents>();
	auto Foreign = MakeComponent<TApplicationEvents>(TConstructionContext(OtherUi));
	std::string Trace;
	Foreign->GetOnActivate().BindRuntime(*Foreign,
		[&](TComponent&)
		{
			Trace += 'X';
		});
	Removed.GetOnActivate().BindRuntime(Removed,
		[&](TComponent&)
		{
			Trace += 'R';
		});
	First.GetOnActivate().BindRuntime(First,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &First);
			Trace += 'A';
		});
	First.GetOnDeactivate().BindRuntime(First,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &First);
			Trace += 'd';
			First.CancelDispatch();
		});
	Last.GetOnDeactivate().BindRuntime(Last,
		[&](TComponent&)
		{
			Trace += 'x';
		});
	Last.GetOnActivate().BindRuntime(Last,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &Last);
			Trace += 'B';
			if (Owner)
			{
				Owner.reset();
				auto& Added = Peer->Create<TApplicationEvents>();
				Added.GetOnActivate().BindRuntime(Added,
					[&Trace, Expected = &Added](TComponent& S)
					{
						CHECK(&S == Expected);
						Trace += 'C';
					});
				First.Activate();
				SendMessageW(Peer->GetHandle(), WM_ACTIVATEAPP, FALSE, 0);
			}
		});
	Root->Hint = L"Inspect|Inspect the current item";
	Root->ShowHint = true;
	unsigned HintChanges = 0, HintShows = 0;
	First.GetOnHint().BindRuntime(First,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &First);
			++HintChanges;
		});
	First.GetOnShowHint().BindRuntime(First,
		[&](TComponent&, std::wstring& Text, bool& Show)
		{
			CHECK(Text == L"Inspect" && Show);
			++HintShows;
			Text = L"Inspect item";
		});
	unsigned IdlePass = 0, Updates = 0;
	auto& Actions = Root->Create<TActionList>();
	auto& Observer = Actions.Add();
	Root->SetActionList(TComponentRef<TActionList>(Actions));
	Observer.GetOnUpdate().BindRuntime(*Root,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &Observer && IdlePass == 3);
			++Updates;
			if (IdlePass >= 3)
				CHECK(PostMessageW(Root->GetHandle(), WM_CLOSE, 0, 0));
		});
	Last.GetOnIdle().BindRuntime(Last,
		[&](TComponent& Sender, bool& Done)
		{
			CHECK(&Sender == &Last && Done && Updates == 0);
			if (++IdlePass == 1)
			{
				SendMessageW(Root->GetHandle(), WM_MOUSEMOVE, 0, MAKELPARAM(8, 8));
				SendMessageW(Root->GetHandle(), WM_MOUSEHOVER, 0, MAKELPARAM(8, 8));
				CHECK(App.Hint == L"Inspect the current item");
				SendMessageW(Root->GetHandle(), WM_MOUSELEAVE, 0, 0);
				CHECK(HintChanges == 2 && HintShows == 1 && App.Hint.empty());
				Done = false;
				CHECK(PostMessageW(Root->GetHandle(), WM_ACTIVATEAPP, TRUE, 0));
			}
			else if (IdlePass == 2)
			{
				CHECK(Trace == "BdA");
				SendMessageW(Root->GetHandle(), WM_ACTIVATEAPP, TRUE, 0);
				SendMessageW(Peer->GetHandle(), WM_ACTIVATEAPP, TRUE, 0);
				Done = false;
			}
			else
			{
				CHECK(IdlePass == 3 && Trace == "BdAACB");
			}
		});
	First.GetOnIdle().BindRuntime(First,
		[&](TComponent& Sender, bool& Done)
		{
			CHECK(&Sender == &First && (IdlePass == 1 || IdlePass == 2));
			CHECK(Done == !Trace.empty());
		});
	CHECK(Trace.empty() && !IsWindowVisible(Root->GetHandle()) && !IsWindowVisible(Peer->GetHandle()));
	CHECK(App.Run(*Root) == 0 && IdlePass == 3 && Updates == 1 && Trace == "BdAACB");
	CHECK(Peer->HandleAllocated());
	SendMessageW(Peer->GetHandle(), WM_ACTIVATEAPP, FALSE, 0);
	CHECK(Trace == "BdAACB");
	First.GetOnIdle().Clear();
	Last.GetOnIdle().Clear();
	RealizeHost(*Root, TDesktopPolicy::Hidden);
	CHECK(PostMessageW(Root->GetHandle(), WM_ACTIVATEAPP, TRUE, 0));
	CHECK(PostMessageW(Root->GetHandle(), WM_CLOSE, 0, 0));
	CHECK(App.Run(*Root) == 0 && Trace == "BdAACBACB");
	CHECK(!App.GetLastException() && !OtherApp.GetLastException());
}

int ApplicationWindowEvents()
{
	TUiContext Ui;
	TApplication App(Ui);
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	auto Peer = MakeComponent<TForm>(TConstructionContext(Ui));
	Peer->Show();
	auto& Events = Peer->Create<TApplicationEvents>();
	const DWORD Thread = GetCurrentThreadId();
	std::string Trace;
	Events.GetOnMinimize().BindRuntime(Events,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &Events && Thread == GetCurrentThreadId() && IsIconic(Root->GetHandle()));
			Trace += 'M';
		});
	Events.GetOnRestore().BindRuntime(Events,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &Events && Thread == GetCurrentThreadId() && !IsIconic(Root->GetHandle()));
			Trace += 'R';
		});
	Events.GetOnSettingChange().BindRuntime(Events,
		[&](TComponent& Sender, UINT Flag, const std::wstring& Section)
		{
			CHECK(&Sender == &Events && Thread == GetCurrentThreadId() && Flag == SPI_SETWORKAREA);
			CHECK(Section == (Trace == "MRMR" ? L"Desktop" : L""));
			Trace += 'S';
		});
	Root->SetWindowState(TWindowState::Minimized);
	Root->Show();
	Events.GetOnIdle().BindRuntime(Events,
		[&](TComponent&, bool&)
		{
			CHECK(Trace == "M");
			Peer->SetWindowState(TWindowState::Minimized);
			Peer->SetWindowState(TWindowState::Normal);
			SendMessageW(Peer->GetHandle(), WM_SETTINGCHANGE, SPI_SETWORKAREA, 0);
			CHECK(Trace == "M");
			Root->SetWindowState(TWindowState::Normal);
			Root->SetWindowState(TWindowState::Maximized);
			Root->SetWindowState(TWindowState::Normal);
			CHECK(Trace == "MR");
			Root->SetWindowState(TWindowState::Minimized);
			Root->SetWindowState(TWindowState::Minimized);
			SendMessageW(Root->GetHandle(), WM_SIZE, SIZE_MINIMIZED, 0);
			CHECK(Trace == "MRM");
			Root->SetWindowState(TWindowState::Maximized);
			CHECK(Trace == "MRMR");
			SendMessageW(Root->GetHandle(), WM_SETTINGCHANGE, SPI_SETWORKAREA, reinterpret_cast<LPARAM>(L"Desktop"));
			SendMessageW(Root->GetHandle(), WM_SETTINGCHANGE, SPI_SETWORKAREA, 0);
			CHECK(PostMessageW(Root->GetHandle(), WM_CLOSE, 0, 0));
		});
	CHECK(App.Run(*Root) == 0 && Trace == "MRMRSS");
	return 0;
}

void ApplicationTitleAndHints()
{
	TUiContext Ui;
	TApplication App(Ui);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	Form->Caption = L"Document";
	auto& Settings = Form->Create<TApplicationProperties>();
	CHECK(Settings.Title.empty() && Settings.HintShortCuts && App.Title == L"dcl_tests");
	Settings.Title = L"Reader";
	Settings.ShowMainForm = false;
	auto& List = Form->Create<TActionList>();
	Form->SetActionList(TComponentRef<TActionList>(List));
	auto& Action = List.Add();
	Action.Caption = L"Open";
	Action.Hint = L"Open|Choose a file";
	Action.SetShortcut(TShortcut{ 'O', true });
	auto& Button = Form->Create<TButton>();
	Button.Parent = Form.get();
	Button.SetAction(TComponentRef<TAction>(Action));
	Button.ShowHint = true;
	const DWORD Thread = GetCurrentThreadId();
	unsigned Changes = 0, Shows = 0;
	Settings.GetOnTitleChange().BindRuntime(Settings,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &Settings && Thread == GetCurrentThreadId());
			CHECK(App.Title == (Changes == 0 ? L"Reader" : L"Library"));
			++Changes;
		});
	Settings.GetOnShowHint().BindRuntime(Settings,
		[&](TComponent&, std::wstring& Text, bool& Show)
		{
			CHECK(Show && Text == (Shows == 0 ? L"Open (Ctrl+O)" : L"Open"));
			++Shows;
			Show = false;
		});
	Settings.GetOnIdle().BindRuntime(Settings,
		[&](TComponent&, bool&)
		{
			CHECK(Changes == 1 && App.HintShortCuts);
			App.Title = L"Reader";
			App.Title = L"Library";
			App.Title = L"Library";
			CHECK(Changes == 2 && Form->Caption == L"Document");
			for (const bool Enabled : { true, false })
			{
				App.HintShortCuts = Enabled;
				const auto Window = Button.GetHandle();
				SendMessageW(Window, WM_MOUSEMOVE, 0, MAKELPARAM(4, 4));
				SendMessageW(Window, WM_MOUSEHOVER, 0, MAKELPARAM(4, 4));
				CHECK(App.Hint == L"Choose a file" && Action.Hint == L"Open|Choose a file");
				SendMessageW(Window, WM_MOUSELEAVE, 0, 0);
			}
			CHECK(PostMessageW(Form->GetHandle(), WM_CLOSE, 0, 0));
		});
	CHECK(App.Run(*Form) == 0 && Changes == 2 && Shows == 2);
}

void ApplicationEventsModal()
{
	TUiContext Ui;
	TApplication App(Ui);
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	RealizeHost(*Root, TDesktopPolicy::Hidden);
	auto Outer = RetirementDialog(Ui, *Root), Inner = RetirementDialog(Ui, *Outer);
	auto& Events = Root->Create<TApplicationEvents>();
	std::string Trace;
	Events.GetOnModalBegin().BindRuntime(Events,
		[&](TComponent& S)
		{
			CHECK(&S == &Events);
			Trace += 'B';
			if (Trace == "BB")
				Inner->FinishModal(TModalResult::Accepted);
		});
	Events.GetOnModalEnd().BindRuntime(Events,
		[&](TComponent& S)
		{
			CHECK(&S == &Events);
			Trace += 'E';
		});
	Detail::TFormTestAccess::BeforeModalLoop(+[](TForm&)
		{
			throw std::runtime_error("modal setup");
		});
	CHECK(Throws<std::runtime_error>(
			  [&]
			  {
				  Outer->ShowModal(*Root, SW_HIDE);
			  }) &&
		Trace.empty());
	TModalRetirementActor Actor;
	Actor.Attach(*Outer);
	Actor.Call = [&]
	{
		CHECK(Trace == "B");
		CHECK(Inner->ShowModal(*Outer, SW_HIDE) == TModalResult::Accepted);
		CHECK(Trace == "BBE");
		Outer->FinishModal(TModalResult::Cancelled);
	};
	Actor.Post();
	CHECK(Outer->ShowModal(*Root, SW_HIDE) == TModalResult::Cancelled);
	Actor.CheckError();
	CHECK(Trace == "BBEE" && !App.GetLastException());
	Events.GetOnModalBegin().BindRuntime(Events,
		[&](TComponent&)
		{
			Trace += 'F';
			throw std::runtime_error("application event");
		});
	CHECK(Outer->ShowModal(*Root, SW_HIDE) == TModalResult::Aborted && Trace == "BBEEFE");
	const auto Error = App.GetLastException();
	CHECK(Error && !App.GetLastDeferredFailure());
	if (Error)
		try
		{
			std::rethrow_exception(Error);
		}
		catch (const std::runtime_error& E)
		{
			CHECK(std::string_view(E.what()) == "application event");
		}
}

void ApplicationEventsLoading()
{
	TUiContext Ui;
	TApplication App(Ui);
	auto Owner = MakeComponent<TForm>(TConstructionContext(Ui));
	RealizeHost(*Owner, TDesktopPolicy::Hidden);
	auto Dialog = RetirementDialog(Ui, *Owner);
	auto& Control = Owner->Create<TApplicationEvents>();
	Control.GetOnModalBegin().BindRuntime(Control,
		[&](TComponent&)
		{
			Dialog->FinishModal(TModalResult::Accepted);
		});
	const auto Publish = [&]
	{
		CHECK(Dialog->ShowModal(*Owner, SW_HIDE) == TModalResult::Accepted);
	};
	for (auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
	{
		unsigned Calls = 0;
		TLoadCoordinator Load(Ui, Mode);
		// A frame document is never realized as a form; its events start when the load commits.
		auto Form = MakeComponent<TFrame>(Load.GetConstructionContext());
		auto& Pending = Form->Create<TApplicationEvents>();
		Pending.GetOnModalEnd().BindRuntime(*Form,
			[&](TComponent& Sender)
			{
				CHECK(&Sender == &Pending);
				++Calls;
			});
		Publish();
		CHECK(Calls == 0);
		Load.Commit();
		Publish();
		CHECK(Calls == (Mode.GetCreationMode() == TCreationMode::Runtime ? 1U : 0U));
		Form.reset();
		Publish();
		CHECK(Calls == (Mode.GetCreationMode() == TCreationMode::Runtime ? 1U : 0U));
	}
	unsigned Calls = 0;
	TLoadCoordinator Abandoned(Ui);
	auto Form = MakeComponent<TForm>(Abandoned.GetConstructionContext());
	auto& Pending = Form->Create<TApplicationEvents>();
	Pending.GetOnModalBegin().BindRuntime(*Form,
		[&](TComponent&)
		{
			++Calls;
		});
	Abandoned.Abort();
	Publish();
	CHECK(Calls == 0 && !App.GetLastException());
}

class TIdleTestForm final : public TForm
{
public:
	explicit TIdleTestForm(TConstructionKey Key)
		: TForm(Key)
	{
	}

	unsigned Calls = 0;

	void Idle(TComponent& Sender, bool& Done)
	{
		CHECK(Sender.GetOwner() == this && Done);
		if (++Calls == 1)
			Done = false;
		else
			Close();
	}
};

void ApplicationEventsDocument()
{
	TFormDocument Document;
	auto& Data = Document.GetData();
	TFormNode Root, Events;
	Root.Id = "00000000000000000000000000000001";
	Root.Class = "TForm";
	Root.Name = "IdleForm";
	Root.HasParent = true;
	Root.Properties.emplace_back("Visible", false);
	Events.Id = "00000000000000000000000000000002";
	Events.Class = "TApplicationEvents";
	Events.Name = "AppEvents";
	Data.Root = Root.Id;
	Root.Components.push_back(Events.Id);
	Data.ZOrder.emplace_back(Root.Id);
	Data.Nodes = { Root, Events };
	const auto Components = GetBuiltinFormComponents();
	const auto& Catalog = Components->GetCatalog();
	const auto Empty = WriteForm(Document, Catalog);
	const auto Normal = ReadForm(Empty, Catalog);
	CHECK(Normal.GetData().Nodes.back().Events.empty() && Empty.find("OnIdle") == Empty.npos && WriteForm(Normal, Catalog) == Empty);
	const TTypedFormRuntimeAdapter<TIdleTestForm> Adapter(+[](TIdleTestForm&, THandlerTable<TIdleTestForm>& Handlers)
		{
			Handlers.Register<&TIdleTestForm::Idle>("ApplicationIdle");
		});
	TUiContext Ui;
	TApplication App(Ui);
	TFormLoadOptions Options;
	Options.Components = Components;
	Options.RuntimeAdapter = &Adapter;
	Data.Nodes.back().Events.emplace_back("OnActivate", "ApplicationIdle");
	CHECK(Throws<TFormLoadError>(
		[&]
		{
			(void)LoadForm(Ui, Document, Options);
		}));
	Data.Nodes.back().Events.front().Name = "OnIdle";
	auto Loaded = LoadForm(Ui, Document, Options);
	auto& Form = static_cast<TIdleTestForm&>(Loaded.GetRoot());
	const auto& Idle = Loaded.GetReference<TApplicationEvents>(Events.Id).Get()->GetOnIdle();
	CHECK(Idle.GetBindingKind() == TEventBindingKind::Named && Idle.GetSymbol() == "ApplicationIdle");
	CHECK(CaptureForm(Loaded).GetDocument() == Loaded.GetSource());
	CHECK(App.Run(Form) == 0 && Form.Calls == 2 && !App.GetLastException());
}

void ApplicationEventsSessionCycles()
{
	TUiContext Ui;
	for (unsigned Epoch = 0; Epoch < 2; ++Epoch)
	{
		TApplication App(Ui);
		auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
		auto& Subscriber = Root->Create<TApplicationEvents>();
		unsigned Calls = 0;
		Subscriber.GetOnActivate().BindRuntime(Subscriber,
			[&](TComponent& Sender)
			{
				CHECK(&Sender == &Subscriber);
				++Calls;
				if (!Epoch)
					throw std::runtime_error("activation handler");
			});
		RealizeHost(*Root, TDesktopPolicy::Hidden);
		CHECK(!App.GetLastException() && Calls == 0);
		CHECK(PostMessageW(Root->GetHandle(), WM_ACTIVATEAPP, TRUE, 0));
		CHECK(PostMessageW(Root->GetHandle(), WM_CLOSE, 0, 0));
		CHECK(App.Run(*Root) == (Epoch ? 0 : 1) && Calls == 1);
		const auto Error = App.GetLastException();
		CHECK(static_cast<bool>(Error) == (Epoch == 0));
		if (Error)
			try
			{
				std::rethrow_exception(Error);
			}
			catch (const std::runtime_error& E)
			{
				CHECK(std::string_view(E.what()) == "activation handler");
			}
	}
}
