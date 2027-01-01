#define KEY_DESIGN_CHECK(E)                                                                                                                          \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool Passed = static_cast<bool>(E);                                                                                                    \
		CHECK(Passed);                                                                                                                               \
		if (!Passed)                                                                                                                                 \
			throw TScenarioFailure{};                                                                                                                \
	}                                                                                                                                                \
	while (false)

void ControlInputKeyboardDesigner()
{
	TFixture F;
	auto& Shell = *F.Shell;
	const auto Before = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	F.Select(F.Root());
	KEY_DESIGN_CHECK(F.Row("KeyPreview").Value == L"false" && !F.Row("KeyPreview").ReadOnly);
	CustomChoose(F, "KeyPreview", L"true");
	const auto Enabled = F.Snapshot();
	KEY_DESIGN_CHECK(F.Session().GetUndoCount() == History + 1);
	F.Click(K::Undo);
	KEY_DESIGN_CHECK(F.Snapshot().GetDocument() == Before.GetDocument());
	F.Click(K::Redo);
	KEY_DESIGN_CHECK(F.Snapshot().GetDocument() == Enabled.GetDocument());
	auto Edit = F.Session().BeginEdit("Keyboard and focus designer targets");
	const auto Text = Edit.Insert("TTextEdit", F.Root(), F.Root(), "KeyboardText", false);
	const auto Button = Edit.Insert("TButton", F.Root(), F.Root(), "KeyboardButton", false);
	KEY_DESIGN_CHECK(F.Session().Commit(std::move(Edit)));
	Access::Settle(Shell);
	const std::array<std::string_view, 5> Events{ "OnKeyDown", "OnKeyUp", "OnKeyPress", "OnEnter", "OnExit" };
	F.Select(Text);
	const auto Unbound = F.Snapshot();
	for (const auto Name : Events)
	{
		KEY_DESIGN_CHECK(!F.Row(Name).ReadOnly && F.Row(Name).Description == TTextEdit::StaticClass().FindEvent(Name)->GetDescription());
		F.Type(Name, L"InputHandler");
		F.Commit();
		Access::Settle(Shell);
	}
	const auto Bound = F.Snapshot();
	for (unsigned I = 0; I < 5; ++I)
		F.Click(K::Undo);
	KEY_DESIGN_CHECK(F.Snapshot().GetDocument() == Unbound.GetDocument());
	for (unsigned I = 0; I < 5; ++I)
		F.Click(K::Redo);
	KEY_DESIGN_CHECK(F.Snapshot().GetDocument() == Bound.GetDocument());
	F.Session().Select(std::array<std::string_view, 2>{ Text, Button });
	Access::Settle(Shell);
	KEY_DESIGN_CHECK(!F.Row("OnKeyDown").ReadOnly && !F.Row("OnKeyPress").ReadOnly);
	F.Type("OnKeyDown", L"MultiKey");
	F.Commit();
	Access::Settle(Shell);
	const auto Multiple = F.Snapshot();
	F.Click(K::Undo);
	KEY_DESIGN_CHECK(F.Snapshot().GetDocument() == Bound.GetDocument());
	F.Click(K::Redo);
	KEY_DESIGN_CHECK(F.Snapshot().GetDocument() == Multiple.GetDocument());
	F.Select(Text);
	F.Click(K::Copy);
	F.Select(F.Root());
	F.Click(K::Paste);
	const auto Copy = Access::Selected(Shell);
	KEY_DESIGN_CHECK(Copy != Text && Node(F.Snapshot().GetDocument(), Copy).Events == Node(Multiple.GetDocument(), Text).Events);
	F.Select(F.Root());
	for (const auto Name : { "OnKeyDown", "OnKeyUp", "OnKeyPress" })
	{
		F.Type(Name, L"InputHandler");
		F.Commit();
		Access::Settle(Shell);
	}
	const auto Saved = F.Snapshot();
	const auto Path = Directory / L"control-input-keyboard-focus.dclForm";
	F.Path(Path);
	F.Click(K::SaveAs);
	const auto Components = GetBuiltinFormComponents();
	KEY_DESIGN_CHECK(ReadFormFile(Path, Components->GetCatalog()) == Saved.GetDocument() && !F.Session().IsContentModified());
	unsigned NativeDesignCalls = 0;
	auto& Live = *Access::Preview(Shell).GetReference<TTextEdit>(Text).Get();
	Live.GetOnKeyDown().BindRuntime(*F.Shell,
		[&](TComponent&, TKeyEventArgs&)
		{
			++NativeDesignCalls;
		});
	Live.GetOnKeyUp().BindRuntime(*F.Shell,
		[&](TComponent&, TKeyEventArgs&)
		{
			++NativeDesignCalls;
		});
	Live.GetOnKeyPress().BindRuntime(*F.Shell,
		[&](TComponent&, TKeyPressArgs&)
		{
			++NativeDesignCalls;
		});
	Live.GetOnEnter().BindRuntime(*F.Shell,
		[&](TComponent&)
		{
			++NativeDesignCalls;
		});
	Live.GetOnExit().BindRuntime(*F.Shell,
		[&](TComponent&)
		{
			++NativeDesignCalls;
		});
	const auto LiveHistory = F.Session().GetUndoCount();
	NativeSendMessage(Live.GetHandle(), WM_KEYDOWN, VK_F23, 0);
	NativeSendMessage(Live.GetHandle(), WM_KEYUP, VK_F23, 0);
	NativeSendMessage(Live.GetHandle(), WM_CHAR, L'q', 0);
	NativeSendMessage(Live.GetHandle(), WM_SETFOCUS, 0, 0);
	NativeSendMessage(Live.GetHandle(), WM_KILLFOCUS, 0, 0);
	KEY_DESIGN_CHECK(NativeDesignCalls == 0 && F.Snapshot().GetDocument() == Saved.GetDocument() && F.Session().GetUndoCount() == LiveHistory);
	Live.GetOnKeyDown().Clear();
	Live.GetOnKeyUp().Clear();
	Live.GetOnKeyPress().Clear();
	Live.GetOnEnter().Clear();
	Live.GetOnExit().Clear();
	const TTypedFormRuntimeAdapter<TInputDesignerReceiver> Adapter(&RegisterInputDesigner);
	TFormLoadOptions Options;
	Options.Components = Components;
	Options.RuntimeAdapter = &Adapter;
	auto Runtime = LoadForm(F.Ui, WriteForm(Saved.GetDocument(), Components->GetCatalog()), Options);
	auto& Root = dynamic_cast<TInputDesignerReceiver&>(Runtime.GetRoot());
	KEY_DESIGN_CHECK(Root.GetKeyPreview());
	TKeyEventArgs Key{ 20, TShiftState::Control };
	TKeyPressArgs Character{ L'A' };
	Root.GetOnKeyDown().Invoke(Key);
	KEY_DESIGN_CHECK(Key.Key == 21);
	Runtime.GetReference<TTextEdit>(Text).Get()->GetOnKeyUp().Invoke(Key);
	KEY_DESIGN_CHECK(Key.Key == 22);
	Root.GetOnKeyPress().Invoke(Character);
	KEY_DESIGN_CHECK(Character.Character == L'Q');
	Runtime.GetReference<TTextEdit>(Text).Get()->GetOnEnter().Invoke();
	KEY_DESIGN_CHECK(Root.Calls == 4);
	KEY_DESIGN_CHECK(CaptureForm(Runtime).GetDocument() == Saved.GetDocument());
	Options.Mode = TConstructionMode::Design();
	auto Design = LoadForm(F.Ui, WriteForm(Saved.GetDocument(), Components->GetCatalog()), Options);
	KEY_DESIGN_CHECK(Design.GetSource() == Saved.GetDocument() && !Design.GetRoot().HandleAllocated());
	unsigned Calls = 0;
	for (const auto& N : Design.GetSource().GetData().Nodes)
		for (const auto& E : N.Events)
		{
			auto& C = *Design.GetReference(N.Id).Get();
			auto& Event = Components->Describe(C).FindEvent(E.Name)->Get(C);
			KEY_DESIGN_CHECK(Event.GetBindingKind() == TEventBindingKind::Empty);
			if (Event.GetSignature() == TEvent<TKeyEventArgs&>::Signature())
			{
				Event.As<TKeyEventArgs&>().BindRuntime(Design.GetRoot(),
					[&](TComponent&, TKeyEventArgs&)
					{
						++Calls;
					});
				Event.As<TKeyEventArgs&>().Invoke(Key);
			}
			else if (Event.GetSignature() == TEvent<TKeyPressArgs&>::Signature())
			{
				Event.As<TKeyPressArgs&>().BindRuntime(Design.GetRoot(),
					[&](TComponent&, TKeyPressArgs&)
					{
						++Calls;
					});
				Event.As<TKeyPressArgs&>().Invoke(Character);
			}
			else
			{
				KEY_DESIGN_CHECK(Event.GetSignature() == TEvent<>::Signature());
				Event.As<>().BindRuntime(Design.GetRoot(),
					[&](TComponent&)
					{
						++Calls;
					});
				Event.As<>().Invoke();
			}
			Event.Clear();
		}
	KEY_DESIGN_CHECK(Calls == 0);
	CustomClean(F);
	std::puts(
		"CONTROL_INPUT_KEYBOARD_DESIGNER key_preview=history_exact symbol_rows=5 metadata=exact multi_selection=typed clipboard=preserved save_capture=exact design_calls=0");
}

#undef KEY_DESIGN_CHECK
