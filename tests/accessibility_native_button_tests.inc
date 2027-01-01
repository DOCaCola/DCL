struct TAccessibleButtonFixtureTag
{
};

struct TAccessibleButtonMessages
{
	struct TState
	{
		unsigned* Count;
		std::function<void()> Before;
	};

	static LRESULT CALLBACK Hook(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		if (Message == BM_CLICK)
		{
			CHECK(Detail::TNativeAccessibilityTestAccess::ComDepth() == 0);
			auto& State = *reinterpret_cast<TState*>(Data);
			++*State.Count;
			auto Before = std::move(State.Before);
			State.Before = {};
			if (Before)
				Before();
		}
		if (Message == WM_NCDESTROY)
			RemoveWindowSubclass(Window, Hook, Id);
		return DefSubclassProc(Window, Message, W, L);
	}
};

void AccessibilityNativeButton()
{
	using Microsoft::WRL::ComPtr;
	using A = Detail::TAccessibilityAccess;
	using Access = Detail::TNativeAccessibilityTestAccess;
	TNativeFixtureLease<TAccessibleButtonFixtureTag> Fixture;
	auto& Root = *Fixture.Host();
	auto& Panel = Root.Create<TPanel>();
	Panel.SetParent(&Root);
	const TFormComponentSet Components(
		TExactFormComponents{}, std::array{ MakeFormComponentRegistration<TButton>("Dcl::TButton", "dcl/windows.hpp") });
	CHECK(Components.GetBindings().size() == 1 && Components.GetRegistry().CanCreate("TButton"));
	CHECK(!Components.GetRegistry().CanCreate("TWinControl") && !Components.GetRegistry().CanCreate("TComponent"));
	auto& Button = dynamic_cast<TButton&>(Root.Adopt(Components.GetRegistry().Create("TButton", TConstructionContext(Fixture.Ui()))));
	CHECK(typeid(Button) == typeid(TButton) && &Button.StaticClass() == &TButton::StaticClass());
	CHECK(&Button.GetClassIdentity() == &TButton::StaticIdentity());
	Button.SetParent(&Panel);
	Button.SetCaption(L"&Real invoke");
	auto& Actions = Root.Create<TActionList>();
	Root.SetActionList(TComponentRef<TActionList>(Actions));
	auto& First = Actions.Add();
	First.Caption = L"&First action";
	auto& Second = Actions.Add();
	Second.Caption = L"&Second action";
	unsigned Clicks = 0, FirstCalls = 0, SecondCalls = 0, NativeClicks = 0;
	Button.GetOnClick().BindRuntime(Root,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &Button && Access::ComDepth() == 0);
			++Clicks;
		});
	First.GetOnExecute().BindRuntime(Root,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &First && Access::ComDepth() == 0);
			++FirstCalls;
		});
	Second.GetOnExecute().BindRuntime(Root,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &Second && Access::ComDepth() == 0);
			++SecondCalls;
		});
	RealizeHost(Root, TDesktopPolicy::Hidden);
	TAccessibleButtonMessages::TState Messages{ &NativeClicks, {} };
	CHECK(SetWindowSubclass(Button.GetHandle(), TAccessibleButtonMessages::Hook, 418, reinterpret_cast<DWORD_PTR>(&Messages)));
	const auto Pump = []
	{
		MSG M{};
		while (PeekMessageW(&M, nullptr, Detail::AccessibilityCommandMessage, Detail::AccessibilityCommandMessage, PM_REMOVE))
			DispatchMessageW(&M);
	};
	ComPtr<IAccessible> Msaa;
	CHECK(Detail::TNativeAccessibilityTestAccess::ClientObject(Button, IID_PPV_ARGS(&Msaa)) == S_OK && Msaa);
	if (!Msaa)
		return;
	ComPtr<IRawElementProviderSimple> Raw;
	CHECK(Access::Owned(Button, IID_PPV_ARGS(&Raw)) == S_OK && Raw);
	if (!Raw)
		return;
	ComPtr<IUnknown> Pattern;
	CHECK(Raw->GetPatternProvider(UIA_InvokePatternId, &Pattern) == S_OK && Pattern);
	if (!Pattern)
		return;
	ComPtr<IInvokeProvider> Invoke;
	CHECK(Pattern.As(&Invoke) == S_OK && Invoke);
	if (!Invoke)
		return;
	VARIANT FocusSelf{};
	FocusSelf.vt = VT_I4;
	FocusSelf.lVal = CHILDID_SELF;
	CHECK(Msaa->accSelect(SELFLAG_TAKEFOCUS, FocusSelf) == UIA_E_INVALIDOPERATION);
	CHECK(Invoke->Invoke() == S_OK && Clicks == 0 && NativeClicks == 0);
	Pump();
	CHECK(Clicks == 1 && NativeClicks == 1);
	Pump();
	CHECK(Clicks == 1);
	std::puts("CLASS_IDENTITY_BUTTON exact_set=1 registered_factory=1 metadata=1 native_peer=1 invoke=1");
	TAccessibilityDiagnosticClient Client(Button.GetHandle());
	Client.Phase(1);
	CHECK(Client.Code == S_OK && Client.Framework == L"DCL" && Client.Name == L"Real invoke");
	Client.Phase(4);
	CHECK(Client.Code == S_OK);
	Pump();
	CHECK(Clicks == 2 && NativeClicks == 2);
	Button.SetAccessibleRole(TAccessibleRole::Text);
	Pattern.Reset();
	CHECK(Raw->GetPatternProvider(UIA_InvokePatternId, &Pattern) == S_OK && Pattern);
	Button.SetEnabled(false);
	CHECK(Invoke->Invoke() == UIA_E_ELEMENTNOTENABLED);
	Button.SetEnabled(true);
	Pump();
	CHECK(Clicks == 2);
	CHECK(Invoke->Invoke() == S_OK);
	Button.SetEnabled(false);
	Button.SetEnabled(true);
	Pump();
	CHECK(Clicks == 2 && NativeClicks == 2);
	CHECK(Invoke->Invoke() == S_OK);
	Panel.SetEnabled(false);
	Panel.SetEnabled(true);
	Pump();
	CHECK(Clicks == 2 && NativeClicks == 2);
	Button.SetAction(TComponentRef<TAction>(First));
	First.SetShortcut(TShortcut{ 'F', true });
	CHECK(A::Peer(Button)->Read(0).AccessKey == L"Alt+F" && A::Peer(Button)->Read(0).KeyboardShortcut == L"Ctrl+F");
	BSTR Key = nullptr;
	VARIANT KeySelf{};
	KeySelf.vt = VT_I4;
	KeySelf.lVal = CHILDID_SELF;
	CHECK(Msaa->get_accKeyboardShortcut(KeySelf, &Key) == S_OK && Key && std::wstring_view(Key, SysStringLen(Key)) == L"Alt+F");
	SysFreeString(Key);
	CHECK(Invoke->Invoke() == S_OK);
	Button.SetAction(TComponentRef<TAction>(Second));
	Pump();
	CHECK(FirstCalls == 0 && SecondCalls == 0);
	CHECK(Invoke->Invoke() == S_OK);
	Pump();
	CHECK(SecondCalls == 1 && NativeClicks == 3 && Clicks == 2);
	CHECK(Invoke->Invoke() == S_OK);
	Detail::TFormTestAccess::InvalidateCommandContext(Root);
	Pump();
	CHECK(SecondCalls == 1 && NativeClicks == 3);
	CHECK(Invoke->Invoke() == S_OK);
	const auto Modal = Detail::TFormAccess::BeginNativeDialog(Root);
	CHECK(FAILED(Invoke->Invoke()));
	Detail::TFormAccess::EndNativeDialog(Modal);
	Pump();
	CHECK(SecondCalls == 1 && NativeClicks == 3);
	VARIANT Self{};
	Self.vt = VT_I4;
	Self.lVal = CHILDID_SELF;
	CHECK(Msaa->accDoDefaultAction(Self) == S_OK && SecondCalls == 1);
	Pump();
	CHECK(SecondCalls == 2 && NativeClicks == 4);
	Button.SetAction(TComponentRef<TAction>(First));
	CHECK(Invoke->Invoke() == S_OK);
	Messages.Before = [&]
	{
		Button.SetAction(TComponentRef<TAction>(Second));
	};
	Pump();
	CHECK(FirstCalls == 0 && SecondCalls == 3 && NativeClicks == 5);
	Button.SetAction(TComponentRef<TAction>(First));
	Messages.Before = [&]
	{
		Button.SetAction(TComponentRef<TAction>(Second));
	};
	NativeSendMessage(Button.GetHandle(), BM_CLICK, 0, 0);
	CHECK(FirstCalls == 0 && SecondCalls == 4 && NativeClicks == 6);
	CHECK(Invoke->Invoke() == S_OK);
	Button.ReleaseHandle();
	Pump();
	CHECK(SecondCalls == 4 && NativeClicks == 6);
	CHECK(Invoke->Invoke() == UIA_E_ELEMENTNOTAVAILABLE);
	auto Design = MakeComponent<TButton>(TConstructionContext(Fixture.Ui(), TConstructionMode::Design()));
	const auto DesignPeer = A::Create(*Design);
	CHECK(!DesignPeer->Read(0).Patterns.Contains(TAccessiblePattern::Invoke));
	CHECK(Throws<std::logic_error>(
		[&]
		{
			DesignPeer->Execute({ 0, TAccessibleOperation::Invoke, {} });
		}));
	CHECK(!Fixture.App().GetLastException());
	std::puts(
		"ACCESSIBILITY_NATIVE_BUTTON real_bm_click=1 real_action=1 client_invoke=1 after_com=1 at_most_once=1 disabled_aba=1 ancestor_aba=1 action_claim=1 ordinary_native_rebinding=1 command_epoch=1 modal_aba=1 legacy_same_queue=1 retired_drop=1 design_inert=1 role_patterns_unchanged=1");
}
