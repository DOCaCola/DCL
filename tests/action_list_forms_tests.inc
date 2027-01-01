class TActionBehavior final : public TForm
{
public:
	explicit TActionBehavior(TConstructionKey Key)
		: TForm(Key)
	{
	}

	unsigned Executes = 0, Updates = 0;
	TComponentRef<TAction> Action;

	void Execute(TComponent& Sender)
	{
		CHECK(&Sender == Action.Get());
		++Executes;
	}

	void Update(TComponent& Sender)
	{
		CHECK(&Sender == Action.Get());
		++Updates;
	}
};

void ActionLoading()
{
	TUiContext Context;
	TApplication App(Context);
	const TTypedFormRuntimeAdapter<TActionBehavior> Adapter(
		+[](TActionBehavior& F, THandlerTable<TActionBehavior>& Table)
		{
			CHECK(F.IsLoading() && !F.HandleAllocated());
			Table.Register<&TActionBehavior::Execute>("Run");
			Table.Register<&TActionBehavior::Update>("Update");
		},
		+[](TActionBehavior& F, const TFormLookup& Lookup)
		{
			F.Action = Lookup.GetReference<TAction>(ActionFixture::First);
			CHECK(F.GetActionList().Get() == Lookup.GetReference<TActionList>(ActionFixture::List).Get());
			CHECK(!F.Action.Get()->Execute() && F.Executes == 0 && F.Updates == 0 && !F.GetActionList().Get()->GetAcceleratorHandle());
		});
	TFormLoadOptions Options;
	Options.Components = Dcl::GetBuiltinFormComponents();
	Options.RuntimeAdapter = &Adapter;
	const auto Counts = Detail::TCommandTestAccess::Counts();
	auto Source = ActionFixture::Document(true);
	Source.GetData().Nodes[0].Properties.emplace_back("Visible", false);
	auto Loaded = LoadForm(Context, Source, Options);
	auto& Root = dynamic_cast<TActionBehavior&>(Loaded.GetRoot());
	auto List = Loaded.GetReference<TActionList>(ActionFixture::List);
	auto First = Loaded.GetReference<TAction>(ActionFixture::First);
	auto Second = Loaded.GetReference<TAction>(ActionFixture::Second);
	CHECK(Root.Executes == 0 && Root.Updates == 0 && Root.GetActionList().Get() == List.Get() && List.Get()->GetForm().Get() == &Root &&
		First.Get()->GetOwner() == List.Get() && List.Get()->GetActionCount() == 2 && &List.Get()->GetAction(0) == First.Get() &&
		&List.Get()->GetAction(1) == Second.Get());
	CHECK(First.Get()->GetActionId() == 0x1000 && Second.Get()->GetActionId() == 0x1001 && !Root.HandleAllocated() &&
		!List.Get()->GetAcceleratorHandle() && Detail::TCommandTestAccess::Counts().TablesCreated == Counts.TablesCreated);
	const auto Captured = CaptureForm(Loaded);
	CHECK(Captured.GetDocument() == Loaded.GetSource());
	CHECK(Root.GetActionList().Get()->Execute(First.Get()->GetActionId()) && Root.Executes == 1 && Root.Updates == 1);
	Detail::TCommandTestAccess::Fail(Detail::TCommandFault::AcceleratorCreate);
	std::exception_ptr FirstFailure;
	try
	{
		Root.Realize();
		CHECK(false);
	}
	catch (const std::system_error& E)
	{
		FirstFailure = std::current_exception();
		CHECK(E.code().value() == ERROR_NOT_ENOUGH_MEMORY);
	}
	CHECK(FirstFailure != nullptr);
	CHECK(!Root.HandleAllocated() && Root.GetActionList().Get() == List.Get() && !List.Get()->GetAcceleratorHandle());
	Root.Realize();
	CHECK(Root.HandleAllocated() && List.Get()->GetAcceleratorHandle());
	try
	{
		std::rethrow_exception(FirstFailure);
	}
	catch (const std::system_error& E)
	{
		CHECK(E.code().value() == ERROR_NOT_ENOUGH_MEMORY &&
			std::string_view(E.what()).find("Injected command projection failure") != std::string_view::npos);
	}
	const auto Identity = First.Get()->GetActionId();
	Root.RecreateHandle();
	CHECK(First.Get()->GetActionId() == Identity && Root.GetActionList().Get() == List.Get() && List.Get()->GetAcceleratorHandle());
	Options.Mode = TConstructionMode::Design();
	auto Design = LoadForm(Context, Source, Options);
	auto DesignList = Design.GetReference<TActionList>(ActionFixture::List);
	auto DesignAction = Design.GetReference<TAction>(ActionFixture::First);
	CHECK(Design.GetRoot().GetActionList().Get() == DesignList.Get() && DesignList.Get()->GetForm().Get() == &Design.GetRoot() &&
		DesignAction.Get()->GetActionId() == 0 && DesignAction.Get()->GetOnExecute().GetBindingKind() == TEventBindingKind::Empty &&
		DesignAction.Get()->GetOnUpdate().GetBindingKind() == TEventBindingKind::Empty);
	try
	{
		(void)CaptureForm(Design);
		CHECK(false);
	}
	catch (const TFormCaptureError& E)
	{
		CHECK(E.GetDiagnostic().Code == TFormCaptureCode::InvalidState);
	}
	const auto Property = TForm::StaticClass().FindProperty("ActionList")->Get(Design.GetRoot());
	CHECK(std::get<TComponentRef<TComponent>>(Property).Get() == DesignList.Get());
	Design.GetRoot().SetActionList({});
	CHECK(!Design.GetRoot().GetActionList() && !DesignList.Get()->GetForm());
	Design.GetRoot().SetActionList(DesignList);
	CHECK(!DesignAction.Get()->Execute());
	Loaded = {};
	Design = {};
	CHECK(!List && !First && !Second && !DesignList && !DesignAction);
	const auto Final = Detail::TCommandTestAccess::Counts();
	CHECK(Final.TablesCreated - Counts.TablesCreated == Final.TablesDestroyed - Counts.TablesDestroyed && !App.GetLastException());
}
