#include "accessibility_toolbar_command_operands.inc"

class TToolbarAccessibleActions final : public TActionList
{
public:
	explicit TToolbarAccessibleActions(TConstructionKey Key)
		: TActionList(Key)
	{
	}

	unsigned Attempts = 0;
	std::function<bool()> Before;

protected:
	bool BeforeExecute(TActionId) override
	{
		++Attempts;
		return Before ? Before() : true;
	}
};

void AccessibilityToolbarCommands()
{
	using Microsoft::WRL::ComPtr;
	using A = Detail::TNativeAccessibilityTestAccess;

	struct TToolbarCommandsTag
	{
	};

	TNativeFixtureLease<TToolbarCommandsTag> F;
	auto& Form = *F.Host();
	auto& Bar = Form.Create<TToolBar>();
	Bar.Parent = &Form;
	Bar.SetShowCaptions(true);
	auto& Push = Bar.AddItem(TToolBarButtonStyle::Push);
	Push.SetLocalCaption(L"Push");
	auto& Check = Bar.AddItem(TToolBarButtonStyle::Check);
	Check.SetLocalCaption(L"Check");
	auto& RadioA = Bar.AddItem(TToolBarButtonStyle::CheckGroup);
	RadioA.SetLocalCaption(L"A");
	auto& RadioB = Bar.AddItem(TToolBarButtonStyle::CheckGroup);
	RadioB.SetLocalCaption(L"B");
	auto& Bound = Bar.AddItem(TToolBarButtonStyle::Check);
	Bound.SetLocalCaption(L"Dormant");
	auto& Actions = Form.Create<TToolbarAccessibleActions>();
	Form.SetActionList(TComponentRef<TActionList>(Actions));
	auto& Action = Actions.Add();
	Action.Caption = L"Bound";
	Action.SetShortcut(TShortcut{ 'K', true });
	Bound.SetAction(TComponentRef<TAction>(Action));
	unsigned PushCalls = 0, CheckCalls = 0, RadioCalls = 0, BoundCalls = 0;
	bool Change = false;
	Push.GetOnClick().BindRuntime(Form,
		[&](TComponent&)
		{
			++PushCalls;
			CHECK(A::ComDepth() == 0);
		});
	Check.GetOnClick().BindRuntime(Form,
		[&](TComponent&)
		{
			++CheckCalls;
			CHECK(A::ComDepth() == 0);
			if (Change)
				Check.SetLocalChecked(!Check.GetChecked());
		});
	RadioA.GetOnClick().BindRuntime(Form,
		[&](TComponent&)
		{
			++RadioCalls;
			CHECK(A::ComDepth() == 0);
			if (Change)
			{
				RadioB.SetLocalChecked(false);
				RadioA.SetLocalChecked(true);
			}
		});
	RadioB.GetOnClick().BindRuntime(Form,
		[&](TComponent&)
		{
			++RadioCalls;
			CHECK(A::ComDepth() == 0);
			if (Change)
			{
				RadioA.SetLocalChecked(false);
				RadioB.SetLocalChecked(true);
			}
		});
	Action.GetOnExecute().BindRuntime(Form,
		[&](TComponent&)
		{
			++BoundCalls;
			CHECK(A::ComDepth() == 0);
			Action.SetChecked(!Action.GetChecked());
		});
	RealizeHost(Form, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(Bar);
	auto P = ToolbarChild(*Raw.Get(), 0), C = ToolbarChild(*Raw.Get(), 1), G = ToolbarChild(*Raw.Get(), 2), B = ToolbarChild(*Raw.Get(), 3);
	auto RA = ToolbarChild(*G.Get(), 0), RB = ToolbarChild(*G.Get(), 1);
	auto Invoke = NativeAccessiblePattern<IInvokeProvider>(*P.Get(), UIA_InvokePatternId);
	auto Toggle = NativeAccessiblePattern<IToggleProvider>(*C.Get(), UIA_TogglePatternId);
	auto BoundToggle = NativeAccessiblePattern<IToggleProvider>(*B.Get(), UIA_TogglePatternId);
	auto SelectA = NativeAccessiblePattern<ISelectionItemProvider>(*RA.Get(), UIA_SelectionItemPatternId);
	auto SelectB = NativeAccessiblePattern<ISelectionItemProvider>(*RB.Get(), UIA_SelectionItemPatternId);
	ToggleState State = ToggleState_Indeterminate;
	CHECK(Toggle->get_ToggleState(nullptr) == E_INVALIDARG && Toggle->get_ToggleState(&State) == S_OK && State == ToggleState_Off);
	CHECK(Invoke->Invoke() == S_OK && !PushCalls);
	DrainAccessibleSourceCommands();
	CHECK(PushCalls == 1);
	CHECK(Toggle->Toggle() == S_OK && !CheckCalls && !Check.GetChecked());
	DrainAccessibleSourceCommands();
	CHECK(CheckCalls == 1 && !Check.GetChecked());
	Change = true;
	CHECK(Toggle->Toggle() == S_OK && CheckCalls == 1 && !Check.GetChecked());
	DrainAccessibleSourceCommands();
	CHECK(CheckCalls == 2 && Check.GetChecked() && Toggle->get_ToggleState(&State) == S_OK && State == ToggleState_On);
	CHECK(Toggle->Toggle() == S_OK);
	Check.SetLocalEnabled(false);
	Check.SetLocalEnabled(true);
	DrainAccessibleSourceCommands();
	CHECK(CheckCalls == 2);
	Check.SetLocalEnabled(false);
	CHECK(Toggle->Toggle() == UIA_E_ELEMENTNOTENABLED);
	Check.SetLocalEnabled(true);
	Change = false;
	CHECK(SelectA->Select() == S_OK && !RadioCalls);
	DrainAccessibleSourceCommands();
	CHECK(RadioCalls == 1 && !RadioA.GetChecked());
	Change = true;
	CHECK(SelectA->AddToSelection() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(RadioCalls == 2 && RadioA.GetChecked());
	CHECK(SelectA->Select() == S_OK && SelectA->AddToSelection() == S_OK && !A::PendingCommands(Bar));
	CHECK(ToolbarCommandCode("remove-selected", SelectA->RemoveFromSelection(), UIA_E_INVALIDOPERATION));
	CHECK(ToolbarCommandCode("remove-unselected", SelectB->RemoveFromSelection(), UIA_E_INVALIDOPERATION));
	CHECK(SelectB->AddToSelection() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(RadioCalls == 3 && RadioB.GetChecked() && !RadioA.GetChecked());
	ToolbarText(*B.Get(), UIA_AcceleratorKeyPropertyId, L"Ctrl+K");
	const auto BoundBefore = Detail::TToolbarAccessibilityAccess::Capture(Bar);
	Microsoft::WRL::ComPtr<IRawElementProviderFragment> InitialBoundFragment;
	CHECK(B.As(&InitialBoundFragment) == S_OK);
	const auto BoundRuntime = AccessibleItemRuntime(*InitialBoundFragment.Get());
	TAccessiblePublicationTrace BoundTrace(
		Bar.GetHandle(), nullptr,
		+[](const A::TObservation& O) noexcept
		{
			const std::string_view E = O.Event;
			return E == "source-read" || E == "provider-created" || E == "retire" || E == "disconnect-begin" || E == "disconnect-end";
		});
	CHECK(ToolbarCommandCode("bound-first", BoundToggle->Toggle(), S_OK) && !BoundCalls && !Actions.Attempts);
	DrainAccessibleSourceCommands();
	CHECK(BoundCalls == 1 && Actions.Attempts == 1 && Action.GetChecked());
	ToolbarBoundCommandOperands(Bar, Bound, Action, *B.Get(), *BoundToggle.Get(), BoundBefore, Actions.Attempts, BoundCalls);
	for (const auto& O : BoundTrace.Entries())
		std::printf("ACCESSIBILITY_TOOLBAR_BOUND_TRACE event=%s hwnd=%p presentation=%llu part=%llu owner=%llu hr=%08lx\n", O.Event, O.Window,
			static_cast<unsigned long long>(O.Presentation), static_cast<unsigned long long>(O.Part),
			static_cast<unsigned long long>(O.OwnerIdentity), static_cast<unsigned long>(O.Code));
	CHECK(!Detail::TCommandTestAccess::ObservePending(Form).Pending);
	const auto BoundId = BoundBefore.Members->Items[4].Identity;
	Microsoft::WRL::ComPtr<IRawElementProviderFragment> BoundFragment;
	CHECK(B.As(&BoundFragment) == S_OK);
	const auto BoundAfter = Detail::TToolbarAccessibilityAccess::Capture(Bar);
	CHECK(!Detail::TCommandTestAccess::ObservePending(Form).Pending && Detail::TToolbarAccessibilityAccess::Current(BoundAfter));
	CHECK(BoundAfter.Window == BoundBefore.Window && BoundAfter.Native == BoundBefore.Native && BoundAfter.Members->Items[4].Identity == BoundId);
	CHECK(AccessibleItemRuntime(*BoundFragment.Get()) == BoundRuntime);
	CHECK(BoundToggle->get_ToggleState(&State) == S_OK && State == ToggleState_On);
	ToolbarText(*B.Get(), UIA_NamePropertyId, L"Bound");
	std::puts(
		"ACCESSIBILITY_TOOLBAR_BOUND_INSTALLED pending_before=0 pending_after=0 held_runtime_same=1 native_token_same=1 checked_on=1 forced_update=0 synchronous=1");
	Actions.Before = []
	{
		return false;
	};
	CHECK(ToolbarCommandCode("bound-veto", BoundToggle->Toggle(), S_OK));
	DrainAccessibleSourceCommands();
	CHECK(BoundCalls == 1 && Actions.Attempts == 2);
	Actions.Before = {};
	Action.AutoCheck = true;
	Action.GetOnExecute().BindRuntime(Form,
		[&](TComponent&)
		{
			++BoundCalls;
			CHECK(!Action.Checked && A::ComDepth() == 0);
		});
	CHECK(BoundToggle->Toggle() == S_OK);
	DrainAccessibleSourceCommands();
	CHECK(BoundCalls == 2 && Actions.Attempts == 3 && !Bound.GetChecked());
	CHECK(BoundToggle->get_ToggleState(&State) == S_OK && State == ToggleState_Off);
	CHECK(ToolbarCommandCode("bound-rebind", BoundToggle->Toggle(), S_OK));
	Bound.SetAction({});
	DrainAccessibleSourceCommands();
	CHECK(BoundCalls == 2 && Actions.Attempts == 3);
	CHECK(Toggle->Toggle() == S_OK);
	Check.SetStyle(TToolBarButtonStyle::Push);
	DrainAccessibleSourceCommands();
	CHECK(CheckCalls == 2);
	CHECK(Toggle->Toggle() == UIA_E_ELEMENTNOTAVAILABLE && Toggle->get_ToggleState(&State) == UIA_E_ELEMENTNOTAVAILABLE);
	ComPtr<IToggleProvider> Absent;
	CHECK(P.As(&Absent) == S_OK && Absent);
	CHECK(Absent->Toggle() == UIA_E_NOTSUPPORTED && Absent->get_ToggleState(&State) == UIA_E_NOTSUPPORTED);
	Bar.ReleaseHandle();
	CHECK(BoundToggle->Toggle() == UIA_E_ELEMENTNOTAVAILABLE);
	CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
	std::puts(
		"ACCESSIBILITY_TOOLBAR_COMMANDS after_com=1 ordinary_request=1 checked_callback_owned=1 noop=1 group_add_select=1 remove_refused=1 stale_canceled=1 bound_veto=1");
}
