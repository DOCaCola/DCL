int ApplicationFocusedButtons()
{
	TUiContext Ui;
	TApplication App(Ui);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	auto Frame = MakeComponent<TFrame>(TConstructionContext(Ui));
	Frame->Parent = Form.get();
	Frame->SetGeometry(TChildGeometry{ { 0, 130 }, 260, 125 });
	std::vector<TButton*> Buttons;
	TButton* Clicked = nullptr;
	unsigned Calls = 0;
	for (auto* Parent : std::array<TWinControl*, 2>{ Form.get(), Frame.get() })
	{
		int Y = 0;
		for (auto Style : { TButtonStyle::PushButton, TButtonStyle::CommandLink, TButtonStyle::SplitButton })
		{
			auto& Button = Parent->Create<TButton>();
			Button.Parent = Parent;
			Button.SetGeometry(TChildGeometry{ { 0, Y }, 170, 38 });
			Y += 40;
			Button.Style = Style;
			Button.GetOnClick().BindRuntime(*Form,
				[&](TComponent& Sender)
				{
					++Calls;
					Clicked = static_cast<TButton*>(&Sender);
				});
			Buttons.push_back(&Button);
		}
	}
	auto& Plain = Form->Create<TTextEdit>();
	Plain.Parent = Form.get();
	auto& Number = Form->Create<TNumericUpDown>();
	Number.Parent = Form.get();
	Buttons[0]->Caption = L"&Apply";
	Form->Show(SW_SHOWNORMAL);
	SetActiveWindow(Form->GetHandle());
	TScopedKeyboardState Keys;
	for (auto* Button : Buttons)
	{
		auto W = Button->GetHandle();
		SetFocus(W);
		CHECK(GetFocus() == W);
		const auto Before = Calls;
		TKeyboardTable State{};
		State[VK_CONTROL] = 0x80;
		Keys.Set(State);
		CHECK(PostMessageW(W, WM_KEYDOWN, VK_RETURN, 1));
		App.ProcessMessages();
		CHECK(Calls == Before);
		Keys.Set({});
		CHECK(PostMessageW(W, WM_KEYDOWN, VK_RETURN, 1));
		App.ProcessMessages();
		CHECK(Calls == Before + 1 && Clicked == Button);
	}
	Form->ReleaseHandle();
	Form->SetDefaultButton(TComponentRef<TButton>(*Buttons[1]));
	Form->SetCancelButton(TComponentRef<TButton>(*Buttons[2]));
	Form->Show(SW_SHOWNORMAL);
	SetActiveWindow(Form->GetHandle());
	SetFocus(Plain.GetHandle());
	const auto Press = [&](HWND Editor, UINT Key, TButton* Expected)
	{
		const auto Before = Calls;
		CHECK(GetFocus() == Editor);
		CHECK(PostMessageW(Editor, WM_KEYDOWN, Key, 1));
		App.ProcessMessages();
		CHECK(GetFocus() == Editor);
		CHECK(Calls == Before + (Expected ? 1u : 0u));
		CHECK(!Expected || Clicked == Expected);
		CHECK((GetWindowLongPtrW(Buttons[1]->GetHandle(), GWL_STYLE) & BS_TYPEMASK) == BS_DEFCOMMANDLINK);
	};
	Press(Plain.GetHandle(), VK_RETURN, Buttons[1]);
	Press(Plain.GetHandle(), VK_ESCAPE, Buttons[2]);
	CHECK(PostMessageW(Plain.GetHandle(), WM_SYSCHAR, L'a', 1L << 29));
	App.ProcessMessages();
	CHECK(Clicked == Buttons[0] && GetFocus() == Plain.GetHandle());
	Buttons[2]->Enabled = false;
	Press(Plain.GetHandle(), VK_ESCAPE, nullptr);
	Buttons[2]->Enabled = true;
	Buttons[2]->Visible = false;
	Press(Plain.GetHandle(), VK_ESCAPE, nullptr);
	Buttons[2]->Visible = true;

	const auto Editor = GetDlgItem(Number.GetHandle(), 1);
	SetFocus(Editor);
	CHECK(SetWindowTextW(Editor, L"42"));
	bool Committed = false;
	Buttons[2]->GetOnClick().BindRuntime(*Form,
		[&](TComponent& Sender)
		{
			Committed = Number.GetValue() == TDecimal::Parse(L"42");
			++Calls;
			Clicked = static_cast<TButton*>(&Sender);
		});
	Press(Editor, VK_ESCAPE, Buttons[2]);
	CHECK(Committed);
	CHECK(!App.GetLastException());
	return 0;
}

int ApplicationDialogKeys()
{
	TUiContext Ui;
	TApplication App(Ui);
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	Root->SetBorderStyle(TFormBorderStyle::Dialog);
	Root->SetKeyPreview(true);
	auto& Reset = Root->Create<TButton>();
	Reset.Parent = Root.get();
	auto& Field = Root->Create<TTextEdit>();
	Field.Parent = Root.get();
	auto& Cancel = Root->Create<TButton>();
	Cancel.Parent = Root.get();
	auto& Ok = Root->Create<TButton>();
	Ok.Parent = Root.get();
	Root->SetDefaultButton(TComponentRef<TButton>(Ok));
	Root->SetCancelButton(TComponentRef<TButton>(Cancel));
	auto& Pages = Root->Create<TPageControl>();
	Pages.Parent = Root.get();
	Pages.SetGeometry(TChildGeometry{ { 0, 60 }, 260, 140 });
	auto& First = Pages.AddPage(L"First");
	auto& A = First.Create<TTextEdit>();
	A.Parent = &First;
	Pages.AddPage(L"Hidden").TabVisible = false;
	Pages.AddPage(L"Disabled").Enabled = false;
	auto& Middle = Pages.AddPage(L"Middle");
	auto& B = Middle.Create<TTextEdit>();
	B.Parent = &Middle;
	auto& Last = Pages.AddPage(L"Last");
	auto& End = Last.Create<TTextEdit>();
	End.Parent = &Last;
	bool Allow = true;
	int Attempts = 0, Changes = 0;
	std::vector<UINT> Preview;
	Root->GetOnKeyDown().BindRuntime(*Root,
		[&](TComponent&, TKeyEventArgs& E)
		{
			Preview.push_back(E.Key);
		});
	Pages.GetOnPageChanging().BindRuntime(*Root,
		[&](TComponent&, bool& Permit)
		{
			++Attempts;
			Permit = Allow;
		});
	Pages.GetOnPageChange().BindRuntime(*Root,
		[&](TComponent&)
		{
			++Changes;
		});
	Root->Show(SW_SHOWNORMAL);
	SetActiveWindow(Root->GetHandle());
	TScopedKeyboardState Keys;
	const auto Key = [&](UINT Code, bool Control, bool Shift = false)
	{
		TKeyboardTable State{};
		if (Control)
			State[VK_CONTROL] = 0x80;
		if (Shift)
			State[VK_SHIFT] = 0x80;
		Keys.Set(State);
		CHECK(PostMessageW(GetFocus(), WM_KEYDOWN, Code, 1));
		App.ProcessMessages();
	};
	const auto Default = [&](const TButton& Button)
	{
		for (auto* C : { &Ok, &Reset, &Cancel })
			CHECK((GetWindowLongPtrW(C->GetHandle(), GWL_STYLE) & BS_TYPEMASK) == (C == &Button ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON));
	};
	SetFocus(Ok.GetHandle());
	Key(VK_TAB, true);
	Key(VK_TAB, true, true);
	Key(VK_NEXT, true);
	Key(VK_PRIOR, true);
	CHECK((Preview == std::vector<UINT>{ VK_TAB, VK_TAB, VK_NEXT, VK_PRIOR }));
	CHECK(GetFocus() == Ok.GetHandle() && !Attempts && !Changes && Pages.GetActivePage().Get() == &First);
	Keys.Set({});
	for (int Route = 0; Route != 3; ++Route)
	{
		// Native traversal uses sibling z-order, while DCL follows tab order.
		auto& Start = Route == 2 ? Cancel : Reset;
		SetFocus(Start.GetHandle());
		Default(Start);
		if (Route == 0)
			SetFocus(Field.GetHandle());
		else if (Route == 1)
			Key(VK_TAB, false);
		else
		{
			CHECK(GetNextDlgTabItem(Root->GetHandle(), Start.GetHandle(), FALSE) == Field.GetHandle());
			MSG M{ Start.GetHandle(), WM_KEYDOWN, VK_TAB, 1 };
			CHECK(IsDialogMessageW(Root->GetHandle(), &M));
		}
		CHECK(GetFocus() == Field.GetHandle());
		Default(Ok);
	}
	SetFocus(Pages.GetHandle());
	Key(VK_NEXT, true);
	CHECK(Pages.GetActivePage().Get() == &Middle && GetFocus() == B.GetHandle());
	Key(VK_PRIOR, true);
	CHECK(Pages.GetActivePage().Get() == &First && GetFocus() == A.GetHandle());
	Key(VK_TAB, true, true);
	CHECK(Pages.GetActivePage().Get() == &Last && GetFocus() == End.GetHandle());
	Key(VK_TAB, true);
	CHECK(Pages.GetActivePage().Get() == &First && GetFocus() == A.GetHandle() && Attempts == 4 && Changes == 4);
	Allow = false;
	Key(VK_NEXT, true);
	Pages.SelectNextPage(false);
	CHECK(Pages.GetActivePage().Get() == &First && GetFocus() == A.GetHandle() && Attempts == 6 && Changes == 4);
	Allow = true;
	Pages.SelectNextPage(false);
	CHECK(Pages.GetActivePage().Get() == &Last && GetFocus() == End.GetHandle());
	Pages.SelectNextPage(true);
	CHECK(Pages.GetActivePage().Get() == &First && GetFocus() == A.GetHandle() && Attempts == 8 && Changes == 6);
	CHECK(!App.GetLastException());
	return 0;
}

int ApplicationProcessMessages()
{
	TUiContext Ui;
	TApplication App(Ui);
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& Hooks = Root->Create<TApplicationEvents>();
	auto& Pages = Root->Create<TPageControl>();
	Pages.Parent = Root.get();
	Pages.Align = TAlign::Client;
	auto& First = Pages.AddPage(L"First");
	auto& Edit = First.Create<TTextEdit>();
	Edit.Parent = &First;
	auto& Second = Pages.AddPage(L"Second");
	Root->Show(SW_SHOWNORMAL);
	SetActiveWindow(Root->GetHandle());
	SetFocus(Edit.GetHandle());
	unsigned Keys = 0, Changes = 0, Idle = 0, Nested = 0;
	constexpr UINT Probe = WM_APP + 0x524;
	Hooks.GetOnIdle().BindRuntime(Hooks,
		[&](TComponent&, bool&)
		{
			++Idle;
		});
	Hooks.GetOnMessage().BindRuntime(Hooks,
		[&](TComponent&, const MSG& M, bool& Handled)
		{
			if (M.message == WM_KEYDOWN && M.wParam == VK_TAB)
				++Keys;
			if (M.message == Probe)
			{
				++Nested;
				Handled = true;
			}
		});
	Pages.GetOnPageChange().BindRuntime(*Root,
		[&](TComponent&)
		{
			CHECK(++Changes == 1 && Keys == 1 && !Nested);
			CHECK(PostMessageW(Root->GetHandle(), Probe, 0, 0));
			App.ProcessMessages();
			CHECK(Nested == 1 && !Idle);
		});
	TScopedKeyboardState Keyboard;
	TKeyboardTable KeysDown{};
	KeysDown[VK_CONTROL] = 0x80;
	Keyboard.Set(KeysDown);
	CHECK(PostMessageW(Edit.GetHandle(), WM_KEYDOWN, VK_TAB, 1));
	App.ProcessMessages();
	Keyboard.Restore();
	CHECK(Pages.GetActivePage().Get() == &Second && Keys == 1 && Changes == 1 && Nested == 1 && !Idle);
	Hooks.GetOnIdle().BindRuntime(Hooks,
		[&](TComponent&, bool&)
		{
			CHECK(++Idle == 1);
			PostQuitMessage(39);
			App.ProcessMessages();
		});
	CHECK(App.Run(*Root) == 39 && Idle == 1 && !App.GetLastException());
	return 0;
}

void ApplicationHookInput()
{
	TUiContext Ui, ForeignUi;
	TApplication App(Ui);
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	RealizeHost(*Root, TDesktopPolicy::Hidden);
	auto Foreign = MakeComponent<TForm>(TConstructionContext(ForeignUi));
	RealizeHost(*Foreign, TDesktopPolicy::Hidden);
	auto& Older = Root->Create<TApplicationEvents>();
	auto& Newer = Root->Create<TApplicationEvents>();
	unsigned Messages = 0, Shortcuts = 0, Later = 0;
	Older.GetOnMessage().BindRuntime(Older,
		[&](TComponent&, const MSG& M, bool&)
		{
			if (M.message == WM_KEYDOWN)
				++Later;
		});
	Newer.GetOnMessage().BindRuntime(Newer,
		[&](TComponent& S, const MSG& M, bool& Handled)
		{
			CHECK(&S == &Newer && !Handled && M.hwnd != Foreign->GetHandle());
			if (M.message == WM_KEYDOWN)
			{
				++Messages;
				Handled = M.wParam == VK_F22;
			}
		});
	Newer.GetOnShortCut().BindRuntime(Newer,
		[&](TComponent& S, const TShortcut& K, bool& Handled)
		{
			CHECK(&S == &Newer && K.Key == VK_F23 && !Handled);
			Handled = true;
			++Shortcuts;
		});
	CHECK(PostMessageW(Foreign->GetHandle(), WM_NULL, 0, 0));
	SendMessageW(Root->GetHandle(), WM_KEYDOWN, VK_F23, 1);
	for (auto Key : { VK_F22, VK_F23 })
		CHECK(PostMessageW(Root->GetHandle(), WM_KEYDOWN, Key, 1));
	CHECK(PostMessageW(Root->GetHandle(), WM_CLOSE, 0, 0));
	CHECK(App.Run(*Root) == 0 && Messages == 2 && Later == 1 && Shortcuts == 1);

	RealizeHost(*Root, TDesktopPolicy::Hidden);
	auto Dialog = RetirementDialog(Ui, *Root);
	constexpr UINT Probe = WM_APP + 0x731;
	unsigned ModalCalls = 0;
	Newer.GetOnModalBegin().BindRuntime(Newer,
		[&](TComponent&)
		{
			CHECK(PostMessageW(Root->GetHandle(), Probe, 0, 0));
			CHECK(PostMessageW(Dialog->GetHandle(), Probe, 0, 0));
			CHECK(PostMessageW(Dialog->GetHandle(), WM_CLOSE, 0, 0));
		});
	Newer.GetOnMessage().BindRuntime(Newer,
		[&](TComponent&, const MSG& M, bool& Handled)
		{
			if (M.message == Probe)
			{
				CHECK(M.hwnd == Dialog->GetHandle());
				++ModalCalls;
				Handled = true;
				Dialog->FinishModal(TModalResult::Accepted);
			}
		});
	CHECK(Dialog->ShowModal(*Root, SW_HIDE) == TModalResult::Accepted && ModalCalls == 1 && !App.GetLastException());
}

void ApplicationHookActions()
{
	TUiContext Ui;
	TApplication App(Ui);
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	Root->Visible = false;
	auto& List = Root->Create<TActionList>();
	auto& Action = List.Add();
	Action.Caption = L"Run";
	Action.SetShortcut(TShortcut{ VK_F23 });
	Root->SetActionList(TComponentRef<TActionList>(List));
	auto& Menu = Root->Create<TMainMenu>();
	auto& File = Menu.AddItem(TMenuItemKind::Submenu);
	File.Caption = L"&File";
	auto& Item = File.AddItem(TMenuItemKind::Command);
	Item.SetAction(TComponentRef<TAction>(Action));
	Root->SetMainMenu(TComponentRef<TMainMenu>(Menu));
	auto& Bar = Root->Create<TToolBar>();
	Bar.Parent = Root.get();
	auto& Button = Bar.AddItem(TToolBarButtonStyle::Push);
	Button.SetAction(TComponentRef<TAction>(Action));
	auto& Hooks = Root->Create<TApplicationEvents>();
	unsigned Updates = 0, LocalUpdates = 0, Executions = 0, LocalExecutes = 0, Keys = 0;
	bool Consume = true;
	constexpr UINT Start = WM_APP + 0x732, Finish = WM_APP + 0x733;
	bool Idle = false, Posted = false;
	Hooks.GetOnActionUpdate().BindRuntime(Hooks,
		[&](TComponent& Sender, TAction& A, bool& Handled)
		{
			CHECK(&Sender == &Hooks && &A == &Action && !Handled);
			++Updates;
			Handled = Consume;
			if (Idle && !std::exchange(Posted, true))
				CHECK(PostMessageW(Root->GetHandle(), Start, 0, 0));
		});
	Hooks.GetOnActionExecute().BindRuntime(Hooks,
		[&](TComponent& Sender, TAction& A, bool& Handled)
		{
			CHECK(&Sender == &Hooks && &A == &Action && A.GetEnabled() && !Handled);
			++Executions;
			Handled = Consume;
		});
	Action.GetOnUpdate().BindRuntime(Action,
		[&](TComponent&)
		{
			++LocalUpdates;
		});
	Hooks.GetOnShortCut().BindRuntime(Hooks,
		[&](TComponent&, const TShortcut& K, bool& Handled)
		{
			if (K.Key == VK_F23)
			{
				++Keys;
				Handled = Keys == 1;
			}
		});
	RealizeHost(*Root, TDesktopPolicy::Hidden);
	TScopedKeyboardState Keyboard;
	Keyboard.Set({});
	Hooks.GetOnIdle().BindRuntime(Hooks,
		[&](TComponent&, bool&)
		{
			Idle = true;
		});
	Hooks.GetOnMessage().BindRuntime(Hooks,
		[&](TComponent&, const MSG& M, bool& Handled)
		{
			if (M.message == Start)
			{
				CHECK(Idle && Updates == 1 && !LocalUpdates);
				List.Update();
				CHECK(Updates == 2 && !LocalUpdates);
				CHECK((SendMessageW(Bar.GetHandle(), TB_GETSTATE, Button.GetNativeCommandId(), 0) & TBSTATE_ENABLED) != 0);
				CHECK(Action.Execute() && Executions == 1);
				SendMessageW(Root->GetHandle(), WM_COMMAND, MAKEWPARAM(Item.GetNativeCommandId(), 0), 0);
				SendMessageW(Root->GetHandle(), WM_COMMAND, MAKEWPARAM(Button.GetNativeCommandId(), 0), reinterpret_cast<LPARAM>(Bar.GetHandle()));
				CHECK(Executions == 3 && Updates == 5 && !LocalUpdates);
				CHECK(PostMessageW(Root->GetHandle(), WM_KEYDOWN, VK_F23, 1));
				CHECK(PostMessageW(Root->GetHandle(), WM_KEYDOWN, VK_F23, 1));
				CHECK(PostMessageW(Root->GetHandle(), Finish, 0, 0));
				Handled = true;
			}
			else if (M.message == Finish)
			{
				CHECK(Keys == 2 && Executions == 4 && Updates == 6);
				Action.GetOnExecute().BindRuntime(Action,
					[&](TComponent&)
					{
						++LocalExecutes;
					});
				Consume = false;
				CHECK(Action.Execute() && LocalExecutes == 1 && LocalUpdates == 1 && Executions == 5);
				Action.Enabled = false;
				CHECK(!Action.Execute() && Executions == 5 && LocalExecutes == 1);
				CHECK(PostMessageW(Root->GetHandle(), WM_CLOSE, 0, 0));
				Handled = true;
			}
		});
	CHECK(App.Run(*Root) == 0 && Keys == 2 && LocalExecutes == 1 && !App.GetLastException());
}

void ApplicationHookRetirement()
{
	TUiContext Ui;
	TApplication App(Ui);
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& Older = Root->Create<TApplicationEvents>();
	auto& Newer = Root->Create<TApplicationEvents>();
	auto& Target = Root->Create<TButton>();
	Target.Parent = Root.get();
	RealizeHost(*Root, TDesktopPolicy::Hidden);
	constexpr UINT Probe = WM_APP + 0x734;
	unsigned Retired = 0, Later = 0;
	Older.GetOnMessage().BindRuntime(Older,
		[&](TComponent&, const MSG& M, bool&)
		{
			if (M.message == Probe)
				++Later;
		});
	Newer.GetOnMessage().BindRuntime(Newer,
		[&](TComponent&, const MSG& M, bool&)
		{
			if (M.message == Probe)
			{
				CHECK(M.hwnd == Target.GetHandle());
				++Retired;
				Root->Extract(Target).reset();
			}
		});
	CHECK(PostMessageW(Target.GetHandle(), Probe, 0, 0));
	CHECK(PostMessageW(Root->GetHandle(), WM_CLOSE, 0, 0));
	CHECK(App.Run(*Root) == 0 && Retired == 1 && Later == 0);

	RealizeHost(*Root, TDesktopPolicy::Hidden);
	auto& Timer = Root->Create<TTimer>();
	Timer.Interval = USER_TIMER_MINIMUM;
	unsigned Ticks = 0, ServiceMessages = 0;
	Timer.GetOnTimer().BindRuntime(*Root,
		[&](TComponent&)
		{
			++Ticks;
			Timer.Enabled = false;
			PostQuitMessage(7);
		});
	Newer.GetOnMessage().BindRuntime(Newer,
		[&](TComponent&, const MSG& M, bool&)
		{
			if (M.message == WM_TIMER || M.message == WM_QUIT || !M.hwnd)
				++ServiceMessages;
		});
	CHECK(App.Run(*Root) == 7 && Ticks == 1 && ServiceMessages == 0);
}

void ApplicationHookFailures()
{
	for (unsigned Mode = 0; Mode != 3; ++Mode)
	{
		TUiContext Ui;
		TApplication App(Ui);
		auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
		RealizeHost(*Root, TDesktopPolicy::Hidden);
		auto& Hooks = Root->Create<TApplicationEvents>();
		const auto Original = std::make_exception_ptr(std::runtime_error("deferred source"));
		unsigned Observations = 0, Reports = 0;
		std::exception_ptr Observed;
		Hooks.GetOnException().BindRuntime(Hooks,
			[&](TComponent& Sender, const std::exception_ptr& Error)
			{
				++Observations;
				Observed = Error;
				CHECK(&Sender == &Hooks && Root->HandleAllocated() && Error == App.GetLastException());
				throw std::logic_error("observer");
			});
		if (Mode != 0)
			App.GetOnDeferredFailure().BindRuntime(*Root,
				[&](std::exception_ptr E, TDeferredFailureSource Source)
				{
					++Reports;
					CHECK(E == Original && Source == TDeferredFailureSource::Status);
					if (Mode == 2)
						throw std::logic_error("deferred handler");
				});
		Hooks.GetOnIdle().BindRuntime(Hooks,
			[&](TComponent&, bool&)
			{
				Detail::TFormTestAccess::RaiseDeferred(*Root, Original, TDeferredFailureSource::Status);
				if (Mode == 1)
					CHECK(PostMessageW(Root->GetHandle(), WM_CLOSE, 0, 0));
			});
		CHECK(App.Run(*Root) == (Mode == 1 ? 0 : 1));
		CHECK(Observations == (Mode == 1 ? 0u : 1u) && Reports == (Mode ? 1u : 0u));
		const auto Deferred = App.GetLastDeferredFailure();
		CHECK(Deferred && Deferred->Source == TDeferredFailureSource::Status && Deferred->Exception == Original);
		CHECK(App.GetLastException() == Observed);
		if (Mode == 0)
			CHECK(Observed == Original);
		if (Mode == 2 && Observed)
		{
			try
			{
				std::rethrow_exception(Observed);
			}
			catch (const std::logic_error& Error)
			{
				CHECK(std::string_view(Error.what()) == "deferred handler");
			}
		}
	}
	TUiContext Ui;
	TApplication App(Ui);
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	RealizeHost(*Root, TDesktopPolicy::Hidden);
	auto Dialog = RetirementDialog(Ui, *Root);
	auto& Hooks = Root->Create<TApplicationEvents>();
	unsigned Observations = 0;
	Hooks.GetOnException().BindRuntime(Hooks,
		[&](TComponent&, const std::exception_ptr& Error)
		{
			++Observations;
			CHECK(Root->HandleAllocated() && !Dialog->HandleAllocated() && Error == App.GetLastException());
		});
	Hooks.GetOnModalBegin().BindRuntime(Hooks,
		[](TComponent&)
		{
			throw std::runtime_error("modal callback");
		});
	Hooks.GetOnIdle().BindRuntime(Hooks,
		[&](TComponent&, bool&)
		{
			CHECK(Dialog->ShowModal(*Root, SW_HIDE) == TModalResult::Aborted && Observations == 0);
		});
	CHECK(App.Run(*Root) == 1 && Observations == 1 && App.GetLastException() && !App.GetLastDeferredFailure());
	const auto Terminal = App.GetLastException();
	CHECK(App.Run(*Root) == 1 && App.GetLastException() == Terminal && Observations == 1);

	TUiContext NativeUi;
	TApplication NativeApp(NativeUi);
	auto Native = MakeComponent<TForm>(TConstructionContext(NativeUi));
	auto& Button = Native->Create<TButton>();
	Button.Parent = Native.get();
	auto& Listener = Native->Create<TApplicationEvents>();
	RealizeHost(*Native, TDesktopPolicy::Hidden);
	std::exception_ptr Observed;
	Listener.GetOnException().BindRuntime(Listener,
		[&](TComponent&, const std::exception_ptr& Error)
		{
			CHECK(Native->HandleAllocated() && !Observed && Error == NativeApp.GetLastException());
			Observed = Error;
		});
	Button.GetOnClick().BindRuntime(Button,
		[](TComponent&)
		{
			throw std::runtime_error("button callback");
		});
	CHECK(Throws<std::runtime_error>(
		[&]
		{
			Button.GetOnClick().Invoke();
		}));
	CHECK(!NativeApp.GetLastException() && !Observed);
	CHECK(PostMessageW(Button.GetHandle(), BM_CLICK, 0, 0));
	CHECK(PostMessageW(Native->GetHandle(), WM_CLOSE, 0, 0));
	CHECK(NativeApp.Run(*Native) == 1 && Observed && Observed == NativeApp.GetLastException() && !NativeApp.GetLastDeferredFailure());

	TUiContext OtherUi;
	TApplication OtherApp(OtherUi);
	auto Other = MakeComponent<TForm>(TConstructionContext(OtherUi));
	RealizeHost(*Other, TDesktopPolicy::Hidden);
	auto& Outside = Other->Create<TApplicationEvents>();
	Outside.GetOnException().BindRuntime(Outside,
		[&](TComponent&, const std::exception_ptr&)
		{
			++Observations;
		});
	Detail::TFormAccess::Report(*Other, Terminal);
	CHECK(OtherApp.Run(*Other) == 1 && OtherApp.GetLastException() == Terminal && Observations == 1);
}
