struct TActionOwnerOrderTrace
{
	std::vector<unsigned>& Order;
	unsigned Id;
	bool Toolbar;

	static LRESULT CALLBACK Hook(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR Data)
	{
		auto& Trace = *reinterpret_cast<TActionOwnerOrderTrace*>(Data);
		if (Message == static_cast<UINT>(Trace.Toolbar ? TB_ADDBUTTONSW : WM_SETTEXT))
			Trace.Order.push_back(Trace.Id);
		return DefSubclassProc(Window, Message, W, L);
	}
};

void ActionOwnerRegistrationOrder()
{
	struct TActionOwnerOrderTag
	{
	};

	TNativeFixtureLease<TActionOwnerOrderTag> F;
	auto Form = MakeComponent<TForm>(TConstructionContext(F.Ui()));
	Form->Visible = false;
	auto& Actions = Form->Create<TActionList>();
	Form->SetActionList(TComponentRef<TActionList>(Actions));
	auto& Action = Actions.Add();
	Action.Caption = L"Initial";
	auto& Other = Actions.Add();
	Other.Caption = L"Other";
	auto& Button = Form->Create<TButton>();
	Button.Parent = Form.get();
	auto& A = Form->Create<TToolBar>();
	A.Parent = Form.get();
	A.SetShowCaptions(true);
	auto& A1 = A.AddItem(TToolBarButtonStyle::Push);
	auto& A2 = A.AddItem(TToolBarButtonStyle::Push);
	auto& B = Form->Create<TToolBar>();
	B.Parent = Form.get();
	B.SetShowCaptions(true);
	auto& B1 = B.AddItem(TToolBarButtonStyle::Push);
	B1.SetAction(TComponentRef<TAction>(Action));
	A2.SetAction(TComponentRef<TAction>(Action));
	A1.SetAction(TComponentRef<TAction>(Action));
	Button.SetAction(TComponentRef<TAction>(Action));
	unsigned Calls = 0;
	Action.GetOnExecute().BindRuntime(*Form,
		[&](TComponent&)
		{
			++Calls;
		});
	RealizeHost(*Form, TDesktopPolicy::Hidden);
	std::vector<unsigned> Order;
	Order.reserve(64);
	TActionOwnerOrderTrace TA{ Order, 1, true }, TB{ Order, 2, true }, TC{ Order, 3, false };
	CHECK(SetWindowSubclass(A.GetHandle(), TActionOwnerOrderTrace::Hook, 719, reinterpret_cast<DWORD_PTR>(&TA)));
	CHECK(SetWindowSubclass(B.GetHandle(), TActionOwnerOrderTrace::Hook, 719, reinterpret_cast<DWORD_PTR>(&TB)));
	CHECK(SetWindowSubclass(Button.GetHandle(), TActionOwnerOrderTrace::Hook, 719, reinterpret_cast<DWORD_PTR>(&TC)));
	Action.Caption = L"First update";
	CHECK((Order == std::vector<unsigned>{ 1, 2, 3 }));
	B1.SetAction(TComponentRef<TAction>(Other));
	Order.clear();
	Action.Caption = L"After rebind";
	CHECK((Order == std::vector<unsigned>{ 1, 3 }));
	A1.SetAction({});
	A2.SetAction({});
	Order.clear();
	Action.Caption = L"After detach";
	CHECK((Order == std::vector<unsigned>{ 3 }) && Calls == 0);
	CHECK(RemoveWindowSubclass(A.GetHandle(), TActionOwnerOrderTrace::Hook, 719));
	CHECK(RemoveWindowSubclass(B.GetHandle(), TActionOwnerOrderTrace::Hook, 719));
	CHECK(RemoveWindowSubclass(Button.GetHandle(), TActionOwnerOrderTrace::Hook, 719));
	std::printf("ACTION_OWNER_ORDER late_binding=1 compound_before_single=1 registration_order=1 deduplicated=1 rebound=1 detached=1 callbacks=0\n");
	Form.reset();
}
