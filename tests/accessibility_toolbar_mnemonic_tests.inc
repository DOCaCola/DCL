struct TToolbarMnemonicOperands
{
	using A = Detail::TNativeAccessibilityTestAccess;
	inline static A::TObserver Previous = nullptr;
	inline static HWND Window = nullptr;
	inline static unsigned Count = 0;

	explicit TToolbarMnemonicOperands(HWND W)
	{
		Window = W;
		Count = 0;
		Previous = A::Observe(Observe);
	}

	~TToolbarMnemonicOperands()
	{
		A::Observe(Previous);
		Window = nullptr;
	}

	static void Observe(const A::TObservation& O) noexcept
	{
		if (O.Window != Window || std::string_view(O.Event) != "property-raise" || O.Result != UIA_AccessKeyPropertyId)
			return;
		constexpr std::array<std::pair<std::wstring_view, std::wstring_view>, 3> Expected{ { { L"Alt+R", L"Alt+S" }, { L"Alt+S", L"" },
			{ L"", L"Alt+S" } } };
		CHECK(O.PreviousValue && O.NextValue && O.PreviousValue->vt == VT_BSTR && O.NextValue->vt == VT_BSTR && Count < Expected.size());
		if (O.PreviousValue && O.NextValue && Count < Expected.size())
		{
			const auto Before = std::wstring_view(O.PreviousValue->bstrVal ? O.PreviousValue->bstrVal : L"", SysStringLen(O.PreviousValue->bstrVal));
			const auto After = std::wstring_view(O.NextValue->bstrVal ? O.NextValue->bstrVal : L"", SysStringLen(O.NextValue->bstrVal));
			CHECK(Before == Expected[Count].first && After == Expected[Count].second);
			std::printf("TOOLBAR_MNEMONIC_KEY_EVENT ordinal=%u before=%ls after=%ls\n", Count, Before.data(), After.data());
		}
		++Count;
	}
};

void AccessibilityToolbarMnemonics()
{
	using Microsoft::WRL::ComPtr;
	using A = Detail::TNativeAccessibilityTestAccess;

	struct TToolbarMnemonicAccessibleTag
	{
	};

	TNativeFixtureLease<TToolbarMnemonicAccessibleTag> F;
	auto& Form = *F.Host();
	auto& Bar = Form.Create<TToolBar>();
	Bar.Parent = &Form;
	Bar.SetShowCaptions(true);
	auto& Item = Bar.AddItem(TToolBarButtonStyle::Push);
	Item.SetLocalCaption(L"&Run");
	RealizeHost(Form, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(Bar), Held = ToolbarChild(*Raw.Get(), 0);
	ComPtr<IUnknown> Identity;
	CHECK(Held.As(&Identity) == S_OK);
	ToolbarText(*Held.Get(), UIA_AccessKeyPropertyId, L"Alt+R");
	const std::array<PROPERTYID, 1> Additional{ UIA_AccessKeyPropertyId };
	TAccessibilityEventClient Client(Bar.GetHandle(), false, nullptr, {}, Additional);
	CHECK(Client.Code == S_OK);
	const auto Runtime = Client.FirstChildRuntime();
	CHECK(Client.Code == S_OK && !Runtime.empty());
	{
		TToolbarMnemonicOperands Operands(Bar.GetHandle());
		Item.SetLocalCaption(L"&Save");
		CHECK(Operands.Count == 1);
		ToolbarText(*Held.Get(), UIA_AccessKeyPropertyId, L"Alt+S");
		Item.SetLocalHint(L"quiet");
		Item.SetLocalCaption(L"&Save");
		CHECK(Operands.Count == 1);
		Bar.SetShowCaptions(false);
		CHECK(Operands.Count == 2);
		ToolbarText(*Held.Get(), UIA_AccessKeyPropertyId, L"");
		auto Edit = Bar.StaticClass().PrepareEdit(Bar, std::array{ TPropertyAssignment{ "ShowCaptions", true } });
		Edit.Apply();
		CHECK(Operands.Count == 3);
		ToolbarText(*Held.Get(), UIA_AccessKeyPropertyId, L"Alt+S");
		Item.SetLocalEnabled(false);
		Item.SetAccessibleName(TExplicitAccessibleText{ L"Assigned name" });
		ToolbarText(*Held.Get(), UIA_NamePropertyId, L"Assigned name");
		ToolbarText(*Held.Get(), UIA_AccessKeyPropertyId, L"Alt+S");
		CHECK(Operands.Count == 3);
	}
	const std::vector<TAccessibleClientExpectedEvent> Expected{ { UIA_NamePropertyId, Runtime }, { UIA_AccessKeyPropertyId, Runtime },
		{ UIA_AccessKeyPropertyId, Runtime }, { UIA_AccessKeyPropertyId, Runtime }, { UIA_NamePropertyId, Runtime } };
	Client.Wait(
		[&](const auto& E)
		{
			return AccessibleClientSequenceMatches(E, UIA_AutomationPropertyChangedEventId, Expected, false, TAccessibleClientEvent::TKind::Property);
		});
	Client.Close();
	CHECK(AccessibleClientSequenceMatches(
		Client.Events(), UIA_AutomationPropertyChangedEventId, Expected, true, TAccessibleClientEvent::TKind::Property));
	auto Current = ToolbarChild(*Raw.Get(), 0);
	ComPtr<IUnknown> CurrentIdentity;
	CHECK(Current.As(&CurrentIdentity) == S_OK && Identity == CurrentIdentity);
	auto& Actions = Form.Create<TActionList>();
	Form.SetActionList(TComponentRef<TActionList>(Actions));
	auto& Action = Actions.Add();
	Action.Caption = L"&Bound";
	Action.SetShortcut(TShortcut{ 'K', true });
	unsigned Calls = 0, Updates = 0, Predicates = 0;
	Action.GetOnExecute().BindRuntime(Form,
		[&](TComponent&)
		{
			++Calls;
		});
	Action.GetOnUpdate().BindRuntime(Form,
		[&](TComponent&)
		{
			++Updates;
		});
	Item.SetAccessibleName(TAutomaticAccessibleText{});
	Item.SetAction(TComponentRef<TAction>(Action));
	Bar.SetActionAvailability(
		[&](const TAction&)
		{
			++Predicates;
			return true;
		});
	Actions.Update();
	const auto Before = std::pair{ Updates, Predicates };
	const TDesktopBoundaryState Boundary;
	for (unsigned I = 0; I < 4; ++I)
	{
		ToolbarText(*Held.Get(), UIA_NamePropertyId, L"Bound");
		ToolbarText(*Held.Get(), UIA_AccessKeyPropertyId, L"Alt+B");
		ToolbarText(*Held.Get(), UIA_AcceleratorKeyPropertyId, L"Ctrl+K");
	}
	CHECK((Before == std::pair{ Updates, Predicates }) && !Calls);
	CHECK(RunnerDesktopPreserved(Boundary, TDesktopBoundaryState{}));
	Actions.Erase(Action);
	Actions.Update();
	ToolbarText(*Held.Get(), UIA_NamePropertyId, L"");
	ToolbarText(*Held.Get(), UIA_AccessKeyPropertyId, L"");
	ToolbarText(*Held.Get(), UIA_AcceleratorKeyPropertyId, L"");
	CHECK(!Calls && !DispatchToolbarMnemonic(Form, Bar, L'b'));
	CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
	if (!Failures)
		std::puts(
			"TOOLBAR_MNEMONICS_ACCESSIBILITY installed_key=1 bound_shortcut=1 exact_changes=3 client_events=5 unchanged_quiet=1 disabled_assignment=1 authored_name_independent=1 identity_stable=1 query_callbacks=0 expired_inert=1");
}
