struct TActionProjectionBoundary
{
	TDesktopBoundary State;

	explicit TActionProjectionBoundary(const char* Name = "action-projection", int Mode = -1)
		: State(Name, Mode)
	{
	}

	~TActionProjectionBoundary()
	{
		CHECK(State.Unchanged());
	}
};

struct TActionProjectionMessages
{
	IRawElementProviderSimple* Raw = nullptr;
	const wchar_t* Expected = nullptr;
	std::function<void()> Nested;
	std::exception_ptr Error;
	UINT Trigger = 0;
	unsigned Reads = 0, Writes = 0;

	static LRESULT CALLBACK Hook(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& State = *reinterpret_cast<TActionProjectionMessages*>(Data);
		if (Message == SB_SETPARTS || Message == SB_SETTEXTW || Message == SB_SETICON)
			++State.Writes;
		if (Message == State.Trigger && State.Raw && !State.Reads)
			try
			{
				++State.Reads;
				TActionProjectionBoundary Boundary;
				ToolbarText(*State.Raw, UIA_NamePropertyId, State.Expected);
				auto Nested = std::move(State.Nested);
				if (Nested)
					Nested();
				ToolbarText(*State.Raw, UIA_NamePropertyId, State.Expected);
			}
			catch (...)
			{
				State.Error = std::current_exception();
			}
		if (Message == WM_NCDESTROY)
			RemoveWindowSubclass(Window, Hook, Id);
		return DefSubclassProc(Window, Message, W, L);
	}
};

void ActionProjectionBoolean(IRawElementProviderSimple& Raw, PROPERTYID Property, bool Expected)
{
	VARIANT Value{};
	CHECK(Raw.GetPropertyValue(Property, &Value) == S_OK && Value.vt == VT_BOOL && (Value.boolVal != VARIANT_FALSE) == Expected);
	VariantClear(&Value);
}

void ActionProjectionIndependentBindings()
{
	for (unsigned Family = 0; Family < 2; ++Family)
	{
		struct TIndependentActionTag
		{
		};

		TNativeFixtureLease<TIndependentActionTag> F;
		auto Form = MakeComponent<TForm>(TConstructionContext(F.Ui()));
		Form->Visible = false;
		auto& Actions = Form->Create<TActionList>();
		Form->SetActionList(TComponentRef<TActionList>(Actions));
		auto& Original = Actions.Add();
		Original.Caption = L"&Alpha";
		auto& Replacement = Actions.Add();
		Replacement.Caption = L"&Cedar";
		auto& Button = Form->Create<TButton>();
		Button.Parent = Form.get();
		Button.SetAction(TComponentRef<TAction>(Family ? Replacement : Original));
		auto& Bar = Form->Create<TToolBar>();
		Bar.Parent = Form.get();
		Bar.SetShowCaptions(true);
		auto& Item = Bar.AddItem(TToolBarButtonStyle::Push);
		Item.SetAction(TComponentRef<TAction>(Family ? Original : Replacement));
		unsigned Updates = 0, Executions = 0;
		for (auto* Action : { &Original, &Replacement })
		{
			Action->GetOnUpdate().BindRuntime(*Form,
				[&](TComponent&)
				{
					++Updates;
				});
			Action->GetOnExecute().BindRuntime(*Form,
				[&](TComponent&)
				{
					++Executions;
				});
		}
		RealizeHost(*Form, TDesktopPolicy::Hidden);
		auto B = NativeAccessibleRaw(Button), Root = NativeAccessibleRaw(Bar), P = ToolbarChild(*Root.Get(), 0);
		Microsoft::WRL::ComPtr<IRawElementProviderFragment> PF;
		CHECK(P.As(&PF) == S_OK);
		const auto ItemId = AccessibleItemRuntime(*PF.Get());
		const auto NativeId = Item.GetNativeCommandId();
		const auto ButtonWindow = Button.GetHandle(), BarWindow = Bar.GetHandle();
		const auto ButtonGeneration = Detail::TFormTestAccess::NativeWindowGeneration(Button);
		const auto BarGeneration = Detail::TBarTestAccess::InstalledView(Bar).NativeGeneration;
		const auto BaselineUpdates = Updates;
		const auto Before = Detail::TCommandTestAccess::ObservePending(*Form);
		Detail::TCommandTestAccess::TPendingObservation Entered{}, Nested{};
		const auto ButtonBefore = Detail::TFormTestAccess::NativeInputGeneration(Button),
				   BarBefore = Detail::TFormTestAccess::NativeInputGeneration(Bar);
		std::uint64_t ButtonEntered = 0, BarEntered = 0, ButtonNested = 0, BarNested = 0;
		TActionProjectionMessages Hook{ Family ? P.Get() : B.Get(), L"Alpha", [&]
			{
				CHECK(Updates == BaselineUpdates && !Executions);
				Entered = Detail::TCommandTestAccess::ObservePending(*Form);
				ButtonEntered = Detail::TFormTestAccess::NativeInputGeneration(Button);
				BarEntered = Detail::TFormTestAccess::NativeInputGeneration(Bar);
				CHECK(Entered.Epoch == Before.Epoch && Item.GetNativeCommandId() == NativeId);
				CHECK(Family ? BarEntered > BarBefore && ButtonEntered == ButtonBefore : ButtonEntered > ButtonBefore && BarEntered == BarBefore);
				Replacement.Caption = L"&Delta";
				Nested = Detail::TCommandTestAccess::ObservePending(*Form);
				ButtonNested = Detail::TFormTestAccess::NativeInputGeneration(Button);
				BarNested = Detail::TFormTestAccess::NativeInputGeneration(Bar);
				CHECK(Updates == BaselineUpdates && !Executions);
			} };
		Hook.Trigger = Family ? TB_DELETEBUTTON : WM_SETTEXT;
		const auto Window = Family ? BarWindow : ButtonWindow;
		CHECK(SetWindowSubclass(Window, TActionProjectionMessages::Hook, 705, reinterpret_cast<DWORD_PTR>(&Hook)));
		auto& Target = Family ? static_cast<TComponent&>(Item) : static_cast<TComponent&>(Button);
		auto Edit = GetBuiltinFormComponents()->Describe(Target).PrepareEdit(
			Target, std::array{ TPropertyAssignment{ "Action", TComponentRef<TComponent>(Replacement) } });
		{
			TActionProjectionBoundary Boundary;
			Edit.Apply();
		}
		const auto After = Detail::TCommandTestAccess::ObservePending(*Form);
		wchar_t Caption[64]{};
		GetWindowTextW(ButtonWindow, Caption, 64);
		std::printf(
			"ACTION_INDEPENDENT_REENTRY family=%u revision_before=%llu nested=%llu final=%llu nested_pending=%d final_pending=%d native_caption=[%ls] canonical=[%.*ls]%c",
			Family, static_cast<unsigned long long>(Before.Revision), static_cast<unsigned long long>(Nested.Revision),
			static_cast<unsigned long long>(After.Revision), Nested.Pending, After.Pending, Caption,
			static_cast<int>(Replacement.GetCaption().size()), Replacement.GetCaption().data(), 10);
		CHECK(Edit.WasPublished() && Hook.Reads == 1 && !Hook.Error);
		if (Hook.Error)
			std::rethrow_exception(Hook.Error);
		CHECK(Replacement.GetCaption() == L"&Delta" && std::wstring_view(Caption) == L"&Delta" && !After.Pending);
		CHECK(Nested.Pending && After.Revision == Nested.Revision && Updates == BaselineUpdates && !Executions);
		CHECK(Nested.Epoch == Entered.Epoch && After.Epoch == Nested.Epoch);
		CHECK(ButtonNested > ButtonEntered && BarNested > BarEntered);
		std::printf("ACTION_INDEPENDENT_OWNER family=%u button=%llu/%llu/%llu/%llu bar=%llu/%llu/%llu/%llu%c", Family, ButtonBefore, ButtonEntered,
			ButtonNested, Detail::TFormTestAccess::NativeInputGeneration(Button), BarBefore, BarEntered, BarNested,
			Detail::TFormTestAccess::NativeInputGeneration(Bar), 10);
		const bool HeldSame = AccessibleItemRuntime(*PF.Get()) == ItemId;
		std::printf("ACTION_INDEPENDENT_EPOCH family=%u epoch=%llu/%llu/%llu/%llu id=%u/%u held=%d reentry=%u updates=%u/%u executions=%u%c", Family,
			Before.Epoch, Entered.Epoch, Nested.Epoch, After.Epoch, NativeId, Item.GetNativeCommandId(), HeldSame, Hook.Reads, BaselineUpdates,
			Updates, Executions, 10);
		CHECK(NativeId && NativeId == Item.GetNativeCommandId() && HeldSame);
		ToolbarText(*B.Get(), UIA_NamePropertyId, L"Delta");
		ToolbarText(*P.Get(), UIA_NamePropertyId, L"Delta");
		CHECK(Button.GetHandle() == ButtonWindow && Bar.GetHandle() == BarWindow);
		CHECK(Detail::TFormTestAccess::NativeWindowGeneration(Button) == ButtonGeneration);
		CHECK(Detail::TBarTestAccess::InstalledView(Bar).NativeGeneration == BarGeneration && AccessibleItemRuntime(*PF.Get()) == ItemId);
		CHECK(RemoveWindowSubclass(Window, TActionProjectionMessages::Hook, 705));
		CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
		if (!Failures)
			std::printf("ACCESSIBILITY_ACTION_INDEPENDENT family=%u prepared_binding=1 latest_native=1 held=1 idle_passes=0 onupdate_from_setter=0%c",
				Family, 10);
		Form.reset();
	}
}

struct TPreparedCompletionCallbackFailure : std::runtime_error
{
	std::shared_ptr<const unsigned> Token;

	explicit TPreparedCompletionCallbackFailure(std::shared_ptr<const unsigned> Value)
		: std::runtime_error("prepared completion callback failed")
		, Token(std::move(Value))
	{
	}
};

void ActionProjectionPreparedButtonCallback()
{
	struct TPreparedButtonCallbackTag
	{
	};

	TNativeFixtureLease<TPreparedButtonCallbackTag> F;
	auto& Form = *F.Host();
	auto& Actions = Form.Create<TActionList>();
	Form.SetActionList(TComponentRef<TActionList>(Actions));
	auto& Old = Actions.Add();
	Old.Caption = L"Before binding";
	auto& Next = Actions.Add();
	Next.Caption = L"After binding";
	auto& Button = Form.Create<TButton>();
	Button.Parent = &Form;
	Button.SetAction(TComponentRef<TAction>(Old));
	auto& Tools = Form.Create<TToolBar>();
	Tools.Parent = &Form;
	Tools.SetShowCaptions(true);
	Tools.AddItem(TToolBarButtonStyle::Push).SetAction(TComponentRef<TAction>(Next));
	unsigned Calls = 0, Updates = 0, Executions = 0, Deferred = 0;
	bool Armed = false;
	const auto Token = std::make_shared<const unsigned>(84);
	const auto Original = std::make_exception_ptr(TPreparedCompletionCallbackFailure(Token));
	Old.GetOnUpdate().BindRuntime(Form,
		[&](TComponent&)
		{
			++Updates;
		});
	Old.GetOnExecute().BindRuntime(Form,
		[&](TComponent&)
		{
			++Executions;
		});
	Next.GetOnExecute().BindRuntime(Form,
		[&](TComponent&)
		{
			++Executions;
		});
	F.App().GetOnDeferredFailure().BindRuntime(Form,
		[&](std::exception_ptr, TDeferredFailureSource)
		{
			++Deferred;
		});
	Tools.SetActionAvailability(
		[&](const TAction&) -> bool
		{
			if (Armed)
			{
				++Calls;
				std::rethrow_exception(Original);
			}
			return true;
		});
	RealizeHost(Form, TDesktopPolicy::Hidden);
	const auto Before = F.App().GetLastDeferredFailure();
	const auto InitialUpdates = Updates;
	auto Held = NativeAccessibleRaw(Button);
	auto Edit = Button.StaticClass().PrepareEdit(Button, std::array{ TPropertyAssignment{ "Action", TComponentRef<TComponent>(Next) } });
	TActionProjectionMessages Hook{ Held.Get(), L"Before binding", [&]
		{
			Next.Hint = L"Nested committed hint";
		} };
	Hook.Trigger = WM_SETTEXT;
	CHECK(SetWindowSubclass(Button.GetHandle(), TActionProjectionMessages::Hook, 708, reinterpret_cast<DWORD_PTR>(&Hook)));
	Armed = true;
	std::exception_ptr Error;
	try
	{
		Edit.Apply();
	}
	catch (...)
	{
		Error = std::current_exception();
	}
	Armed = false;
	bool Received = false;
	const char* Type = "none";
	if (Error)
		try
		{
			std::rethrow_exception(Error);
		}
		catch (const TPreparedCompletionCallbackFailure& E)
		{
			Received = E.Token == Token;
			Type = typeid(E).name();
		}
		catch (const std::exception& E)
		{
			Type = typeid(E).name();
		}
	const auto After = F.App().GetLastDeferredFailure();
	const bool Same = Before ? (After && After->Exception == Before->Exception && After->Source == Before->Source) : !After;
	std::printf(
		"PREPARED_BUTTON_CALLBACK_OPERANDS error=%d type=%s token_matches=%d calls=%u hook_reads=%u hook_error=%d published=%d binding_current=%d app_error=%d deferred=%u deferred_same=%d button_retired=%d toolbar_retired=%d%c",
		static_cast<bool>(Error), Type, Received, Calls, Hook.Reads, static_cast<bool>(Hook.Error), Edit.WasPublished(),
		Button.GetAction().Get() == &Next, static_cast<bool>(F.App().GetLastException()), Deferred, Same, !Button.HandleAllocated(),
		!Tools.HandleAllocated(), 10);
	CHECK(Received && Calls == 1 && Hook.Reads == 1 && !Hook.Error && Edit.WasPublished());
	CHECK(Button.GetAction().Get() == &Next && Next.GetHint() == L"Nested committed hint");
	CHECK(!F.App().GetLastException() && !Deferred && Same && Updates == InitialUpdates && !Executions);
	CHECK(!Button.HandleAllocated() && !Tools.HandleAllocated());
	if (Failures)
		throw TScenarioFailure{};
	Tools.SetActionAvailability({});
	TPumpNoop Noop;
	CHECK(SetWindowSubclass(Form.GetHandle(), TPumpNoop::Message, 0x7E4, reinterpret_cast<DWORD_PTR>(&Noop)));
	TPumpAccess::WithPump(
		Form,
		+[](TForm& Root, Detail::TPumpFrame& Frame, void* State)
		{
			auto& Receipt = *static_cast<TPumpNoop*>(State);
			CHECK(PostMessageW(Root.GetHandle(), TPumpNoop::MessageId, 0, 0));
			int Quit = 0;
			while (!Receipt.Calls)
				if (!TPumpAccess::PumpStep(Root, Frame, Quit))
					throw TScenarioFailure{};
		},
		&Noop);
	CHECK(RemoveWindowSubclass(Form.GetHandle(), TPumpNoop::Message, 0x7E4));
	CHECK(Button.HandleAllocated() && Tools.HandleAllocated() && Calls == 1 && !Deferred && !Executions && !F.App().GetLastException());
	auto Current = NativeAccessibleRaw(Button);
	for (const auto& [Id, Expected] : std::array{ std::pair{ UIA_NamePropertyId, std::wstring_view(L"After binding") },
			 std::pair{ UIA_HelpTextPropertyId, std::wstring_view(L"Nested committed hint") } })
	{
		VARIANT Value{};
		const auto Code = Current->GetPropertyValue(Id, &Value);
		const auto Text =
			Value.vt == VT_BSTR ? std::wstring_view(Value.bstrVal ? Value.bstrVal : L"", SysStringLen(Value.bstrVal)) : std::wstring_view{};
		std::printf("PREPARED_BUTTON_CALLBACK_PROPERTY id=%ld hr=%08lx type=%u text=%.*ls%c", static_cast<long>(Id), static_cast<unsigned long>(Code),
			Value.vt, static_cast<int>(Text.size()), Text.empty() ? L"" : Text.data(), 10);
		CHECK(Code == S_OK && Value.vt == VT_BSTR && Text == Expected);
		VariantClear(&Value);
	}
	SendMessageW(Button.GetHandle(), WM_MOUSEMOVE, 0, MAKELPARAM(4, 4));
	CHECK(F.App().Hint == L"Nested committed hint");
	SendMessageW(Button.GetHandle(), WM_MOUSELEAVE, 0, 0);
	F.App().GetOnDeferredFailure().Clear();
	std::puts(
		"ACCESSIBILITY_ACTION_PREPARED_CALLBACK button=1 original=1 token=1 one_call=1 published=1 no_deferred_conversion=1 natural_recovery=1 no_replay=1");
	if (Failures)
		throw TScenarioFailure{};
}

void ActionProjectionPlainButtons()
{
	for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
	{
		struct TPlainActionButtonTag
		{
		};

		TNativeFixtureLease<TPlainActionButtonTag> F;
		auto Form = MakeComponent<TForm>(TConstructionContext(F.Ui(), Mode));
		Form->Visible = false;
		auto& Button = Form->Create<TButton>();
		Button.Parent = Form.get();
		Button.Caption = L"&Alpha";
		RealizeHost(*Form, TDesktopPolicy::Hidden);
		auto Raw = NativeAccessibleRaw(Button);
		auto Window = Button.GetHandle();
		auto Generation = Detail::TFormTestAccess::NativeWindowGeneration(Button);
		Microsoft::WRL::ComPtr<IAccessible> Legacy;
		CHECK(Raw.As(&Legacy) == S_OK && Legacy);
		const auto Check = [&](const wchar_t* Name, bool Enabled)
		{
			ToolbarText(*Raw.Get(), UIA_NamePropertyId, Name);
			ActionProjectionBoolean(*Raw.Get(), UIA_IsEnabledPropertyId, Enabled);
			const auto Installed = Detail::NativeAccessibleButtonRead(Button);
			CHECK(Installed.Enabled == Enabled && Installed.Shortcut.empty());
			CHECK(Button.GetHandle() == Window && Detail::TFormTestAccess::NativeWindowGeneration(Button) == Generation);
			VARIANT Self{};
			Self.vt = VT_I4;
			Self.lVal = CHILDID_SELF;
			BSTR Text = nullptr;
			const auto Code = Legacy->get_accName(Self, &Text);
			CHECK(Code == S_OK && Text && std::wstring_view(Text, SysStringLen(Text)) == Name);
			SysFreeString(Text);
		};
		Check(L"Alpha", true);
		Button.Caption = L"&Bravo";
		Check(L"Bravo", true);
		Button.Enabled = false;
		Check(L"Bravo", false);
		const auto DisabledView = Detail::NativeAccessibleButtonRead(Button);
		VARIANT DisabledValue{};
		const auto DisabledCode = Raw->GetPropertyValue(UIA_IsEnabledPropertyId, &DisabledValue);
		std::printf("ACTION_PLAIN_ENABLED_OPERANDS mode=%u attached=0 native=%d semantic=%d bridge=%d uia_hr=%08lx uia_type=%u uia_enabled=%d%c",
			static_cast<unsigned>(Mode.GetCreationMode()), IsWindowEnabled(Window), Button.GetEnabled(), DisabledView.Enabled,
			static_cast<unsigned long>(DisabledCode), DisabledValue.vt, DisabledValue.vt == VT_BOOL && DisabledValue.boolVal != VARIANT_FALSE, 10);
		CHECK(
			(IsWindowEnabled(Window) != FALSE) == (Mode.GetCreationMode() == TCreationMode::Design) && !Button.GetEnabled() && !DisabledView.Enabled);
		CHECK(DisabledCode == S_OK && DisabledValue.vt == VT_BOOL && DisabledValue.boolVal == VARIANT_FALSE);
		VariantClear(&DisabledValue);
		Button.Enabled = true;
		if (Mode.GetCreationMode() == TCreationMode::Runtime)
		{
			auto Caption = Button.StaticClass().PrepareEdit(Button, std::array{ TPropertyAssignment{ "Caption", std::wstring(L"&Cedar") } });
			Caption.Apply();
			auto Enabled = Button.StaticClass().PrepareEdit(Button, std::array{ TPropertyAssignment{ "Enabled", false } });
			Enabled.Apply();
			Check(L"Cedar", false);
			CHECK(Caption.WasPublished() && Enabled.WasPublished());
			auto Enable = Button.StaticClass().PrepareEdit(Button, std::array{ TPropertyAssignment{ "Enabled", true } });
			Enable.Apply();
		}
		else
		{
			Button.StaticClass().FindProperty("Caption")->Set(Button, std::wstring(L"&Cedar"));
			Button.StaticClass().FindProperty("Enabled")->Set(Button, false);
			Check(L"Cedar", false);
			Button.StaticClass().FindProperty("Enabled")->Set(Button, true);
		}
		Check(L"Cedar", true);
		Button.SetLocalHint(L"Plain installed hint");
		Check(L"Cedar", true);
		auto& Actions = Form->Create<TActionList>();
		Form->SetActionList(TComponentRef<TActionList>(Actions));
		auto& Action = Actions.Add();
		Action.Caption = L"&Bound";
		unsigned Updates = 0, Executions = 0;
		Action.GetOnUpdate().BindRuntime(*Form,
			[&](TComponent&)
			{
				++Updates;
			});
		Action.GetOnExecute().BindRuntime(*Form,
			[&](TComponent&)
			{
				++Executions;
			});
		const auto BaselineUpdates = Updates;
		TActionProjectionMessages BindingHook{ Raw.Get(), L"Cedar", [&]
			{
				Action.Caption = L"&Delta";
			} };
		BindingHook.Trigger = WM_SETTEXT;
		CHECK(SetWindowSubclass(Window, TActionProjectionMessages::Hook, 708, reinterpret_cast<DWORD_PTR>(&BindingHook)));
		if (Mode.GetCreationMode() == TCreationMode::Runtime)
		{
			auto Bind = Button.StaticClass().PrepareEdit(Button, std::array{ TPropertyAssignment{ "Action", TComponentRef<TComponent>(Action) } });
			Bind.Apply();
			CHECK(Bind.WasPublished());
		}
		else
			Button.SetAction(TComponentRef<TAction>(Action));
		CHECK(BindingHook.Reads == 1 && !BindingHook.Error);
		if (BindingHook.Error)
			std::rethrow_exception(BindingHook.Error);
		CHECK(RemoveWindowSubclass(Window, TActionProjectionMessages::Hook, 708));
		Check(L"Delta", true);
		Button.SetAction({});
		Check(L"Cedar", true);
		Button.Caption = L"&Elm";
		Check(L"Elm", true);
		TActionProjectionMessages LocalHook{ Raw.Get(), L"Elm", [&]
			{
				Button.Caption = L"&Newest";
			} };
		LocalHook.Trigger = WM_SETTEXT;
		CHECK(SetWindowSubclass(Window, TActionProjectionMessages::Hook, 709, reinterpret_cast<DWORD_PTR>(&LocalHook)));
		{
			TActionProjectionBoundary Boundary;
			Button.Caption = L"&Older";
		}
		CHECK(LocalHook.Reads == 1 && !LocalHook.Error && Button.GetLocalCaption() == L"&Newest");
		if (LocalHook.Error)
			std::rethrow_exception(LocalHook.Error);
		CHECK(RemoveWindowSubclass(Window, TActionProjectionMessages::Hook, 709));
		Check(L"Newest", true);
		if (Mode.GetCreationMode() == TCreationMode::Runtime)
		{
			TActionProjectionMessages PreparedHook{ Raw.Get(), L"Newest", [&]
				{
					Button.Caption = L"&Prepared newest";
				} };
			PreparedHook.Trigger = WM_SETTEXT;
			CHECK(SetWindowSubclass(Window, TActionProjectionMessages::Hook, 711, reinterpret_cast<DWORD_PTR>(&PreparedHook)));
			auto Edit = Button.StaticClass().PrepareEdit(Button, std::array{ TPropertyAssignment{ "Caption", std::wstring(L"&Prepared older") } });
			bool Superseded = false;
			try
			{
				Edit.Apply();
			}
			catch (const std::logic_error&)
			{
				Superseded = true;
			}
			CHECK(Superseded && Edit.WasPublished() && PreparedHook.Reads == 1 && !PreparedHook.Error);
			if (PreparedHook.Error)
				std::rethrow_exception(PreparedHook.Error);
			CHECK(RemoveWindowSubclass(Window, TActionProjectionMessages::Hook, 711));
			Check(L"Prepared newest", true);
			Button.Caption = L"&Newest";
			Check(L"Newest", true);
		}
		TActionProjectionMessages ActionHook{ Raw.Get(), L"Newest", [&]
			{
				Action.Caption = L"&Unrelated";
				Action.SetShortcut(TShortcut{ 'K', true });
			} };
		ActionHook.Trigger = WM_SETTEXT;
		CHECK(SetWindowSubclass(Window, TActionProjectionMessages::Hook, 710, reinterpret_cast<DWORD_PTR>(&ActionHook)));
		Button.Caption = L"&Final";
		CHECK(ActionHook.Reads == 1 && !ActionHook.Error && Button.GetLocalCaption() == L"&Final");
		if (ActionHook.Error)
			std::rethrow_exception(ActionHook.Error);
		CHECK(RemoveWindowSubclass(Window, TActionProjectionMessages::Hook, 710));
		Check(L"Final", true);
		TActionProjectionMessages EnabledHook{ Raw.Get(), L"Final", [&]
			{
				Button.Enabled = true;
			} };
		EnabledHook.Trigger = WM_ENABLE;
		CHECK(SetWindowSubclass(Window, TActionProjectionMessages::Hook, 712, reinterpret_cast<DWORD_PTR>(&EnabledHook)));
		Button.Enabled = false;
		const bool Runtime = Mode.GetCreationMode() == TCreationMode::Runtime;
		const auto EnabledView = Detail::NativeAccessibleButtonRead(Button);
		VARIANT EnabledValue{};
		const auto EnabledCode = Raw->GetPropertyValue(UIA_IsEnabledPropertyId, &EnabledValue);
		std::printf(
			"ACTION_PLAIN_ENABLE_BOUNDARY mode=%u reads=%u error=%d local=%d semantic=%d installed=%d native=%d uia_hr=%08lx uia_type=%u uia_enabled=%d%c",
			static_cast<unsigned>(Mode.GetCreationMode()), EnabledHook.Reads, static_cast<bool>(EnabledHook.Error), Button.GetLocalEnabled(),
			Button.GetEnabled(), EnabledView.Enabled, IsWindowEnabled(Window), static_cast<unsigned long>(EnabledCode), EnabledValue.vt,
			EnabledValue.vt == VT_BOOL && EnabledValue.boolVal != VARIANT_FALSE, 10);
		CHECK(EnabledHook.Reads == (Runtime ? 1u : 0u) && !EnabledHook.Error && Button.GetLocalEnabled() == Runtime && IsWindowEnabled(Window));
		CHECK(EnabledCode == S_OK && EnabledValue.vt == VT_BOOL && (EnabledValue.boolVal != VARIANT_FALSE) == Runtime);
		VariantClear(&EnabledValue);
		if (EnabledHook.Error)
			std::rethrow_exception(EnabledHook.Error);
		CHECK(RemoveWindowSubclass(Window, TActionProjectionMessages::Hook, 712));
		Check(L"Final", Runtime);
		if (!Runtime)
		{
			TActionProjectionMessages DesignEnabledHook{ Raw.Get(), L"Final", [&]
				{
					Button.Enabled = true;
				} };
			DesignEnabledHook.Trigger = WM_SETTEXT;
			CHECK(SetWindowSubclass(Window, TActionProjectionMessages::Hook, 713, reinterpret_cast<DWORD_PTR>(&DesignEnabledHook)));
			{
				TActionProjectionBoundary Boundary;
				Button.Caption = L"&Design enable";
			}
			const auto DesignView = Detail::NativeAccessibleButtonRead(Button);
			std::printf("ACTION_PLAIN_DESIGN_ENABLE_REENTRY reads=%u error=%d local=%d semantic=%d installed=%d native=%d caption=%ls%c",
				DesignEnabledHook.Reads, static_cast<bool>(DesignEnabledHook.Error), Button.GetLocalEnabled(), Button.GetEnabled(),
				DesignView.Enabled, IsWindowEnabled(Window), DesignView.Caption.data(), 10);
			CHECK(DesignEnabledHook.Reads == 1 && !DesignEnabledHook.Error && Button.GetLocalEnabled() && IsWindowEnabled(Window));
			if (DesignEnabledHook.Error)
				std::rethrow_exception(DesignEnabledHook.Error);
			CHECK(RemoveWindowSubclass(Window, TActionProjectionMessages::Hook, 713));
			Check(L"Design enable", true);
			Button.Caption = L"&Final";
			Check(L"Final", true);
		}
		std::printf("ACTION_PLAIN_ENABLE_ROUTE mode=%u native_enable_reentry=%u native_caption_reentry=%u quiet_design_enable=%u%c",
			static_cast<unsigned>(Mode.GetCreationMode()), Runtime ? 1u : 0u, Runtime ? 0u : 1u, Runtime ? 0u : 1u, 10);
		CHECK(Updates == BaselineUpdates && !Executions && !F.App().GetLastException() && !F.App().GetLastDeferredFailure());
		Button.RecreateHandle();
		CHECK(Detail::TFormTestAccess::NativeWindowGeneration(Button) > Generation);
		Window = Button.GetHandle();
		Generation = Detail::TFormTestAccess::NativeWindowGeneration(Button);
		Raw = NativeAccessibleRaw(Button);
		Legacy.Reset();
		CHECK(Raw.As(&Legacy) == S_OK && Legacy);
		Check(L"Final", true);
		std::printf(
			"ACCESSIBILITY_ACTION_PLAIN_BUTTON mode=%u record_bytes=%zu embedded_state=1 extra_heap_blocks=0 direct=1 prepared=%d metadata=%d first_bind=1 unbind_local=1 hint=1 reentrant_prior=1 latest_local=1 prepared_supersession=%d enabled_reentry=1 shortcut_reentry=1 recreate=1 setter_onupdate=0%c",
			static_cast<unsigned>(Mode.GetCreationMode()), sizeof(Detail::TButtonInstalledView),
			Mode.GetCreationMode() == TCreationMode::Runtime ? 1 : 0, Mode.GetCreationMode() == TCreationMode::Design ? 1 : 0,
			Mode.GetCreationMode() == TCreationMode::Runtime ? 1 : 0, 10);
		Form.reset();
	}
}

struct TSelectiveActionMessages
{
	UINT Changed = 0;
	unsigned State = 0, OtherState = 0, Added = 0, Deleted = 0, Images = 0, ButtonValues = 0, HotSets = 0;

	void Reset()
	{
		State = OtherState = Added = Deleted = Images = ButtonValues = HotSets = 0;
	}

	bool Empty() const
	{
		return !State && !OtherState && !Added && !Deleted && !Images && !ButtonValues && !HotSets;
	}

	static LRESULT CALLBACK Hook(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR Data)
	{
		auto& S = *reinterpret_cast<TSelectiveActionMessages*>(Data);
		if (Message == TB_SETHOTITEM)
			++S.HotSets;
		if (Message == TB_SETSTATE)
		{
			++S.State;
			if (W != S.Changed)
				++S.OtherState;
		}
		if (Message == TB_ADDBUTTONSW)
			++S.Added;
		if (Message == TB_DELETEBUTTON)
			++S.Deleted;
		if (Message == TB_SETIMAGELIST)
			++S.Images;
		if (Message == WM_SETTEXT || Message == WM_ENABLE || Message == BCM_SETIMAGELIST)
			++S.ButtonValues;
		return DefSubclassProc(Window, Message, W, L);
	}
};

void ActionProjectionSelectiveOwners()
{
	for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
	{
		struct TSelectiveActionTag
		{
		};

		TNativeFixtureLease<TSelectiveActionTag> F;
		auto Form = MakeComponent<TForm>(TConstructionContext(F.Ui(), Mode));
		Form->Visible = false;
		auto& Actions = Form->Create<TActionList>();
		Form->SetActionList(TComponentRef<TActionList>(Actions));
		auto& Changed = Actions.Add();
		Changed.Caption = L"Changed";
		auto& Other = Actions.Add();
		Other.Caption = L"Other";
		unsigned Updates = 0, Executions = 0, OtherAvailability = 0;
		for (auto* Action : { &Changed, &Other })
		{
			Action->GetOnUpdate().BindRuntime(*Form,
				[&](TComponent&)
				{
					++Updates;
				});
			Action->GetOnExecute().BindRuntime(*Form,
				[&](TComponent&)
				{
					++Executions;
				});
		}
		auto& Button = Form->Create<TButton>();
		Button.Parent = Form.get();
		Button.SetAction(TComponentRef<TAction>(Changed));
		auto& OtherButton = Form->Create<TButton>();
		OtherButton.Parent = Form.get();
		OtherButton.SetAction(TComponentRef<TAction>(Other));
		auto& Bar = Form->Create<TToolBar>();
		Bar.Parent = Form.get();
		Bar.SetShowCaptions(true);
		auto& Item = Bar.AddItem(TToolBarButtonStyle::Check);
		Item.SetAction(TComponentRef<TAction>(Changed));
		auto& EqualItem = Bar.AddItem(TToolBarButtonStyle::Push);
		EqualItem.SetAction(TComponentRef<TAction>(Other));
		auto& OtherBar = Form->Create<TToolBar>();
		OtherBar.Parent = Form.get();
		OtherBar.SetTabStop(true);
		OtherBar.SetShowCaptions(true);
		OtherBar.AddItem(TToolBarButtonStyle::Push).SetAction(TComponentRef<TAction>(Other));
		OtherBar.SetActionAvailability(
			[&](const TAction&)
			{
				++OtherAvailability;
				return true;
			});
		RealizeHost(*Form, TDesktopPolicy::Hidden);
		auto OtherRaw = NativeAccessibleRaw(OtherBar), OtherButtonRaw = NativeAccessibleRaw(OtherButton);
		CHECK(OtherRaw && OtherButtonRaw);
		const auto OtherWindow = OtherBar.GetHandle(), OtherButtonWindow = OtherButton.GetHandle();
		const auto OtherCounters = Detail::TBarTestAccess::Counters(OtherBar);
		const auto InitialUpdates = Updates, InitialAvailability = OtherAvailability;
		const auto EqualId = EqualItem.GetNativeCommandId();
		const auto EqualState = SendMessageW(Bar.GetHandle(), TB_GETSTATE, EqualId, 0);
		CHECK(EqualState != -1);
		TSelectiveActionMessages ChangedMessages{ Item.GetNativeCommandId() }, OtherMessages, ButtonMessages;
		CHECK(SetWindowSubclass(Bar.GetHandle(), TSelectiveActionMessages::Hook, 713, reinterpret_cast<DWORD_PTR>(&ChangedMessages)));
		CHECK(SetWindowSubclass(OtherWindow, TSelectiveActionMessages::Hook, 713, reinterpret_cast<DWORD_PTR>(&OtherMessages)));
		CHECK(SetWindowSubclass(OtherButtonWindow, TSelectiveActionMessages::Hook, 713, reinterpret_cast<DWORD_PTR>(&ButtonMessages)));
		{
			TAccessiblePublicationTrace Trace(
				OtherWindow, OtherButtonWindow,
				+[](const Detail::TNativeAccessibilityTestAccess::TObservation& O) noexcept
				{
					return std::string_view(O.Event) == "semantic-comparison";
				});
			const auto BarNative = Detail::TFormTestAccess::NativeWindowGeneration(OtherBar);
			const auto ButtonNative = Detail::TFormTestAccess::NativeWindowGeneration(OtherButton);
			const auto BarProperties = Detail::TNativeAccessibilityTestAccess::PropertyChanges(OtherBar);
			const auto ButtonProperties = Detail::TNativeAccessibilityTestAccess::PropertyChanges(OtherButton);
			const auto MenuBefore = Detail::TCommandTestAccess::MenuPresentations();
			{
				TActionProjectionBoundary Boundary;
				Changed.Enabled = false;
			}
			const auto MenuAfter = Detail::TCommandTestAccess::MenuPresentations();
			std::printf(
				"ACTION_SELECTIVE_OPERANDS mode=%u state=%u other_state=%u added=%u deleted=%u images=%u unrelated_empty=%d button_empty=%d availability_before=%u availability_after=%u comparisons=%zu menu_writes=%llu menu_equal=%llu%c",
				static_cast<unsigned>(Mode.GetCreationMode()), ChangedMessages.State, ChangedMessages.OtherState, ChangedMessages.Added,
				ChangedMessages.Deleted, ChangedMessages.Images, OtherMessages.Empty(), ButtonMessages.Empty(), InitialAvailability,
				OtherAvailability, Trace.Entries().size(), static_cast<unsigned long long>(MenuAfter.Writes - MenuBefore.Writes),
				static_cast<unsigned long long>(MenuAfter.Equal - MenuBefore.Equal), 10);
			CHECK(ChangedMessages.State == 1 && !ChangedMessages.OtherState && !ChangedMessages.Added && !ChangedMessages.Deleted &&
				!ChangedMessages.Images);
			CHECK(OtherMessages.Empty() && ButtonMessages.Empty() && OtherAvailability == InitialAvailability);
			unsigned BarComparisons = 0, ButtonComparisons = 0;
			for (const auto& Entry : Trace.Entries())
			{
				const bool IsBar = Entry.Window == OtherWindow;
				std::printf(
					"ACTION_SELECTIVE_DEPENDENCY mode=%u hwnd=%p bar_hwnd=%p button_hwnd=%p presentation=%llu native_before=%llu native_after=%llu%c",
					static_cast<unsigned>(Mode.GetCreationMode()), Entry.Window, OtherWindow, OtherButtonWindow,
					static_cast<unsigned long long>(Entry.Presentation), static_cast<unsigned long long>(IsBar ? BarNative : ButtonNative),
					static_cast<unsigned long long>(IsBar ? Detail::TFormTestAccess::NativeWindowGeneration(OtherBar)
														  : Detail::TFormTestAccess::NativeWindowGeneration(OtherButton)),
					10);
				CHECK(Entry.Presentation != 0);
				if (IsBar)
					++BarComparisons;
				else
				{
					CHECK(Entry.Window == OtherButtonWindow);
					++ButtonComparisons;
				}
			}
			const unsigned ExpectedComparisons = Mode.GetCreationMode() == TCreationMode::Runtime ? 1u : 0u;
			CHECK(BarComparisons == ExpectedComparisons && ButtonComparisons == ExpectedComparisons);
			CHECK(Detail::TFormTestAccess::NativeWindowGeneration(OtherBar) == BarNative &&
				Detail::TFormTestAccess::NativeWindowGeneration(OtherButton) == ButtonNative);
			CHECK(Detail::TNativeAccessibilityTestAccess::PropertyChanges(OtherBar) == BarProperties &&
				Detail::TNativeAccessibilityTestAccess::PropertyChanges(OtherButton) == ButtonProperties);
			auto OtherItem = ToolbarChild(*OtherRaw.Get(), 0);
			ToolbarText(*OtherItem.Get(), UIA_NamePropertyId, L"Other");
			ToolbarText(*OtherButtonRaw.Get(), UIA_NamePropertyId, L"Other");
			ActionProjectionBoolean(*OtherItem.Get(), UIA_IsEnabledPropertyId, true);
			ActionProjectionBoolean(*OtherButtonRaw.Get(), UIA_IsEnabledPropertyId, true);
			CHECK(MenuAfter.Writes == MenuBefore.Writes);
			CHECK(MenuAfter.Equal == MenuBefore.Equal);
			const auto AfterCounters = Detail::TBarTestAccess::Counters(OtherBar);
			CHECK(AfterCounters.Generation == OtherCounters.Generation && AfterCounters.Meaning == OtherCounters.Meaning);
			CHECK(OtherBar.GetHandle() == OtherWindow && OtherButton.GetHandle() == OtherButtonWindow);
			CHECK(SendMessageW(Bar.GetHandle(), TB_GETSTATE, EqualId, 0) == EqualState);
			const auto State = SendMessageW(Bar.GetHandle(), TB_GETSTATE, Item.GetNativeCommandId(), 0);
			CHECK(State != -1 && !(State & TBSTATE_ENABLED));
			CHECK(Updates == InitialUpdates && !Executions);
			const auto PostChangeComparisons = Trace.Entries().size();
			ChangedMessages.Reset();
			Changed.Enabled = false;
			CHECK(ChangedMessages.Empty() && OtherMessages.Empty() && ButtonMessages.Empty() && Trace.Entries().size() == PostChangeComparisons);
			CHECK(Detail::TNativeAccessibilityTestAccess::PropertyChanges(OtherBar) == BarProperties &&
				Detail::TNativeAccessibilityTestAccess::PropertyChanges(OtherButton) == ButtonProperties);
		}
		auto& Menu = Form->Create<TMainMenu>();
		auto& Heading = Menu.AddItem(TMenuItemKind::Submenu);
		Heading.Caption = L"Commands";
		Heading.AddItem(TMenuItemKind::Command).SetAction(TComponentRef<TAction>(Changed));
		Heading.AddItem(TMenuItemKind::Command).SetAction(TComponentRef<TAction>(Other));
		Form->SetMainMenu(TComponentRef<TMainMenu>(Menu));
		auto& Popup = Form->Create<TContextMenu>();
		Popup.AddItem(TMenuItemKind::Command).SetAction(TComponentRef<TAction>(Other));
		Form->SetContextMenu(TComponentRef<TContextMenu>(Popup));
		if (Mode.GetCreationMode() == TCreationMode::Runtime)
			Actions.Update();
		const auto MenuUpdates = Updates, MenuAvailability = OtherAvailability;
		const auto PopupNativeCounts = Detail::TCommandTestAccess::Counts();
		const auto NativeMenu = Menu.GetHandle();
		const auto CheckPopup = [&]
		{
			const auto Counts = Detail::TCommandTestAccess::Counts();
			CHECK(Form->GetContextMenu().Get() == &Popup && !Popup.GetHandle());
			CHECK(Menu.GetHandle() == NativeMenu && ::GetMenu(Form->GetHandle()) == NativeMenu);
			CHECK(Counts.MenusCreated == PopupNativeCounts.MenusCreated && Counts.MenusDestroyed == PopupNativeCounts.MenusDestroyed);
		};
		CheckPopup();
		ChangedMessages.Reset();
		OtherMessages.Reset();
		ButtonMessages.Reset();
		const auto EnabledBefore = Detail::TCommandTestAccess::MenuPresentations();
		Changed.Enabled = true;
		const auto EnabledAfter = Detail::TCommandTestAccess::MenuPresentations();
		CHECK(ChangedMessages.State == 1 && !ChangedMessages.OtherState && !ChangedMessages.Added && !ChangedMessages.Deleted &&
			!ChangedMessages.Images);
		CHECK(OtherMessages.Empty() && ButtonMessages.Empty() && OtherAvailability == MenuAvailability);
		CHECK(EnabledAfter.Writes - EnabledBefore.Writes == (Mode.GetCreationMode() == TCreationMode::Runtime ? 1u : 0u));
		CHECK(EnabledAfter.Equal == EnabledBefore.Equal);
		CheckPopup();
		ChangedMessages.Reset();
		const auto CaptionBefore = Detail::TCommandTestAccess::MenuPresentations();
		Changed.Caption = L"Updated changed";
		const auto CaptionAfter = Detail::TCommandTestAccess::MenuPresentations();
		CHECK(ChangedMessages.Deleted == 2 && ChangedMessages.Added == 1 && !ChangedMessages.State);
		CHECK(OtherMessages.Empty() && ButtonMessages.Empty() && OtherAvailability == MenuAvailability);
		CHECK(CaptionAfter.Writes - CaptionBefore.Writes == (Mode.GetCreationMode() == TCreationMode::Runtime ? 1u : 0u));
		CHECK(CaptionAfter.Equal == CaptionBefore.Equal);
		CheckPopup();
		ChangedMessages.Reset();
		const auto HintBefore = Detail::TCommandTestAccess::MenuPresentations();
		Changed.Hint = L"Updated hint";
		const auto HintAfter = Detail::TCommandTestAccess::MenuPresentations();
		CHECK(ChangedMessages.Empty() && OtherMessages.Empty() && ButtonMessages.Empty() && OtherAvailability == MenuAvailability);
		CHECK(HintAfter.Writes == HintBefore.Writes && HintAfter.Frames == HintBefore.Frames && HintAfter.Draws == HintBefore.Draws);
		CheckPopup();
		ToolbarText(*OtherButtonRaw.Get(), UIA_NamePropertyId, L"Other");
		CHECK(Updates == MenuUpdates && !Executions && !F.App().GetLastException() && !F.App().GetLastDeferredFailure());
		auto Root = NativeAccessibleRaw(Bar);
		auto Held = ToolbarChild(*Root.Get(), 0);
		TActionProjectionMessages Nested{ Held.Get(), L"Updated changed", [&]
			{
				Other.Enabled = false;
			} };
		Nested.Trigger = TB_DELETEBUTTON;
		CHECK(SetWindowSubclass(Bar.GetHandle(), TActionProjectionMessages::Hook, 714, reinterpret_cast<DWORD_PTR>(&Nested)));
		ChangedMessages.Reset();
		OtherMessages.Reset();
		ButtonMessages.Reset();
		Changed.Caption = L"Nested source";
		CHECK(Nested.Reads == 1 && !Nested.Error);
		if (Nested.Error)
			std::rethrow_exception(Nested.Error);
		CHECK(Changed.GetCaption() == L"Nested source" && !Other.GetEnabled());
		ToolbarText(*Held.Get(), UIA_NamePropertyId, L"Nested source");
		CHECK(OtherMessages.State == 1 && !OtherMessages.Added && !OtherMessages.Deleted && !OtherMessages.Images);
		const auto OtherState = SendMessageW(OtherWindow, TB_GETSTATE, OtherBar.GetItem(0).GetNativeCommandId(), 0);
		CHECK(OtherState != -1 && !(OtherState & TBSTATE_ENABLED));
		CHECK(Updates == MenuUpdates && !Executions && !F.App().GetLastException() && !F.App().GetLastDeferredFailure());
		CHECK(RemoveWindowSubclass(Bar.GetHandle(), TActionProjectionMessages::Hook, 714));
		CheckPopup();
		CHECK(RemoveWindowSubclass(Bar.GetHandle(), TSelectiveActionMessages::Hook, 713));
		CHECK(RemoveWindowSubclass(OtherWindow, TSelectiveActionMessages::Hook, 713));
		CHECK(RemoveWindowSubclass(OtherButtonWindow, TSelectiveActionMessages::Hook, 713));
		std::printf(
			"ACCESSIBILITY_ACTION_SELECTIVE mode=%u unrelated_owner_work=0 equal_state_writes=0 changed_state_writes=1 changed_menu_rows=%u caption_full_path=1 authoritative_input_unchanged=1 popup_unbound_quiet=1%c",
			static_cast<unsigned>(Mode.GetCreationMode()), Mode.GetCreationMode() == TCreationMode::Runtime ? 1 : 0, 10);
		Form.reset();
	}
}

void ActionProjectionToolbarTransientState()
{
	struct TToolbarTransientTag
	{
	};

	TNativeFixtureLease<TToolbarTransientTag> F;
	auto& Form = *F.Host();
	auto& Actions = Form.Create<TActionList>();
	Form.SetActionList(TComponentRef<TActionList>(Actions));
	auto& Action = Actions.Add();
	Action.SetCaption(L"&Alpha");
	Action.SetChecked(true);
	unsigned Executions = 0, HotChanges = 0;
	Action.GetOnExecute().BindRuntime(Form,
		[&](TComponent&)
		{
			++Executions;
		});
	auto& Bar = Form.Create<TToolBar>();
	Bar.Parent = &Form;
	Bar.SetShowCaptions(true);
	auto& Item = Bar.AddItem(TToolBarButtonStyle::Check);
	Item.SetAction(TComponentRef<TAction>(Action));
	Bar.AddItem(TToolBarButtonStyle::Push).SetLocalCaption(L"Other");
	Bar.GetOnHotItemChange().BindRuntime(Form,
		[&](TComponent&)
		{
			++HotChanges;
		});
	RealizeHost(Form, TDesktopPolicy::Hidden);
	Actions.Update();
	const auto Window = Bar.GetHandle();
	auto Raw = NativeAccessibleRaw(Bar), Held = ToolbarChild(*Raw.Get(), 0);
	const auto Members = Detail::TToolbarAccessibilityAccess::Capture(Bar).Members;
	const auto Command = Item.GetNativeCommandId();
	TSelectiveActionMessages Messages;
	CHECK(SetWindowSubclass(Window, TSelectiveActionMessages::Hook, 714, reinterpret_cast<DWORD_PTR>(&Messages)));
	NativeSendMessage(Window, TB_SETHOTITEM, 0, 0);
	CHECK(NativeSendMessage(Window, TB_PRESSBUTTON, Command, TRUE) != 0);
	CHECK(NativeSendMessage(Window, TB_GETSTATE, Command, 0) & TBSTATE_PRESSED);
	const auto OldHot = NativeSendMessage(Window, TB_GETHOTITEM, 0, 0);
	CHECK(OldHot == 0);
	Messages.Reset();
	HotChanges = 0;
	const auto Before = Detail::TBarTestAccess::Counters(Bar);
	const TDesktopBoundary Desktop("toolbar-display-transient", static_cast<int>(Form.GetMode()));
	Action.SetCaption(L"&Another");
	const auto After = Detail::TBarTestAccess::Counters(Bar);
	const auto Hot = NativeSendMessage(Window, TB_GETHOTITEM, 0, 0), State = NativeSendMessage(Window, TB_GETSTATE, Command, 0);
	CHECK(Messages.Deleted == 2 && Messages.Added == 1 && !Messages.HotSets && !(State & TBSTATE_PRESSED) && (State & TBSTATE_CHECKED));
	CHECK(HotChanges == (Hot == OldHot ? 0u : 1u));
	CHECK(Bar.GetHotItem() == (Hot < 0 ? std::optional<std::size_t>{} : std::optional<std::size_t>{ static_cast<std::size_t>(Hot) }));
	CHECK(After.Generation > Before.Generation && After.Meaning == Before.Meaning && After.CommandMeaning == Before.CommandMeaning);
	CHECK(Bar.GetHandle() == Window && Item.GetNativeCommandId() == Command && Detail::TToolbarAccessibilityAccess::Capture(Bar).Members == Members);
	ToolbarText(*Held.Get(), UIA_NamePropertyId, L"Another");
	CHECK(Action.GetChecked() && !Executions);
	CHECK(Desktop.Unchanged());
	CHECK(RemoveWindowSubclass(Window, TSelectiveActionMessages::Hook, 714) && !F.App().GetLastException() && !F.App().GetLastDeferredFailure());
	std::puts("TOOLBAR_DISPLAY_TRANSIENT full_recreate=1 checked=1 pressed=0 hot_native=1 coalesced=1 input_same=1 no_focus_capture=1");
}

void ActionProjectionSemanticRequests()
{
	for (unsigned Family = 0; Family < 2; ++Family)
		for (unsigned Change = 0; Change < 4; ++Change)
		{
			struct TRequestMeaningTag
			{
			};

			TNativeFixtureLease<TRequestMeaningTag> F;
			auto& Form = *F.Host();
			auto& Actions = Form.Create<TActionList>();
			Form.SetActionList(TComponentRef<TActionList>(Actions));
			auto& Action = Actions.Add();
			Action.SetCaption(L"Before");
			auto& Button = Form.Create<TButton>();
			Button.Parent = &Form;
			Button.SetAction(TComponentRef<TAction>(Action));
			auto& Bar = Form.Create<TToolBar>();
			Bar.Parent = &Form;
			Bar.SetShowCaptions(true);
			auto& Item = Bar.AddItem(TToolBarButtonStyle::Push);
			Item.SetAction(TComponentRef<TAction>(Action));
			unsigned Executions = 0, Updates = 0;
			Action.GetOnExecute().BindRuntime(Form,
				[&](TComponent&)
				{
					++Executions;
				});
			RealizeHost(Form, TDesktopPolicy::Hidden);
			Actions.Update();
			Action.GetOnUpdate().BindRuntime(Form,
				[&](TComponent&)
				{
					++Updates;
					if (Change == 0)
						Action.SetCaption(L"Changed");
					else if (Change == 1)
						Action.SetHint(L"Changed hint");
					else if (Change == 2)
					{
						Action.SetCaption(L"&Changed");
						Action.SetCaption(L"Before");
					}
					else
					{
						Action.SetEnabled(false);
						Action.SetEnabled(true);
					}
				});
			if (Family == 0)
				NativeSendMessage(Button.GetHandle(), BM_CLICK, 0, 0);
			else
				Detail::TToolbarAccessibilityAccess::Execute(Bar, Item, TAccessibleOperation::Invoke);
			CHECK(Updates == 1 && Executions == (Change < 2 ? 1u : 0u));
			CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
		}
	std::puts("ACTION_REQUEST_INPUT_MEANING families=2 cases=8 display_inside_update_preserved=1 semantic_aba_refused=1");
}

void ActionProjectionScopedMenuQueue()
{
	for (const bool Local : { false, true })
	{
		const bool Prepared = !Local;
		const unsigned Change = Local ? 1u : 2u;

		struct TScopedMenuQueueTag
		{
		};

		TNativeFixtureLease<TScopedMenuQueueTag> F;
		auto& Form = *F.Host();
		auto& Actions = Form.Create<TActionList>();
		Form.SetActionList(TComponentRef<TActionList>(Actions));
		auto& Action = Actions.Add();
		Action.Caption = L"&Alpha";
		auto& Other = Actions.Add();
		Other.Caption = L"Other";
		auto& Button = Form.Create<TButton>();
		Button.Parent = &Form;
		Button.SetAction(TComponentRef<TAction>(Action));
		auto& Bar = Form.Create<TToolBar>();
		Bar.Parent = &Form;
		Bar.SetShowCaptions(true);
		Bar.AddItem(TToolBarButtonStyle::Push).SetAction(TComponentRef<TAction>(Action));
		auto& Menu = Form.Create<TMainMenu>();
		auto& Item = Menu.AddItem(TMenuItemKind::Command);
		if (Local)
			Item.SetCaption(L"&Alpha");
		else
			Item.SetAction(TComponentRef<TAction>(Action));
		auto& Independent = Menu.AddItem(TMenuItemKind::Command);
		Independent.SetAction(TComponentRef<TAction>(Other));
		Form.SetMainMenu(TComponentRef<TMainMenu>(Menu));
		unsigned Calls = 0, OtherCalls = 0, Updates = 0;
		Action.GetOnExecute().BindRuntime(Form,
			[&](TComponent&)
			{
				++Calls;
			});
		Other.GetOnExecute().BindRuntime(Form,
			[&](TComponent&)
			{
				++OtherCalls;
			});
		if (Local)
			Item.GetOnClick().BindRuntime(Form,
				[&](TComponent&)
				{
					++Calls;
				});
		Action.GetOnUpdate().BindRuntime(Form,
			[&](TComponent&)
			{
				++Updates;
			});
		Other.GetOnUpdate().BindRuntime(Form,
			[&](TComponent&)
			{
				++Updates;
			});
		RealizeHost(Form, TDesktopPolicy::Hidden);
		const auto Id = Item.GetNativeCommandId(), OtherId = Independent.GetNativeCommandId();
		const auto Epoch = Detail::TCommandTestAccess::ObservePending(Form).Epoch;
		const auto ButtonBefore = Detail::TFormTestAccess::NativeInputGeneration(Button),
				   BarBefore = Detail::TFormTestAccess::NativeInputGeneration(Bar);
		const auto OldUpdates = Updates;
		CHECK(Id && OtherId && Id != OtherId);
		CHECK(PostMessageW(Form.GetHandle(), WM_COMMAND, Id, 0));
		CHECK(PostMessageW(Form.GetHandle(), WM_COMMAND, OtherId, 0));
		auto& Target = Local ? static_cast<TComponent&>(Item) : static_cast<TComponent&>(Action);
		const auto Enabled = [&](bool Value)
		{
			if (Prepared)
			{
				auto Edit = GetBuiltinFormComponents()->Describe(Target).PrepareEdit(Target, std::array{ TPropertyAssignment{ "Enabled", Value } });
				Edit.Apply();
				CHECK(Edit.WasPublished());
			}
			else if (Local)
				Item.SetEnabled(Value);
			else
				Action.SetEnabled(Value);
		};
		if (Change == 1)
		{
			if (Prepared)
			{
				auto Edit = GetBuiltinFormComponents()->Describe(Target).PrepareEdit(
					Target, std::array{ TPropertyAssignment{ "Caption", std::wstring(L"&Beta") } });
				Edit.Apply();
				CHECK(Edit.WasPublished());
			}
			else if (Local)
				Item.SetCaption(L"&Beta");
			else
				Action.SetCaption(L"&Beta");
		}
		else
		{
			Enabled(false);
			if (Change == 2)
				Enabled(true);
		}
		const auto After = Detail::TCommandTestAccess::ObservePending(Form);
		const auto ButtonAfter = Detail::TFormTestAccess::NativeInputGeneration(Button),
				   BarAfter = Detail::TFormTestAccess::NativeInputGeneration(Bar);
		CHECK(After.Epoch == Epoch && Item.GetNativeCommandId() == Id && Independent.GetNativeCommandId() == OtherId);
		CHECK(Updates == OldUpdates && !Calls && !OtherCalls);
		CHECK(Local ? (ButtonAfter == ButtonBefore && BarAfter == BarBefore) : (ButtonAfter > ButtonBefore && BarAfter > BarBefore));
		TPumpNoop Noop;
		CHECK(SetWindowSubclass(Form.GetHandle(), TPumpNoop::Message, 0x7E4, reinterpret_cast<DWORD_PTR>(&Noop)));
		TPumpAccess::WithPump(
			Form,
			+[](TForm& Root, Detail::TPumpFrame& Pump, void* Data)
			{
				auto& N = *static_cast<TPumpNoop*>(Data);
				int Quit = 0;
				CHECK(PostMessageW(Root.GetHandle(), TPumpNoop::MessageId, 0x12345, 0x45678));
				while (!N.Calls)
					CHECK(TPumpAccess::PumpStep(Root, Pump, Quit));
			},
			&Noop);
		CHECK(RemoveWindowSubclass(Form.GetHandle(), TPumpNoop::Message, 0x7E4));
		std::printf("ACTION_SCOPED_MENU local=%d prepared=%d change=%u epoch=%llu/%llu button=%llu/%llu bar=%llu/%llu calls=%u other=%u%c", Local,
			Prepared, Change, Epoch, After.Epoch, ButtonBefore, ButtonAfter, BarBefore, BarAfter, Calls, OtherCalls, 10);
		CHECK(Calls == (Change == 0 ? 0u : 1u) && OtherCalls == 1 && !F.App().GetLastException() && !F.App().GetLastDeferredFailure());
	}
}

#include "accessibility_action_owner_order_tests.inc"

void AccessibilityActionProjection()
{
	using Microsoft::WRL::ComPtr;
	using Access = Detail::TNativeAccessibilityTestAccess;
	for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
	{
		struct TActionProjectionTag
		{
		};

		TNativeFixtureLease<TActionProjectionTag> F;
		auto Form = MakeComponent<TForm>(TConstructionContext(F.Ui(), Mode));
		Form->Visible = false;
		Form->SetGeometry(TFormGeometry{ { 0, 0 }, { 640, 400 } });
		auto& Actions = Form->Create<TActionList>();
		Form->SetActionList(TComponentRef<TActionList>(Actions));
		auto& Action = Actions.Add();
		Action.Caption = L"&Alpha";
		auto& CheckAction = Actions.Add();
		CheckAction.Caption = L"Check";
		auto& Button = Form->Create<TButton>();
		Button.Parent = Form.get();
		Button.SetAction(TComponentRef<TAction>(Action));
		Button.SetGeometry(TChildGeometry{ { 0, 60 }, 120, 24 });
		auto& Bar = Form->Create<TToolBar>();
		Bar.Parent = Form.get();
		Bar.SetShowCaptions(true);
		auto& Push = Bar.AddItem(TToolBarButtonStyle::Push);
		Push.SetAction(TComponentRef<TAction>(Action));
		auto& Check = Bar.AddItem(TToolBarButtonStyle::Check);
		Check.SetAction(TComponentRef<TAction>(CheckAction));
		auto& Status = Form->Create<TStatusBar>();
		Status.Parent = Form.get();
		Status.SetPanels(std::array{ TStatusBarPanel{ L"Unrelated", 120 } });
		auto& Menu = Form->Create<TMainMenu>();
		auto& MenuItem = Menu.AddItem(TMenuItemKind::Command);
		MenuItem.SetAction(TComponentRef<TAction>(Action));
		Form->SetMainMenu(TComponentRef<TMainMenu>(Menu));
		unsigned Updates = 0, Executions = 0;
		bool ChangeOnExecute = false;
		Action.GetOnUpdate().BindRuntime(*Form,
			[&](TComponent&)
			{
				++Updates;
				CHECK(Access::ComDepth() == 0);
			});
		Action.GetOnExecute().BindRuntime(*Form,
			[&](TComponent&)
			{
				++Executions;
				CHECK(Access::ComDepth() == 0);
				if (ChangeOnExecute)
					Action.Caption = L"&Birch";
			});
		RealizeHost(*Form, TDesktopPolicy::Hidden);
		auto B = NativeAccessibleRaw(Button), Root = NativeAccessibleRaw(Bar), P = ToolbarChild(*Root.Get(), 0), C = ToolbarChild(*Root.Get(), 1);
		auto S = NativeAccessibleRaw(Status), Slot = ToolbarChild(*S.Get(), 0);
		ComPtr<IRawElementProviderFragment> PF, BF;
		CHECK(P.As(&PF) == S_OK && B.As(&BF) == S_OK);
		const auto PushId = AccessibleItemRuntime(*PF.Get());
		const auto ButtonNativeGeneration = Detail::TFormTestAccess::NativeWindowGeneration(Button);
		const auto ButtonWindow = Button.GetHandle(), BarWindow = Bar.GetHandle(), StatusWindow = Status.GetHandle();
		TActionProjectionMessages StatusMessages;
		CHECK(SetWindowSubclass(StatusWindow, TActionProjectionMessages::Hook, 702, reinterpret_cast<DWORD_PTR>(&StatusMessages)));
		ToolbarText(*B.Get(), UIA_NamePropertyId, L"Alpha");
		ToolbarText(*P.Get(), UIA_NamePropertyId, L"Alpha");
		ToolbarText(*Slot.Get(), UIA_NamePropertyId, L"Unrelated");
		std::unique_ptr<TAccessibilityEventClient> Client;
		std::vector<int> Runtime, CheckRuntime;
		std::vector<TAccessibleClientExpectedEvent> Properties, Invocations;
		const std::array<EVENTID, 1> Events{ UIA_Invoke_InvokedEventId };
		const std::array<PROPERTYID, 2> Extra{ UIA_IsEnabledPropertyId, UIA_ToggleToggleStatePropertyId };
		Client = std::make_unique<TAccessibilityEventClient>(BarWindow, false, nullptr, Events, Extra);
		CHECK(Client->Code == S_OK);
		Runtime = Client->FirstChildRuntime();
		CHECK(Client->Code == S_OK && !Runtime.empty());
		CheckRuntime = Client->ChildRuntime(1);
		CHECK(Client->Code == S_OK && !CheckRuntime.empty());
		const auto ButtonIdentity = [&](const char* Phase)
		{
			const auto BeforeQueryUpdates = Updates;
			SAFEARRAY* RawId = nullptr;
			const auto RawCode = BF->GetRuntimeId(&RawId);
			CHECK(RawCode == S_OK && !RawId);
			if (RawId)
				CHECK(SafeArrayDestroy(RawId) == S_OK);
			auto Id = Client->WindowRuntime(ButtonWindow);
			std::printf("ACTION_BUTTON_ROOT_ID phase=%s mode=%d raw_hr=%08lx raw_array=%p client_hr=%08lx client_words=%zu native_generation=%llu%c",
				Phase, static_cast<int>(Mode.GetCreationMode()), static_cast<unsigned long>(RawCode), static_cast<void*>(RawId),
				static_cast<unsigned long>(Client->Code), Id.size(),
				static_cast<unsigned long long>(Detail::TFormTestAccess::NativeWindowGeneration(Button)), 10);
			CHECK(Client->Code == S_OK && !Id.empty() && Updates == BeforeQueryUpdates);
			return Id;
		};
		const auto ButtonId = ButtonIdentity("before");
		const auto InitialUpdates = Updates;
		{
			TActionProjectionBoundary Boundary("initial-action-values", static_cast<int>(Mode.GetCreationMode()));
			Action.Caption = L"&Bravo";
			ToolbarText(*B.Get(), UIA_NamePropertyId, L"Bravo");
			ToolbarText(*P.Get(), UIA_NamePropertyId, L"Bravo");
			Action.Hint = L"Complete native hint";
			ToolbarText(*B.Get(), UIA_NamePropertyId, L"Bravo");
			if (Mode.GetCreationMode() == TCreationMode::Runtime)
			{
				auto Edit = Action.StaticClass().PrepareEdit(Action, std::array{ TPropertyAssignment{ "Caption", std::wstring(L"&Cedar") } });
				Edit.Apply();
			}
			else
			{
				bool Refused = false;
				try
				{
					auto Edit = Action.StaticClass().PrepareEdit(Action, std::array{ TPropertyAssignment{ "Caption", std::wstring(L"&Cedar") } });
					Edit.Apply();
				}
				catch (const std::logic_error&)
				{
					Refused = true;
				}
				CHECK(Refused && Action.GetCaption() == L"&Bravo");
				ToolbarText(*B.Get(), UIA_NamePropertyId, L"Bravo");
				ToolbarText(*P.Get(), UIA_NamePropertyId, L"Bravo");
				CHECK(Updates == InitialUpdates && !Executions);
				CHECK(Button.GetHandle() == ButtonWindow && Bar.GetHandle() == BarWindow && Status.GetHandle() == StatusWindow);
				CHECK(Detail::TFormTestAccess::NativeWindowGeneration(Button) == ButtonNativeGeneration);
				CHECK(AccessibleItemRuntime(*PF.Get()) == PushId);
				std::puts("ACCESSIBILITY_ACTION_DESIGN_EDIT_REFUSED unchanged=1 callbacks=0 handles=1 generation=1");
				Action.Caption = L"&Cedar";
			}
			ToolbarText(*B.Get(), UIA_NamePropertyId, L"Cedar");
			ToolbarText(*P.Get(), UIA_NamePropertyId, L"Cedar");
			Action.SetShortcut(TShortcut{ 'B', true });
			ToolbarText(*B.Get(), UIA_AcceleratorKeyPropertyId, L"Ctrl+B");
			ToolbarText(*P.Get(), UIA_AcceleratorKeyPropertyId, L"Ctrl+B");
			CheckAction.Checked = true;
			if (Mode.GetCreationMode() == TCreationMode::Runtime)
			{
				auto Toggle = NativeAccessiblePattern<IToggleProvider>(*C.Get(), UIA_TogglePatternId);
				ToggleState Value = ToggleState_Indeterminate;
				CHECK(Toggle && Toggle->get_ToggleState(&Value) == S_OK && Value == ToggleState_On);
			}
			else
			{
				ComPtr<IUnknown> Pattern;
				CHECK(C->GetPatternProvider(UIA_TogglePatternId, &Pattern) == S_OK && !Pattern);
			}
			Action.Enabled = false;
			ActionProjectionBoolean(*B.Get(), UIA_IsEnabledPropertyId, false);
			ActionProjectionBoolean(*P.Get(), UIA_IsEnabledPropertyId, false);
			Action.Enabled = true;
			ActionProjectionBoolean(*B.Get(), UIA_IsEnabledPropertyId, true);
			ActionProjectionBoolean(*P.Get(), UIA_IsEnabledPropertyId, true);
			ToolbarText(*Slot.Get(), UIA_NamePropertyId, L"Unrelated");
		}
		CHECK(Updates == InitialUpdates && !Executions);
		if (Client)
		{
			Properties = { { UIA_NamePropertyId, Runtime }, { UIA_NamePropertyId, Runtime }, { UIA_ToggleToggleStatePropertyId, CheckRuntime },
				{ UIA_IsEnabledPropertyId, Runtime }, { UIA_IsEnabledPropertyId, Runtime } };
		}
		TActionProjectionMessages ToolbarMessages{ P.Get(), L"Cedar", [&]
			{
				Action.Caption = L"&Delta";
			} };
		ToolbarMessages.Trigger = TB_DELETEBUTTON;
		TActionProjectionMessages ButtonMessages{ B.Get(), L"Cedar" };
		ButtonMessages.Trigger = WM_SETTEXT;
		CHECK(SetWindowSubclass(BarWindow, TActionProjectionMessages::Hook, 703, reinterpret_cast<DWORD_PTR>(&ToolbarMessages)));
		CHECK(SetWindowSubclass(ButtonWindow, TActionProjectionMessages::Hook, 704, reinterpret_cast<DWORD_PTR>(&ButtonMessages)));
		{
			TActionProjectionBoundary Boundary;
			Action.Caption = L"&Omega";
		}
		CHECK(ToolbarMessages.Reads == 1 && ButtonMessages.Reads == 1 && !ToolbarMessages.Error && !ButtonMessages.Error);
		if (ToolbarMessages.Error)
			std::rethrow_exception(ToolbarMessages.Error);
		if (ButtonMessages.Error)
			std::rethrow_exception(ButtonMessages.Error);
		CHECK(Action.GetCaption() == L"&Delta" && Updates == InitialUpdates);
		ToolbarText(*B.Get(), UIA_NamePropertyId, L"Delta");
		ToolbarText(*P.Get(), UIA_NamePropertyId, L"Delta");
		CHECK(RemoveWindowSubclass(BarWindow, TActionProjectionMessages::Hook, 703));
		CHECK(RemoveWindowSubclass(ButtonWindow, TActionProjectionMessages::Hook, 704));
		if (Client)
			Properties.push_back({ UIA_NamePropertyId, Runtime });
		CHECK(AccessibleItemRuntime(*PF.Get()) == PushId && Detail::TFormTestAccess::NativeWindowGeneration(Button) == ButtonNativeGeneration);
		CHECK(Button.GetHandle() == ButtonWindow && Bar.GetHandle() == BarWindow && Status.GetHandle() == StatusWindow);
		CHECK(!StatusMessages.Writes && !Executions);
		CHECK(RemoveWindowSubclass(StatusWindow, TActionProjectionMessages::Hook, 702));
		if (Mode.GetCreationMode() == TCreationMode::Runtime)
		{
			auto Invoke = NativeAccessiblePattern<IInvokeProvider>(*P.Get(), UIA_InvokePatternId);
			const auto Before = Executions;
			CHECK(Invoke->Invoke() == S_OK && Executions == Before);
			DrainAccessibleSourceCommands();
			CHECK(Executions == Before + 1);
			Invocations.push_back({ UIA_Invoke_InvokedEventId, Runtime });
			ChangeOnExecute = true;
			CHECK(Invoke->Invoke() == S_OK && Executions == Before + 1);
			DrainAccessibleSourceCommands();
			CHECK(Executions == Before + 2);
			Invocations.push_back({ UIA_Invoke_InvokedEventId, Runtime });
			Properties.push_back({ UIA_NamePropertyId, Runtime });
			ToolbarText(*P.Get(), UIA_NamePropertyId, L"Birch");
			ToolbarText(*B.Get(), UIA_NamePropertyId, L"Birch");
			ChangeOnExecute = false;
			auto ButtonInvoke = NativeAccessiblePattern<IInvokeProvider>(*B.Get(), UIA_InvokePatternId);
			CHECK(ButtonInvoke->Invoke() == S_OK && Executions == Before + 2);
			DrainAccessibleSourceCommands();
			CHECK(Executions == Before + 3);
			CHECK(Updates == InitialUpdates + 3 && !Detail::TCommandTestAccess::Pending(*Form));
			const auto Counts = Detail::TCommandTestAccess::MenuPresentations();
			Action.Caption = Action.GetCaption();
			CHECK(Detail::TCommandTestAccess::MenuPresentations().Writes == Counts.Writes);
			Actions.Invalidate();
			CHECK(Detail::TCommandTestAccess::Pending(*Form));
			Actions.Update();
			CHECK(Updates == InitialUpdates + 4);
			const auto After = Detail::TCommandTestAccess::MenuPresentations();
			CHECK(After.Equal > Counts.Equal && After.Writes == Counts.Writes && After.Frames == Counts.Frames && After.Draws == Counts.Draws);
			wchar_t Native[32]{};
			CHECK(GetMenuStringW(GetMenu(Form->GetHandle()), 0, Native, 32, MF_BYPOSITION) > 0 && std::wstring_view(Native) == L"&Birch\tCtrl+B");
			Client->Wait(
				[&](const auto& Events)
				{
					return AccessibleClientSequenceMatches(
							   Events, UIA_AutomationPropertyChangedEventId, Properties, false, TAccessibleClientEvent::TKind::Property) &&
						AccessibleClientSequenceMatches(Events, UIA_Invoke_InvokedEventId, Invocations);
				});
		}
		else
		{
			ComPtr<IUnknown> Pattern;
			CHECK(B->GetPatternProvider(UIA_InvokePatternId, &Pattern) == S_OK && !Pattern);
			CHECK(P->GetPatternProvider(UIA_InvokePatternId, &Pattern) == S_OK && !Pattern);
			CHECK(Updates == InitialUpdates && !Executions);
		}
		CHECK(ButtonIdentity("after") == ButtonId && Detail::TFormTestAccess::NativeWindowGeneration(Button) == ButtonNativeGeneration);
		CHECK(Button.GetHandle() == ButtonWindow);
		Client->Close();
		if (Mode.GetCreationMode() == TCreationMode::Runtime)
		{
			CHECK(AccessibleClientSequenceMatches(
				Client->Events(), UIA_AutomationPropertyChangedEventId, Properties, true, TAccessibleClientEvent::TKind::Property));
			CHECK(AccessibleClientSequenceMatches(Client->Events(), UIA_Invoke_InvokedEventId, Invocations, true));
			std::puts("ACCESSIBILITY_ACTION_MENU_EQUAL writes=0 frames=0 draws=0 installed=1 explicit_update=1");
		}
		CHECK(!F.App().GetLastException() && !F.App().GetLastDeferredFailure());
		std::printf(
			"ACCESSIBILITY_ACTION_PROJECTION mode=%d immediate=1 prepared=%d refused=%d held=1 installed_reentry=1 latest_revision=1 status_isolated=1 onupdate_from_setter=0%c",
			static_cast<int>(Mode.GetCreationMode()), Mode.GetCreationMode() == TCreationMode::Runtime ? 1 : 0,
			Mode.GetCreationMode() == TCreationMode::Design ? 1 : 0, 10);
		Form.reset();
	}
	ActionProjectionScopedMenuQueue();
	ActionProjectionPlainButtons();
	ActionProjectionIndependentBindings();

	ActionProjectionPreparedButtonCallback();
	ActionProjectionSelectiveOwners();
	ActionOwnerRegistrationOrder();
	ActionProjectionToolbarTransientState();
	ActionProjectionSemanticRequests();
}
