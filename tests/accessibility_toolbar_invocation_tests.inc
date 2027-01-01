void AccessibilityToolbarFreshInvocation()
{
	using A = Detail::TNativeAccessibilityTestAccess;

	struct TToolbarFreshInvokeTag
	{
	};

	TNativeFixtureLease<TToolbarFreshInvokeTag> F;
	auto& Form = *F.Host();
	auto& Listener = Form.Create<TPanel>();
	Listener.Parent = &Form;
	auto& Actions = Form.Create<TToolbarAccessibleActions>();
	Form.SetActionList(TComponentRef<TActionList>(Actions));
	auto& Action = Actions.Add();
	Action.Caption = L"Fresh command";
	auto& Bar = Form.Create<TToolBar>();
	Bar.Parent = &Form;
	auto& Item = Bar.AddItem(TToolBarButtonStyle::Push);
	Item.SetAction(TComponentRef<TAction>(Action));
	unsigned Calls = 0;
	bool Mutate = true;
	Action.GetOnExecute().BindRuntime(Form,
		[&](TComponent&)
		{
			++Calls;
			CHECK(!A::ComDepth());
			if (Mutate)
				Action.SetChecked(!Action.GetChecked());
		});
	const auto Domains = [&](const char* Boundary)
	{
		const auto BarCount = A::DomainCount(Bar), ItemCount = A::DomainCount(Item);
		std::printf("ACCESSIBILITY_TOOLBAR_INVOKE_DOMAINS boundary=%s bar=%zu item=%zu%c", Boundary, BarCount, ItemCount, 10);
		return std::pair{ BarCount, ItemCount };
	};
	Domains("before-realization");
	RealizeHost(Form, TDesktopPolicy::Hidden);
	Domains("after-realization");
	const auto Click = [&]
	{
		NativeSendMessage(Form.GetHandle(), WM_COMMAND, MAKEWPARAM(Item.GetNativeCommandId(), 0), reinterpret_cast<LPARAM>(Bar.GetHandle()));
	};
	{
		TAccessibilityEventClient Client(Listener.GetHandle());
		CHECK(Client.Code == S_OK && UiaClientsAreListening());
		Domains("after-listener-registration");
		TAccessiblePublicationTrace BoundTrace(Bar.GetHandle(), nullptr, TAccessiblePublicationTrace::Automation);
		const auto Invocations = [&]
		{
			unsigned Count = 0;
			for (const auto& O : BoundTrace.Entries())
				if (std::string_view(O.Event) == "automation-raised" && O.Result == UIA_Invoke_InvokedEventId)
				{
					++Count;
					CHECK(O.Code == S_OK);
				}
			return Count;
		};
		const auto BeforeFirst = Domains("before-first-click");
		const auto FirstInvocations = Invocations();
		Click();
		const auto AfterFirst = Domains("after-first-click");
		CHECK(AfterFirst == BeforeFirst && Invocations() - FirstInvocations == (BeforeFirst.second ? 1u : 0u));
		CHECK(Calls == 1 && Actions.Attempts == 1 && Action.GetChecked());
		CHECK(!Detail::TCommandTestAccess::ObservePending(Form).Pending &&
			Detail::TToolbarAccessibilityAccess::Current(Detail::TToolbarAccessibilityAccess::Capture(Bar)));
		const auto BeforeSecond = Domains("before-second-click");
		const auto SecondInvocations = Invocations();
		Click();
		const auto AfterSecond = Domains("after-second-click");
		CHECK(AfterSecond == BeforeSecond && Invocations() - SecondInvocations == (BeforeSecond.second ? 1u : 0u));
		CHECK(Calls == 2 && Actions.Attempts == 2 && !Action.GetChecked());
		Domains("before-post-click-check");
		CHECK(AfterSecond == BeforeSecond);
		Domains("after-post-click-check");
		CHECK(!Detail::TCommandTestAccess::ObservePending(Form).Pending);
		Domains("before-final-domain-check");
		CHECK(Domains("after-final-domain-check") == AfterSecond);
		Client.Close();
	}
	unsigned LocalCalls = 0;
	Item.SetAction({});
	Item.SetLocalCaption(L"Local observable");
	Item.GetOnClick().BindRuntime(Form,
		[&](TComponent&)
		{
			++LocalCalls;
			CHECK(!A::ComDepth());
		});
	CHECK(Detail::TToolbarAccessibilityAccess::Current(Detail::TToolbarAccessibilityAccess::Capture(Bar)));
	auto Raw = NativeAccessibleRaw(Bar), Member = ToolbarChild(*Raw.Get(), 0);
	CHECK(Member);
	const std::array<EVENTID, 1> Events{ UIA_Invoke_InvokedEventId };
	TAccessibilityEventClient Client(Bar.GetHandle(), false, nullptr, Events);
	CHECK(Client.Code == S_OK);
	const auto Runtime = Client.FirstChildRuntime();
	CHECK(Client.Code == S_OK && !Runtime.empty());
	TAccessiblePublicationTrace Trace(Bar.GetHandle(), nullptr, TAccessiblePublicationTrace::Automation);
	Click();
	CHECK(LocalCalls == 1 && Calls == 2 && Actions.Attempts == 2);
	CHECK(Detail::TToolbarAccessibilityAccess::Current(Detail::TToolbarAccessibilityAccess::Capture(Bar)));
	unsigned Invoked = 0;
	for (const auto& O : Trace.Entries())
		if (std::string_view(O.Event) == "automation-raised" && O.Result == UIA_Invoke_InvokedEventId)
		{
			++Invoked;
			CHECK(O.Code == S_OK);
		}
	CHECK(Invoked == 1);
	const std::vector<TAccessibleClientExpectedEvent> Expected{ { UIA_Invoke_InvokedEventId, Runtime } };
	Client.Wait(
		[&](const auto& E)
		{
			return AccessibleClientSequenceMatches(E, UIA_Invoke_InvokedEventId, Expected);
		});
	Client.Close();
	CHECK(AccessibleClientSequenceMatches(Client.Events(), UIA_Invoke_InvokedEventId, Expected, true));
	CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
	std::puts(
		"ACCESSIBILITY_TOOLBAR_FRESH_INVOCATION listening=1 no_forced_domain=1 synchronous_command_delivered=1 observable_invoked=1 local_callbacks=1 bound_callbacks=2 attempts=2");
}

int AccessibilityToolbarPopupReentry()
{
	struct TToolbarPopupReentryTag
	{
	};

	TNativeFixtureLease<TToolbarPopupReentryTag> F;
	auto& Form = *F.Host();
	auto& Bar = Form.Create<TToolBar>();
	Bar.Parent = &Form;
	auto& Button = Bar.AddItem(TToolBarButtonStyle::Push);
	Button.SetLocalCaption(L"Commands");
	auto& Popup = Form.Create<TContextMenu>();
	auto& Command = Popup.AddItem(TMenuItemKind::Command);
	Command.Caption = L"Select";
	unsigned Clicks = 0, Openings = 0, Selections = 0;
	const TPixelPoint Anchor{ 80, 80 };
	Command.GetOnClick().BindRuntime(Form,
		[&](TComponent&)
		{
			++Selections;
		});
	Popup.GetOnOpening().BindRuntime(Form,
		[&](TComponent&)
		{
			if (++Openings == 1)
				CHECK(!Popup.Popup(Form, Anchor));
		});
	Button.GetOnClick().BindRuntime(Form,
		[&](TComponent&)
		{
			const bool First = ++Clicks == 1;
			CHECK(Popup.Popup(Form, Anchor) == First);
		});
	RealizeHost(Form, TDesktopPolicy::Visible);
	auto Root = NativeAccessibleRaw(Bar), Item = ToolbarChild(*Root.Get(), 0);
	auto Invoke = NativeAccessiblePattern<IInvokeProvider>(*Item.Get(), UIA_InvokePatternId);
	TNativeMenuInput Input(Form.GetHandle(),
		[&]() -> TContextMenu&
		{
			return Popup;
		});
	Input.Choose = Command.GetCaption();
	Input.Inspect = [&](HMENU Handle)
	{
		CHECK(Clicks == 1 && Form.GetNativePopupActive());
		CHECK(Invoke->Invoke() == S_OK);
		DrainAccessibleSourceCommands();
		CHECK(Clicks == 2 && Handle == Popup.GetHandle() && IsWindowVisible(Input.PopupWindow));
	};
	CHECK(Invoke->Invoke() == S_OK);
	DrainAccessibleSourceCommands();
	Input.Check();
	CHECK(Clicks == 2 && Openings == 1 && Input.Opened == 1 && Selections == 1);
	CHECK(!Form.GetNativePopupActive() && !F.App().GetLastException());
	return 0;
}
