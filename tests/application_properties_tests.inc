struct TApplicationShowReceipt
{
	static inline TApplicationShowReceipt* Active = nullptr;
	HWND Window = nullptr;
	int Command = SW_HIDE;
	unsigned Requests = 0;

	TApplicationShowReceipt()
	{
		Active = this;
		Detail::TFormTestAccess::SubstituteFormShow(+[](HWND Target, int Requested)
			{
				Active->Window = Target;
				Active->Command = Requested;
				++Active->Requests;
				ShowWindow(Target, SW_HIDE);
			});
	}

	~TApplicationShowReceipt()
	{
		Detail::TFormTestAccess::SubstituteFormShow(nullptr);
		Active = nullptr;
	}
};

class TApplicationStartupForm final : public TForm
{
public:
	explicit TApplicationStartupForm(TConstructionKey Key)
		: TForm(Key)
	{
	}

	using TComponent::MoveOwnedComponent;
	bool RefuseCreation = false;

protected:
	std::unique_ptr<TPreparedOwnershipChange> PrepareOwnershipChange(const TOwnershipChange& Change) override
	{
		if (Change.Source == this && Change.Destination == this)
			return {};
		return TForm::PrepareOwnershipChange(Change);
	}

	const wchar_t* NativeCreationText() const override
	{
		if (RefuseCreation)
			throw std::runtime_error("startup realization");
		return TForm::NativeCreationText();
	}
};

void ApplicationPropertiesStartup()
{
	TUiContext Ui;
	TApplication App(Ui);
	TApplicationShowReceipt Show;
	for (const bool Visible : { false, true })
		for (const bool Allow : { false, true })
		{
			auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
			Root->Visible = Visible;
			auto& Options = Root->Create<TApplicationProperties>();
			CHECK(Options.ShowMainForm);
			Options.ShowMainForm = Allow;
			const auto Before = Show.Requests;
			unsigned Passes = 0;
			Options.GetOnIdle().BindRuntime(Options,
				[&](TComponent& Sender, bool&)
				{
					++Passes;
					CHECK(&Sender == &Options && Root->Visible == Visible && Options.ShowMainForm == Allow);
					CHECK(Root->HandleAllocated() && !IsWindowVisible(Root->GetHandle()));
					CHECK(Show.Requests == Before + static_cast<unsigned>(Visible && Allow));
					if (Visible && Allow)
						CHECK(Show.Window == Root->GetHandle() && Show.Command == SW_SHOW);
					const auto Initial = Show.Requests;
					Options.ShowMainForm = !Allow;
					CHECK(Show.Requests == Initial);
					Root->Show(SW_SHOWNOACTIVATE);
					CHECK(Show.Requests == Initial + 1 && Show.Command == SW_SHOWNOACTIVATE);
					Root->Show(SW_HIDE);
					CHECK(Show.Requests == Initial + 2 && Show.Command == SW_HIDE);
					PostQuitMessage(23);
				});
			CHECK(App.Run(*Root) == 23 && Passes == 1 && !App.GetLastException());
		}
	auto Root = MakeComponent<TApplicationStartupForm>(TConstructionContext(Ui));
	auto Other = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& Local = Root->Create<TApplicationProperties>();
	Local.ShowMainForm = false;
	auto& Peer = Other->Create<TApplicationProperties>();
	unsigned LocalCalls = 0, PeerCalls = 0;
	Local.GetOnIdle().BindRuntime(Local,
		[&](TComponent& Sender, bool&)
		{
			CHECK(&Sender == &Local);
			++LocalCalls;
		});
	Peer.GetOnIdle().BindRuntime(Peer,
		[&](TComponent& Sender, bool&)
		{
			CHECK(&Sender == &Peer);
			++PeerCalls;
		});
	auto& Driver = Root->Create<TApplicationEvents>();
	TForm* Running = Root.get();
	unsigned Idles = 0;
	Driver.GetOnIdle().BindRuntime(Driver,
		[&](TComponent&, bool&)
		{
			++Idles;
			CHECK(!IsWindowVisible(Running->GetHandle()) && Running->Visible);
			PostQuitMessage(17);
		});
	Root->Visible = true;
	Other->Visible = true;
	const auto Initial = Show.Requests;
	Root->RefuseCreation = true;
	CHECK(Throws<std::runtime_error>(
			  [&]
			  {
				  (void)App.Run(*Root);
			  }) &&
		!Root->HandleAllocated());
	CHECK(Show.Requests == Initial && Idles == 0 && !App.GetLastException());
	Root->RefuseCreation = false;
	CHECK(App.Run(*Root) == 17 && Show.Requests == Initial && Idles == 1 && LocalCalls == 1 && PeerCalls == 1);
	Running = Other.get();
	CHECK(App.Run(*Other) == 17 && Show.Requests == Initial + 1 && LocalCalls == 2 && PeerCalls == 2);
	Running = Root.get();
	Root->Realize();
	const auto Realized = Show.Requests;
	CHECK(Realized == Initial + 2 && Root->HandleAllocated());
	CHECK(App.Run(*Root) == 17 && Show.Requests == Realized && LocalCalls == 3 && PeerCalls == 3);
	Local.ShowMainForm = true;
	CHECK(App.Run(*Root) == 17 && Show.Requests == Realized + 1 && LocalCalls == 4 && PeerCalls == 4);
	Local.ShowMainForm = false;
	CHECK(App.Run(*Root) == 17 && Show.Requests == Realized + 1 && LocalCalls == 5 && PeerCalls == 5);
	auto Detached = Root->Extract(Local);
	CHECK(App.Run(*Root) == 17 && Show.Requests == Realized + 2 && LocalCalls == 5 && PeerCalls == 6);
	Detached.reset();
	CHECK(!App.GetLastException());
}

void ApplicationPropertiesOwnership()
{
	TUiContext Ui;
	auto Root = MakeComponent<TApplicationStartupForm>(TConstructionContext(Ui));
	auto& Settings = Root->Create<TApplicationProperties>();
	auto& Panel = Root->Create<TPanel>();
	auto Other = MakeComponent<TForm>(TConstructionContext(Ui));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Panel.Create<TApplicationProperties>();
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Root->Create<TApplicationProperties>();
		}));
	auto Pending = MakeComponent<TApplicationProperties>(TConstructionContext(Ui));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Root->Adopt(std::move(Pending));
		}));
	CHECK(Pending && !Pending->GetOwner() && Root->GetComponentCount() == 2 && Panel.GetComponentCount() == 0);
	auto& Adopted = Other->Adopt(std::move(Pending));
	CHECK(Adopted.GetOwner() == Other.get() && Other->GetComponentCount() == 1);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Root->MoveOwnedComponent(Adopted, 0);
		}));
	CHECK(Adopted.GetOwner() == Other.get() && Settings.GetOwner() == Root.get());
	Root->MoveOwnedComponent(Settings, 1);
	CHECK(&Root->GetComponent(1) == &Settings);
}

void ApplicationPropertiesDocument()
{
	const auto Components = GetBuiltinFormComponents();
	const auto& Catalog = Components->GetCatalog();
	TFormDocument Document;
	auto& Data = Document.GetData();
	TFormNode Root, Settings;
	Root.Id = "00000000000000000000000000000001";
	Root.Class = "TForm";
	Root.Name = "OptionsForm";
	Root.HasParent = true;
	Settings.Id = "00000000000000000000000000000002";
	Settings.Class = "TApplicationProperties";
	Settings.Name = "Options";
	Root.Components.push_back(Settings.Id);
	Data.Root = Root.Id;
	Data.ZOrder.emplace_back(Root.Id);
	Data.Nodes = { Root, Settings };
	const auto Normal = ReadForm(WriteForm(Document, Catalog), Catalog);
	const auto& Type = TApplicationProperties::StaticClass();
	CHECK(Type.GetBase() == &TApplicationEvents::StaticClass() && Type.GetDeclaredEvents().empty());
	CHECK(std::get<bool>(*Type.FindDefault("ShowMainForm")) && WriteForm(Normal, Catalog) == WriteForm(Document, Catalog));
	const auto OwnershipRefused = [&](const TFormDocument& Invalid, std::string_view Id)
	{
		try
		{
			(void)NormalizeForm(Invalid, Catalog);
		}
		catch (const TFormError& Error)
		{
			const auto& Reason = Error.GetDiagnostic();
			return Reason.Code == TFormErrorCode::InvalidOwnership && Reason.ComponentId == Id;
		}
		return false;
	};
	auto Duplicate = Document;
	auto Copy = Settings;
	Copy.Id = "00000000000000000000000000000003";
	Copy.Name = "Second";
	Duplicate.GetData().Nodes[0].Components.push_back(Copy.Id);
	Duplicate.GetData().Nodes.push_back(Copy);
	CHECK(OwnershipRefused(Duplicate, Root.Id));
	auto WrongParent = Document;
	auto& Wrong = WrongParent.GetData();
	Copy.Class = "TApplicationEvents";
	Copy.Components = { Settings.Id };
	Wrong.Nodes[0].Components = { Copy.Id };
	Wrong.Nodes.push_back(Copy);
	CHECK(OwnershipRefused(WrongParent, Settings.Id));
	CHECK(!std::get<bool>(*Type.FindDefault("StopOnException")));
	Data.Nodes[1].Properties.emplace_back("StopOnException", true);
	Data.Nodes[1].Properties.emplace_back("ShowMainForm", false);
	Data.Nodes[1].Properties.emplace_back("Title", std::string("Reader"));
	Data.Nodes[1].Properties.emplace_back("HintShortCuts", false);
	Data.Nodes[1].Events.emplace_back("OnIdle", "ApplicationIdle");
	const TTypedFormRuntimeAdapter<TIdleTestForm> Adapter(+[](TIdleTestForm&, THandlerTable<TIdleTestForm>& Table)
		{
			Table.Register<&TIdleTestForm::Idle>("ApplicationIdle");
		});
	TUiContext Ui;
	TApplication App(Ui);
	TFormLoadOptions Options;
	Options.Components = Components;
	Options.RuntimeAdapter = &Adapter;
	auto Loaded = LoadForm(Ui, Document, Options);
	auto& Form = static_cast<TIdleTestForm&>(Loaded.GetRoot());
	const auto& LoadedSettings = *Loaded.GetReference<TApplicationProperties>(Settings.Id).Get();
	CHECK(LoadedSettings.StopOnException && !LoadedSettings.ShowMainForm && LoadedSettings.GetOwner() == &Form);
	CHECK(LoadedSettings.Title == L"Reader" && !LoadedSettings.HintShortCuts && App.HintShortCuts && !App.Title.empty());
	CHECK(CaptureForm(Loaded).GetDocument() == Loaded.GetSource());
	TApplicationShowReceipt Show;
	CHECK(App.Run(Form) == 0 && Form.Calls == 2 && !Show.Requests && !App.GetLastException());
	CHECK(App.Title == L"Reader" && !App.HintShortCuts);
}
