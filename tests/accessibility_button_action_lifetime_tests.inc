void AccessibilityNativeDesignEnable()
{
	for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
		for (unsigned Family = 0; Family < 2; ++Family)
		{
			struct TNativeDesignEnableTag
			{
			};

			TNativeFixtureLease<TNativeDesignEnableTag> F;
			auto Form = MakeComponent<TForm>(TConstructionContext(F.Ui(), Mode));
			Form->Visible = false;
			auto& Control = Family ? static_cast<TWinControl&>(Form->Create<TTextEdit>()) : static_cast<TWinControl&>(Form->Create<TButton>());
			Control.Parent = Form.get();
			Control.Enabled = false;
			unsigned Calls = 0;
			if (!Family)
				static_cast<TButton&>(Control).GetOnClick().BindRuntime(*Form,
					[&](TComponent&)
					{
						++Calls;
					});
			RealizeHost(*Form, TDesktopPolicy::Hidden);
			const auto Before = Detail::TFormTestAccess::NativeWindowGeneration(Control);
			const auto Id = GetDlgCtrlID(Control.GetHandle());
			const auto Observe = [&](const char* Phase, bool Semantic)
			{
				const auto Window = Control.GetHandle();
				const bool Native = IsWindowEnabled(Window) != FALSE;
				std::printf(
					"NATIVE_DESIGN_ENABLE_OPERANDS mode=%u family=%u phase=%s semantic=%d expected_semantic=%d native=%d expected_native=%d generation=%llu control_id=%d/%d callbacks=%u%c",
					static_cast<unsigned>(Mode.GetCreationMode()), Family, Phase, Control.GetEnabled(), Semantic, Native,
					Mode.GetCreationMode() == TCreationMode::Design || Semantic, Detail::TFormTestAccess::NativeWindowGeneration(Control),
					GetDlgCtrlID(Window), Id, Calls, 10);
				CHECK(
					IsWindow(Window) && Control.GetEnabled() == Semantic && Native == (Mode.GetCreationMode() == TCreationMode::Design || Semantic));
				CHECK(GetDlgCtrlID(Window) == Id && !Calls && !F.App().GetLastException() && !F.App().GetLastDeferredFailure());
			};
			Observe("created-disabled", false);
			Control.Enabled = true;
			Observe("setter-enabled", true);
			Control.Enabled = false;
			Observe("setter-disabled", false);
			Control.ReleaseHandle();
			Control.Realize();
			Observe("recreated-disabled", false);
			CHECK(Detail::TFormTestAccess::NativeWindowGeneration(Control) > Before);
			if (!Family)
				NativeSendMessage(Control.GetHandle(), BM_CLICK, 0, 0);
			CHECK(!Calls && !F.App().GetLastException() && !F.App().GetLastDeferredFailure());
			if (!Failures)
				std::printf("NATIVE_DESIGN_ENABLE mode=%u family=%u creation=1 setters=1 recreation=1 semantic_preserved=1 quiet=1%c",
					static_cast<unsigned>(Mode.GetCreationMode()), Family, 10);
		}
}

void AccessibilityButtonExpiredRecreation()
{
	for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
	{
		struct TButtonExpiredRecreationTag
		{
		};

		TNativeFixtureLease<TButtonExpiredRecreationTag> F;
		auto Form = MakeComponent<TForm>(TConstructionContext(F.Ui(), Mode));
		Form->Visible = false;
		auto& Actions = Form->Create<TActionList>();
		Form->SetActionList(TComponentRef<TActionList>(Actions));
		auto& Action = Actions.Add();
		Action.Caption = L"&Retained after recreation";
		Action.Hint = L"Retained hint";
		auto& Button = Form->Create<TButton>();
		Button.Parent = Form.get();
		if (Mode.GetCreationMode() == TCreationMode::Runtime)
			Button.ControlId = 0x760;
		Button.SetLocalCaption(L"Dormant caption");
		Button.SetLocalHint(L"Dormant hint");
		Button.SetAction(TComponentRef<TAction>(Action));
		unsigned Calls = 0;
		Button.GetOnClick().BindRuntime(*Form,
			[&](TComponent&)
			{
				++Calls;
			});
		Action.GetOnExecute().BindRuntime(*Form,
			[&](TComponent&)
			{
				++Calls;
			});
		RealizeHost(*Form, TDesktopPolicy::Hidden);
		const auto Identity = Button.GetAction().GetIdentity();
		const auto Id = GetDlgCtrlID(Button.GetHandle());
		const auto Generation = Detail::TFormTestAccess::NativeWindowGeneration(Button);
		Actions.Erase(Action);
		Actions.Update();
		CHECK(!Button.GetAction() && Button.GetAction().GetIdentity() == Identity);
		Button.ReleaseHandle();
		Button.Realize();
		const auto Window = Button.GetHandle();
		const auto View = Detail::NativeAccessibleButtonRead(Button);
		std::array<wchar_t, 96> Caption{};
		GetWindowTextW(Window, Caption.data(), static_cast<int>(Caption.size()));
		std::printf(
			"BUTTON_EXPIRED_RECREATION_OPERANDS mode=%u hwnd=%p live=%d generation=%llu/%llu control_id=%d/%d public_id=%u binding=%llu/%llu caption=%ls semantic_enabled=%d native_enabled=%d callbacks=%u%c",
			static_cast<unsigned>(Mode.GetCreationMode()), Window, IsWindow(Window), Detail::TFormTestAccess::NativeWindowGeneration(Button),
			Generation, GetDlgCtrlID(Window), Id, static_cast<unsigned>(Button.GetControlId()),
			static_cast<unsigned long long>(Button.GetAction().GetIdentity()), static_cast<unsigned long long>(Identity), Caption.data(),
			Button.GetEnabled(), IsWindowEnabled(Window), Calls, 10);
		CHECK(IsWindow(Window) && Detail::TFormTestAccess::NativeWindowGeneration(Button) > Generation &&
			Id == (Mode.GetCreationMode() == TCreationMode::Runtime ? 0x760 : 0) && GetDlgCtrlID(Window) == Id && Button.GetControlId() == Id);
		CHECK(!Button.GetAction() && Button.GetAction().GetIdentity() == Identity && !Button.GetEnabled() && !View.Enabled);
		CHECK(std::wstring_view(Caption.data()) == L"&Retained after recreation" && View.Caption == L"&Retained after recreation" &&
			View.Shortcut.empty());
		CHECK((IsWindowEnabled(Window) != FALSE) == (Mode.GetCreationMode() == TCreationMode::Design));
		CHECK(Throws<std::logic_error>(
				  [&]
				  {
					  (void)Button.GetCaption();
				  }) &&
			Throws<std::logic_error>(
				[&]
				{
					(void)Button.GetHint();
				}));
		NativeSendMessage(Window, BM_CLICK, 0, 0);
		CHECK(!Calls && !F.App().GetLastException() && !F.App().GetLastDeferredFailure());
		CHECK(Button.GetLocalCaption() == L"Dormant caption" && Button.GetLocalHint() == L"Dormant hint");
		if (!Failures)
			std::printf(
				"BUTTON_EXPIRED_RECREATION mode=%u retained_caption=1 strict_getters=1 semantic_disabled=1 native_id=1 binding_identity=1 zero_callbacks=1 no_local_fallback=1%c",
				static_cast<unsigned>(Mode.GetCreationMode()), 10);
	}
}

void AccessibilityButtonExpiredAction()
{
	AccessibilityNativeDesignEnable();
	AccessibilityButtonExpiredRecreation();
	using Microsoft::WRL::ComPtr;
	for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
	{
		struct TButtonActionLifetimeTag
		{
		};

		TNativeFixtureLease<TButtonActionLifetimeTag> Fixture;
		auto Form = MakeComponent<TForm>(TConstructionContext(Fixture.Ui(), Mode));
		Form->Visible = false;
		auto& Actions = Form->Create<TActionList>();
		Form->SetActionList(TComponentRef<TActionList>(Actions));
		auto& Action = Actions.Add();
		Action.Caption = L"&Rendered";
		Action.Hint = L"Rendered hint";
		Action.SetShortcut(TShortcut{ 'R', true });
		auto& Button = Form->Create<TButton>();
		Button.Parent = Form.get();
		Button.SetLocalCaption(L"Dormant local");
		Button.SetLocalHint(L"Dormant hint");
		Button.SetAction(TComponentRef<TAction>(Action));
		unsigned Clicks = 0, Executions = 0;
		Button.GetOnClick().BindRuntime(*Form,
			[&](TComponent&)
			{
				++Clicks;
			});
		Action.GetOnExecute().BindRuntime(*Form,
			[&](TComponent&)
			{
				++Executions;
			});
		RealizeHost(*Form, TDesktopPolicy::Hidden);
		auto Raw = NativeAccessibleRaw(Button);
		const auto Window = Button.GetHandle();
		const auto Identity = Button.GetAction().GetIdentity();
		ComPtr<IAccessible> Legacy;
		CHECK(Raw.As(&Legacy) == S_OK && Legacy);
		const auto InstalledBefore = Detail::NativeAccessibleButtonRead(Button);
		CHECK(InstalledBefore.Enabled && InstalledBefore.Shortcut == L"Ctrl+R");
		ToolbarText(*Raw.Get(), UIA_AcceleratorKeyPropertyId, L"Ctrl+R");
		Actions.Erase(Action);
		Actions.Update();
		const auto DeadReference = Button.GetAction();
		const auto CurrentWindow = Button.GetHandle();
		std::printf(
			"ACCESSIBILITY_BUTTON_ACTION_STATE mode=%u expected_identity=%llu actual_identity=%llu live=%d before_hwnd=%p current_hwnd=%p native_enabled=%d semantic_enabled=%d\n",
			static_cast<unsigned>(Mode.GetCreationMode()), static_cast<unsigned long long>(Identity),
			static_cast<unsigned long long>(DeadReference.GetIdentity()), DeadReference.Get() != nullptr, Window, CurrentWindow,
			IsWindowEnabled(CurrentWindow), Button.GetEnabled());
		CHECK(!DeadReference && DeadReference.GetIdentity() == Identity && CurrentWindow == Window);
		if (Mode.GetCreationMode() == TCreationMode::Runtime)
			CHECK(!IsWindowEnabled(CurrentWindow));

		CHECK(Throws<std::logic_error>(
				  [&]
				  {
					  (void)Button.GetCaption();
				  }) &&
			Throws<std::logic_error>(
				[&]
				{
					(void)Button.GetHint();
				}));
		VARIANT Value{};
		CHECK(Raw->GetPropertyValue(UIA_NamePropertyId, &Value) == S_OK && Value.vt == VT_BSTR &&
			std::wstring_view(Value.bstrVal, SysStringLen(Value.bstrVal)) == L"Rendered");
		VariantClear(&Value);
		const auto Installed = Detail::NativeAccessibleButtonRead(Button);
		const auto EnabledCode = Raw->GetPropertyValue(UIA_IsEnabledPropertyId, &Value);
		std::printf(
			"ACCESSIBILITY_BUTTON_EXPIRED_OPERANDS mode=%u bridge_enabled=%d bridge_shortcut_words=%zu uia_hr=%08lx uia_type=%u uia_enabled=%d native_enabled=%d semantic_enabled=%d%c",
			static_cast<unsigned>(Mode.GetCreationMode()), Installed.Enabled, Installed.Shortcut.size(), static_cast<unsigned long>(EnabledCode),
			Value.vt, Value.vt == VT_BOOL && Value.boolVal != VARIANT_FALSE, IsWindowEnabled(Window), Button.GetEnabled(), 10);
		CHECK(!Installed.Enabled && Installed.Shortcut.empty() && Installed.Caption == L"&Rendered");
		CHECK(EnabledCode == S_OK && Value.vt == VT_BOOL && Value.boolVal == VARIANT_FALSE);
		VariantClear(&Value);
		ToolbarText(*Raw.Get(), UIA_AcceleratorKeyPropertyId, L"");
		CHECK(Raw->GetPropertyValue(UIA_AccessKeyPropertyId, &Value) == S_OK && Value.vt == VT_BSTR);
		const std::wstring_view AccessKey(Value.bstrVal, SysStringLen(Value.bstrVal));
		CHECK(AccessKey == (Mode.GetCreationMode() == TCreationMode::Runtime ? L"Alt+R" : L""));
		VariantClear(&Value);
		CHECK(Detail::TFormMnemonicAccess::CaptionKey(Button) == (Mode.GetCreationMode() == TCreationMode::Runtime ? L'R' : 0));
		VARIANT Self{};
		Self.vt = VT_I4;
		Self.lVal = CHILDID_SELF;
		BSTR Name = nullptr;
		CHECK(Legacy->get_accName(Self, &Name) == S_OK && Name && std::wstring_view(Name, SysStringLen(Name)) == L"Rendered");
		SysFreeString(Name);
		if (Mode.GetCreationMode() == TCreationMode::Runtime)
		{
			auto Invoke = NativeAccessiblePattern<IInvokeProvider>(*Raw.Get(), UIA_InvokePatternId);
			CHECK(Invoke->Invoke() == UIA_E_ELEMENTNOTENABLED);
		}
		else
		{
			ComPtr<IUnknown> Invoke;
			CHECK(Raw->GetPatternProvider(UIA_InvokePatternId, &Invoke) == S_OK && !Invoke);
		}
		NativeSendMessage(Window, BM_CLICK, 0, 0);
		CHECK(!Clicks && !Executions && !Fixture.App().GetLastException() && !Fixture.App().GetLastDeferredFailure() &&
			Detail::TNativeAccessibilityTestAccess::PendingCommands(Button) == 0 && Button.GetLocalCaption() == L"Dormant local");
		auto& NewAction = Actions.Add();
		NewAction.Caption = L"New &source";
		Button.SetAction(TComponentRef<TAction>(NewAction));
		CHECK(Button.GetHandle() == Window && Button.GetCaption() == L"New &source");
		CHECK(Raw->GetPropertyValue(UIA_NamePropertyId, &Value) == S_OK && Value.vt == VT_BSTR &&
			std::wstring_view(Value.bstrVal, SysStringLen(Value.bstrVal)) == L"New source");
		VariantClear(&Value);
		CHECK(!Clicks && !Executions && !Fixture.App().GetLastException() && !Fixture.App().GetLastDeferredFailure());
		std::printf(
			"ACCESSIBILITY_BUTTON_EXPIRED_ACTION mode=%u getters_strict=1 installed_name=1 no_local_fallback=1 disabled=1 expired_shortcut_empty=1 quiet_click=1 zero_application_callbacks=1 rebind_same_hwnd=1\n",
			static_cast<unsigned>(Mode.GetCreationMode()));
	}
}

void AccessibilityButtonExpiredLabel()
{
	struct TButtonExpiredLabelTag
	{
	};

	TNativeFixtureLease<TButtonExpiredLabelTag> Fixture;
	auto& Form = *Fixture.Host();
	auto& Actions = Form.Create<TActionList>();
	Form.SetActionList(TComponentRef<TActionList>(Actions));
	auto& Action = Actions.Add();
	Action.Caption = L"Retained caption";
	auto& Label = Form.Create<TLabel>();
	Label.Parent = &Form;
	Label.Caption = L"&Label";
	auto& Expired = Form.Create<TButton>();
	Expired.Parent = &Form;
	Expired.SetAction(TComponentRef<TAction>(Action));
	auto& Live = Form.Create<TButton>();
	Live.Parent = &Form;
	Live.Caption = L"Live target";
	Form.ReorderControls(std::array{ TComponentRef<TControl>(Live), TComponentRef<TControl>(Expired), TComponentRef<TControl>(Label) });
	unsigned Updates = 0, Executions = 0, Clicks = 0;
	Action.GetOnUpdate().BindRuntime(Form,
		[&](TComponent&)
		{
			++Updates;
		});
	Action.GetOnExecute().BindRuntime(Form,
		[&](TComponent&)
		{
			++Executions;
		});
	Expired.GetOnClick().BindRuntime(Form,
		[&](TComponent&)
		{
			++Clicks;
		});
	RealizeHost(Form, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(Expired);
	auto LiveRaw = NativeAccessibleRaw(Live);
	const auto Window = Expired.GetHandle();
	auto* Peer = Detail::TAccessibilityAccess::Peer(Expired);
	CHECK(Detail::TFormMnemonicAccess::Target(Label).Get() == &Expired);
	ToolbarText(*Raw.Get(), UIA_AccessKeyPropertyId, L"Alt+L");
	Actions.Erase(Action);
	Actions.Update();
	CHECK(Throws<std::logic_error>(
		[&]
		{
			(void)Expired.GetCaption();
		}));
	const auto BeforeUpdates = Updates;
	const TDesktopBoundary Desktop("expired-button-label");
	const auto Key = Peer->Read(0).AccessKey;
	const auto CaptionKey = Detail::TFormMnemonicAccess::CaptionKey(Expired);
	const auto Target = Detail::TFormMnemonicAccess::Target(Label);
	std::printf(
		"ACCESSIBILITY_BUTTON_EXPIRED_LABEL key=%ls own=%u label_target=%p expected_target=%p hwnd=%p expected_hwnd=%p peer=%p expected_peer=%p%c",
		Key.c_str(), static_cast<unsigned>(CaptionKey), Target.Get(), &Live, Expired.GetHandle(), Window, Detail::TAccessibilityAccess::Peer(Expired),
		Peer, 10);
	CHECK(Key.empty());
	CHECK(CaptionKey == 0);
	CHECK(Target.Get() == &Live);
	ToolbarText(*Raw.Get(), UIA_AccessKeyPropertyId, L"");
	ToolbarText(*LiveRaw.Get(), UIA_AccessKeyPropertyId, L"Alt+L");
	CHECK(Detail::TFormMnemonicAccess::AccessKey(Live) == L'L');
	CHECK(Expired.GetHandle() == Window && Detail::TAccessibilityAccess::Peer(Expired) == Peer);
	CHECK(Desktop.Unchanged());
	CHECK(Updates == BeforeUpdates && !Executions && !Clicks && Detail::TNativeAccessibilityTestAccess::PendingCommands(Expired) == 0 &&
		!Fixture.App().GetLastException() && !Fixture.App().GetLastDeferredFailure());
	std::puts("ACCESSIBILITY_BUTTON_EXPIRED_LABEL retained_empty_own=1 disabled_target_skipped=1 live_label=1 installed_owner=1 queries_quiet=1");
}
