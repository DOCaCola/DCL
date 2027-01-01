void AccessibilityToolbarQueryPurity()
{
	struct TToolbarQueryTag
	{
	};

	TNativeFixtureLease<TToolbarQueryTag> F;
	auto& Form = *F.Host();
	auto& Actions = Form.Create<TActionList>();
	Form.SetActionList(TComponentRef<TActionList>(Actions));
	auto& Action = Actions.Add();
	Action.Caption = L"&Bound";
	unsigned Executions = 0, Updates = 0, Predicates = 0;
	Action.GetOnExecute().BindRuntime(Form,
		[&](TComponent&)
		{
			++Executions;
		});
	Action.GetOnUpdate().BindRuntime(Form,
		[&](TComponent&)
		{
			++Updates;
		});
	auto& Bar = Form.Create<TToolBar>();
	Bar.Parent = &Form;
	auto& Item = Bar.AddItem(TToolBarButtonStyle::Push);
	Item.SetAction(TComponentRef<TAction>(Action));
	Bar.SetActionAvailability(
		[&](const TAction& A)
		{
			CHECK(&A == &Action);
			++Predicates;
			return true;
		});
	CHECK(!Predicates && !Updates && !Executions);
	RealizeHost(Form, TDesktopPolicy::Hidden);
	const auto Before = Predicates, BeforeUpdates = Updates;
	{
		TToolbarAccessibleBoundary Boundary("bound-pure-queries");
		auto Raw = NativeAccessibleRaw(Bar), Child = ToolbarChild(*Raw.Get(), 0);
		for (unsigned I = 0; I < 4; ++I)
		{
			ToolbarText(*Child.Get(), UIA_NamePropertyId, L"Bound");
			ToolbarText(*Child.Get(), UIA_AccessKeyPropertyId, L"");
		}
		auto Pattern = NativeAccessiblePattern<IInvokeProvider>(*Child.Get(), UIA_InvokePatternId);
		CHECK(Pattern);
		TAccessibilityDiagnosticClient Client(Bar.GetHandle());
		Client.DiscoverIdentity(Bar.GetHandle());
		CHECK(Client.Code == S_OK);
	}
	CHECK(Predicates == Before && Updates == BeforeUpdates && !Executions && !Detail::TNativeAccessibilityTestAccess::PendingCommands(Bar));
	CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
	std::printf(
		"ACCESSIBILITY_TOOLBAR_QUERY_PURITY predicates_before=%u predicates_after=%u updates_before=%u updates_after=%u no_execution=1 queue_empty=1\n",
		Before, Predicates, BeforeUpdates, Updates);
}
