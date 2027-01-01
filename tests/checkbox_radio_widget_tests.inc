struct TCheckedFixture
{
	struct TTag
	{
	};

	TNativeFixtureLease<TTag> Lease;
	TForm& Root = *Lease.Host();
	TCheckBox& Check = Root.Create<TCheckBox>();
	TGroupBox& Group = Root.Create<TGroupBox>();
	TRadioButton& First = Root.Create<TRadioButton>();
	TRadioButton& Second = Root.Create<TRadioButton>();
	TRadioGroup& Choices = Root.Create<TRadioGroup>();
	unsigned Changes = 0, Clicks = 0, RadioChanges = 0, RadioClicks = 0, Selections = 0, GroupClicks = 0;

	TCheckedFixture()
	{
		Root.Name = "CheckedForm";
		Check.Name = "Check";
		Group.Name = "Frame";
		First.Name = "First";
		Second.Name = "Second";
		Choices.Name = "Choices";
		Check.Parent = &Root;
		Group.Parent = &Root;
		First.Parent = &Group;
		Second.Parent = &Group;
		Choices.Parent = &Root;
		Check.Caption = L"&Check";
		Group.Caption = L"&Frame";
		First.Caption = L"&First";
		Second.Caption = L"&Second";
		Choices.Caption = L"&Choices";
		Check.SetGeometry(TChildGeometry{ { 10, 10 }, 160, 26 });
		Group.SetGeometry(TChildGeometry{ { 10, 50 }, 240, 110 });
		First.SetGeometry(TChildGeometry{ { 10, 22 }, 180, 26 });
		Second.SetGeometry(TChildGeometry{ { 10, 54 }, 180, 26 });
		Choices.SetGeometry(TChildGeometry{ { 270, 50 }, 250, 160 });
		Check.GetOnChange().BindRuntime(Root,
			[&](TComponent&)
			{
				++Changes;
			});
		Check.GetOnClick().BindRuntime(Root,
			[&](TComponent&)
			{
				++Clicks;
			});
		for (auto* Radio : { &First, &Second })
		{
			Radio->GetOnChange().BindRuntime(Root,
				[&](TComponent&)
				{
					++RadioChanges;
				});
			Radio->GetOnClick().BindRuntime(Root,
				[&](TComponent&)
				{
					++RadioClicks;
				});
		}
		Choices.GetOnSelectionChange().BindRuntime(Root,
			[&](TComponent&)
			{
				++Selections;
			});
		Choices.GetOnClick().BindRuntime(Root,
			[&](TComponent&)
			{
				++GroupClicks;
			});
	}

	void Realize()
	{
		RealizeHost(Root, TDesktopPolicy::Hidden);
	}

	void Clean()
	{
		CHECK(!Lease.App().GetLastException() && !Lease.App().GetLastDeferredFailure());
	}
};

void CheckBoxRadioModel()
{
	TCheckedFixture F;
	CHECK(!TButtonControl::StaticClass().CanConstruct() && TButton::StaticClass().IsA(TButtonControl::StaticClass()));
	CHECK(TCheckBox::StaticClass().IsA(TButtonControl::StaticClass()) && TRadioButton::StaticClass().IsA(TButtonControl::StaticClass()));
	CHECK(TGroupBox::StaticClass().GetVisualCapabilities().AcceptsChildren && !TRadioGroup::StaticClass().GetVisualCapabilities().AcceptsChildren);
	CHECK(F.Check.GetState() == TCheckBoxState::Unchecked && !F.Check.GetChecked() && !F.Check.GetAllowGrayed() && F.Check.GetAutoCheck());
	CHECK(!F.First.GetChecked() && F.First.GetAutoCheck() && !F.Choices.GetItemIndex() && F.Choices.GetColumns() == 1 &&
		F.Choices.GetItems().GetCount() == 0);
	F.Check.SetState(TCheckBoxState::Grayed);
	CHECK(!F.Check.GetChecked() && !F.Check.GetAllowGrayed());
	F.Check.SetChecked(true);
	CHECK(F.Check.GetState() == TCheckBoxState::Checked);
	F.Check.SetChecked(false);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			F.Check.SetState(static_cast<TCheckBoxState>(3));
		}));
	F.First.SetChecked(true);
	F.Second.SetChecked(true);
	CHECK(!F.First.GetChecked() && F.Second.GetChecked());
	CHECK(F.Changes == 0 && F.RadioChanges == 0 && F.RadioClicks == 0 && F.Clicks == 0);
	const std::array<std::wstring_view, 3> Labels{ L"a", L"a", L"" };
	F.Choices.SetItems(Labels, 2);
	F.Choices.SetColumns(2);
	CHECK(F.Choices.GetItemIndex() == 2 && F.Choices.GetColumns() == 2);
	CHECK(Throws<std::out_of_range>(
		[&]
		{
			F.Choices.SetItemIndex(3);
		}));
	CHECK(Throws<std::out_of_range>(
		[&]
		{
			F.Choices.SetItemIndex(SIZE_MAX);
		}));
	for (const auto C : { 0, 17 })
		CHECK(Throws<std::out_of_range>(
			[&]
			{
				F.Choices.SetColumns(C);
			}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			F.Choices.SetItems(std::array<std::wstring_view, 1>{ L"bad\nline" });
		}));
	const std::vector<std::wstring_view> Many(4097, L"Option");
	CHECK(TRadioGroup::StaticClass().PreparePersistentValues(std::array{ TPropertyAssignment{ "Items", TStringList(Many) } }).GetValues().size() > 0);
	CHECK(F.Choices.GetItemIndex() == 2 && F.Choices.GetItems().GetCount() == 3 && F.Selections == 0);
	const auto& Type = TRadioGroup::StaticClass();
	const auto Defaults = Type.PreparePersistentValues();
	CHECK(std::get<std::int64_t>(Defaults.Get("ItemIndex")) == -1 && std::get<std::int64_t>(Defaults.Get("Columns")) == 1);
	const auto Values = Type.PreparePersistentPatch(Defaults.GetValues(),
		std::array{ TPropertyAssignment{ "Items", F.Choices.GetItems() }, TPropertyAssignment{ "ItemIndex", std::int64_t{ 2 } } });
	const auto Equal = Type.PreparePersistentPatch(Values.GetValues(), std::array{ TPropertyAssignment{ "Items", F.Choices.GetItems() } });
	CHECK(std::get<std::int64_t>(Equal.Get("ItemIndex")) == 2);
	const auto Cleared = Type.PreparePersistentPatch(Values.GetValues(), std::array{ TPropertyAssignment{ "Items", TStringList{} } });
	CHECK(std::get<std::int64_t>(Cleared.Get("ItemIndex")) == -1);
	const auto& CheckType = TCheckBox::StaticClass();
	CHECK(CheckType.FindProperty("Checked")->GetRole() == TPropertyRole::RuntimeOnly && !CheckType.FindDefault("Checked"));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			CheckType.PreparePersistentValues(std::array{ TPropertyAssignment{ "Checked", true } });
		}));
	auto Pending = CheckType.PrepareEdit(F.Check, std::array{ TPropertyAssignment{ "State", std::int64_t{ 2 } } });
	F.Check.SetAllowGrayed(true);
	CHECK(!Pending.IsCurrent() &&
		Throws<std::logic_error>(
			[&]
			{
				Pending.Apply();
			}));
	auto Edit = Type.PrepareEdit(F.Choices,
		std::array{ TPropertyAssignment{ "Items", TStringList(std::array<std::wstring_view, 1>{ L"new" }) },
			TPropertyAssignment{ "ItemIndex", std::int64_t{ 0 } }, TPropertyAssignment{ "Columns", std::int64_t{ 1 } } });
	Edit.Apply();
	CHECK(F.Choices.GetItemIndex() == 0 && F.Choices.GetItems().GetCount() == 1 && F.Choices.GetColumns() == 1 && F.Selections == 0 &&
		F.GroupClicks == 0);
	F.Check.GetOnClick().Clear();
	F.Check.GetOnChange().Clear();
	F.Choices.GetOnSelectionChange().Clear();
	F.Choices.GetOnClick().Clear();
	for (auto* R : { &F.First, &F.Second })
	{
		R->GetOnClick().Clear();
		R->GetOnChange().Clear();
	}
	const auto Capture = CaptureForm(F.Root);
	const auto& Catalog = GetBuiltinFormComponents()->GetCatalog();
	const auto Bytes = WriteForm(Capture.GetDocument(), Catalog);
	CHECK(ReadForm(Bytes, Catalog) == Capture.GetDocument());
	auto Loaded = LoadForm(F.Lease.Ui(), Bytes);
	CHECK(CaptureForm(Loaded).GetDocument() == Capture.GetDocument());
	auto Invalid = Capture.GetDocument();
	std::vector<std::string> Radios;
	for (auto& N : Invalid.GetData().Nodes)
		if (N.Class == "TRadioButton")
		{
			Radios.push_back(N.Id);
			for (auto& P : N.Properties)
				if (P.Name == "Checked")
					P.Value = true;
		}
	CHECK(Radios.size() == 2 &&
		Throws<TFormError>(
			[&]
			{
				NormalizeForm(Invalid, Catalog);
			}));
	for (const auto& N : Capture.GetDocument().GetData().Nodes)
		if (N.Class == "TRadioGroup")
		{
			TFormFragment Fragment;
			Fragment.Nodes.push_back(N);
			Fragment.Nodes.front().Parent = {};
			Fragment.OwnershipRoots = Fragment.VisualRoots = Fragment.SelectionRoots = { N.Id };
			CHECK(ReadFragment(WriteFragment(Fragment, Catalog), Catalog) == NormalizeFragment(Fragment, Catalog));
		}
	F.Clean();
}

struct TCheckedPublicationHook
{
	std::function<void()> Call;
	std::exception_ptr Error;
	unsigned Calls = 0;

	static LRESULT CALLBACK Procedure(HWND W, UINT M, WPARAM P, LPARAM L, UINT_PTR, DWORD_PTR Data)
	{
		auto& Hook = *reinterpret_cast<TCheckedPublicationHook*>(Data);
		if (M == BM_SETCHECK && Hook.Calls++ == 0)
			try
			{
				Hook.Call();
			}
			catch (...)
			{
				Hook.Error = std::current_exception();
			}
		return DefSubclassProc(W, M, P, L);
	}
};

void CheckBoxRadioNative()
{
	const auto FailuresBefore = Failures;
	TCheckedFixture F;
	CheckGroupContentLayout(F.Root);
	const std::array<std::wstring_view, 5> Labels{ L"zero", L"one", L"two", L"three", L"four" };
	F.Check.SetState(TCheckBoxState::Grayed);
	F.Choices.SetItems(Labels, 3);
	F.Choices.SetColumns(2);
	F.Realize();
	const auto Click = [](TWinControl& C)
	{
		NativeSendMessage(C.GetHandle(), BM_CLICK, 0, 0);
	};
	const auto State = [](TWinControl& C)
	{
		return NativeSendMessage(C.GetHandle(), BM_GETCHECK, 0, 0);
	};
	CHECK((GetWindowLongPtrW(F.Check.GetHandle(), GWL_STYLE) & BS_TYPEMASK) == BS_3STATE && State(F.Check) == BST_INDETERMINATE);
	CHECK((GetWindowLongPtrW(F.First.GetHandle(), GWL_STYLE) & BS_TYPEMASK) == BS_RADIOBUTTON);
	CHECK((GetWindowLongPtrW(F.Group.GetHandle(), GWL_STYLE) & BS_TYPEMASK) == BS_GROUPBOX);
	CHECK((GetWindowLongPtrW(F.Choices.GetHandle(), GWL_STYLE) & BS_TYPEMASK) == BS_GROUPBOX);
	CHECK((GetWindowLongPtrW(F.First.GetHandle(), GWL_STYLE) & WS_TABSTOP) && !(GetWindowLongPtrW(F.Second.GetHandle(), GWL_STYLE) & WS_TABSTOP));
	Click(F.Check);
	CHECK(F.Check.GetState() == TCheckBoxState::Checked && State(F.Check) == BST_CHECKED && F.Changes == 1 && F.Clicks == 1);
	Click(F.Check);
	CHECK(F.Check.GetState() == TCheckBoxState::Unchecked && F.Changes == 2 && F.Clicks == 2);
	F.Check.SetAllowGrayed(true);
	Click(F.Check);
	CHECK(F.Check.GetState() == TCheckBoxState::Grayed && State(F.Check) == BST_INDETERMINATE);
	Click(F.Check);
	CHECK(F.Check.GetChecked());
	Click(F.Check);
	CHECK(!F.Check.GetChecked() && F.Changes == 5 && F.Clicks == 5);
	F.Check.SetAutoCheck(false);
	Click(F.Check);
	CHECK(!F.Check.GetChecked() && F.Changes == 5 && F.Clicks == 6);
	F.Check.SetAutoCheck(true);
	const auto Generations = Detail::TCheckTestAccess::Generations(F.Check);
	Detail::TCheckTestAccess::SetGenerations(F.Check, UINT64_MAX - 4, UINT64_MAX - 4);
	CHECK(Throws<std::overflow_error>(
			  [&]
			  {
				  F.Check.SetChecked(true);
			  }) &&
		!F.Check.GetChecked());
	Detail::TCheckTestAccess::SetGenerations(F.Check, Generations.first, Generations.second);
	TCheckedPublicationHook Hook;
	Hook.Call = [&]
	{
		F.Check.SetChecked(false);
	};
	CHECK(SetWindowSubclass(F.Check.GetHandle(), TCheckedPublicationHook::Procedure, 0x43484b52, reinterpret_cast<DWORD_PTR>(&Hook)));
	Click(F.Check);
	if (Hook.Error)
		std::rethrow_exception(Hook.Error);
	CHECK(RemoveWindowSubclass(F.Check.GetHandle(), TCheckedPublicationHook::Procedure, 0x43484b52));
	std::printf("CHECKED_REENTRANT_OPERANDS model=%d native=%lld changes=%u clicks=%u hook_calls=%u hook_error=%d", F.Check.GetChecked(),
		static_cast<long long>(State(F.Check)), F.Changes, F.Clicks, Hook.Calls, bool(Hook.Error));
	std::fputc(10, stdout);
	CHECK(!F.Check.GetChecked() && State(F.Check) == BST_UNCHECKED && F.Changes == 5 && F.Clicks == 6);
	F.Check.SetEnabled(false);
	Click(F.Check);
	CHECK(F.Clicks == 6);
	F.Check.SetEnabled(true);
	Click(F.First);
	CHECK(F.First.GetChecked() && !F.Second.GetChecked() && F.RadioChanges == 1 && F.RadioClicks == 1);
	CHECK((GetWindowLongPtrW(F.First.GetHandle(), GWL_STYLE) & WS_TABSTOP) && !(GetWindowLongPtrW(F.Second.GetHandle(), GWL_STYLE) & WS_TABSTOP));
	Click(F.Second);
	CHECK(!F.First.GetChecked() && F.Second.GetChecked() && State(F.First) == BST_UNCHECKED && State(F.Second) == BST_CHECKED &&
		F.RadioChanges == 3 && F.RadioClicks == 2);
	Click(F.Second);
	CHECK(F.RadioChanges == 3 && F.RadioClicks == 3);
	F.Second.SetVisible(false);
	CHECK(GetWindowLongPtrW(F.First.GetHandle(), GWL_STYLE) & WS_TABSTOP);
	F.Second.SetVisible(true);
	F.Second.SetEnabled(false);
	CHECK(GetWindowLongPtrW(F.First.GetHandle(), GWL_STYLE) & WS_TABSTOP);
	F.Second.SetEnabled(true);
	const auto GroupWindow = F.Choices.GetHandle();
	std::array<HWND, 5> Items{};
	std::array<RECT, 5> Bounds{};
	for (std::size_t I = 0; I < Items.size(); ++I)
	{
		Items[I] = GetDlgItem(GroupWindow, static_cast<int>(I + 1));
		CHECK(Items[I] && ::GetParent(Items[I]) == GroupWindow);
		CHECK((GetWindowLongPtrW(Items[I], GWL_STYLE) & BS_TYPEMASK) == BS_RADIOBUTTON);
		CHECK(NativeSendMessage(Items[I], BM_GETCHECK, 0, 0) == (I == 3 ? BST_CHECKED : BST_UNCHECKED));
		CHECK(GetWindowRect(Items[I], &Bounds[I]));
		CHECK(NativeText(Items[I]) == Labels[I]);
	}
	CHECK(Bounds[0].left == Bounds[2].left && Bounds[0].top < Bounds[1].top && Bounds[1].top < Bounds[2].top && Bounds[3].left > Bounds[0].left &&
		Bounds[3].top == Bounds[0].top);
	NativeSendMessage(Items[0], BM_CLICK, 0, 0);
	CHECK(F.Choices.GetItemIndex() == 0 && F.Selections == 1 && F.GroupClicks == 1);
	NativeSendMessage(Items[0], BM_CLICK, 0, 0);
	CHECK(F.Selections == 1 && F.GroupClicks == 2);
	F.Choices.SetItemIndex(4);
	CHECK(F.Selections == 1 && NativeSendMessage(Items[4], BM_GETCHECK, 0, 0) == BST_CHECKED);
	F.Choices.SetColumns(3);
	for (std::size_t I = 0; I < Items.size(); ++I)
		CHECK(GetDlgItem(GroupWindow, static_cast<int>(I + 1)) == Items[I]);
	F.Choices.SetItems(Labels, 4);
	CHECK(F.Choices.GetHandle() == GroupWindow && F.Selections == 1 && F.GroupClicks == 2);
	auto& List = F.Root.Create<TActionList>();
	F.Root.SetActionList(TComponentRef<TActionList>(List));
	auto& Dormant = List.Add();
	F.Second.SetAction(TComponentRef<TAction>(Dormant));
	CHECK(F.Second.GetLocalChecked() && !F.Second.GetChecked() && !Dormant.GetChecked());
	const auto PriorClicks = F.RadioClicks, PriorChanges = F.RadioChanges;
	Click(F.First);
	CHECK(F.First.GetChecked() && !F.Second.GetLocalChecked() && !Dormant.GetChecked() && F.RadioClicks == PriorClicks + 1 &&
		F.RadioChanges == PriorChanges + 1);
	CHECK(State(F.First) == BST_CHECKED && State(F.Second) == BST_UNCHECKED);
	F.Second.SetAction({});
	CHECK(!F.Second.GetChecked());
	F.Second.SetChecked(true);
	F.Root.RecreateHandle();
	CHECK(F.Check.GetAutoCheck() && F.Second.GetChecked() && F.Choices.GetItemIndex() == 4 && F.Choices.GetColumns() == 3);
	CHECK(State(F.Second) == BST_CHECKED && NativeSendMessage(GetDlgItem(F.Choices.GetHandle(), 5), BM_GETCHECK, 0, 0) == BST_CHECKED);
	auto& Outside = F.Root.Create<TRadioButton>();
	Outside.Parent = &F.Root;
	Outside.SetChecked(true);
	CHECK(Throws<std::invalid_argument>(
			  [&]
			  {
				  F.Second.Parent = &F.Root;
			  }) &&
		F.Second.GetParent() == &F.Group && F.Second.GetChecked());
	Outside.SetChecked(false);
	F.Second.Parent = &F.Root;
	CHECK(F.Second.GetChecked() && !F.First.GetChecked());
	Detail::TWidgetTestAccess::Fail(Detail::TWidgetFault::AddRow);
	CHECK(Throws<std::system_error>(
		[&]
		{
			F.Choices.SetItems(std::array<std::wstring_view, 2>{ L"new", L"values" }, 1);
		}));
	CHECK(!F.Choices.HandleAllocated() && F.Choices.GetItemIndex() == 1 && F.Choices.GetItems().GetCount() == 2);
	F.Choices.Realize();
	CHECK(NativeSendMessage(GetDlgItem(F.Choices.GetHandle(), 2), BM_GETCHECK, 0, 0) == BST_CHECKED);
	Detail::TWidgetTestAccess::Fail(Detail::TWidgetFault::SelectRow);
	CHECK(Throws<std::system_error>(
			  [&]
			  {
				  F.Check.SetState(TCheckBoxState::Checked);
			  }) &&
		!F.Check.HandleAllocated());
	CHECK(F.Check.GetChecked());
	F.Check.Realize();
	CHECK(State(F.Check) == BST_CHECKED);
	F.Check.GetOnChange().BindRuntime(F.Root,
		[&](TComponent&)
		{
			F.Root.Erase(F.Check);
		});
	const TComponentRef<TCheckBox> Gone(F.Check);
	const auto OldCheck = F.Check.GetHandle();
	const auto PreviousClicks = F.Clicks;
	NativeSendMessage(OldCheck, BM_CLICK, 0, 0);
	CHECK(!Gone && F.Clicks == PreviousClicks);
	std::vector<std::string> Order;
	F.Choices.GetOnSelectionChange().BindRuntime(F.Root,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &F.Choices && F.Choices.GetItemIndex() == 0);
			Order.emplace_back("change");
		});
	F.Choices.GetOnClick().BindRuntime(F.Root,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &F.Choices);
			Order.emplace_back("click");
		});
	NativeSendMessage(GetDlgItem(F.Choices.GetHandle(), 1), BM_CLICK, 0, 0);
	CHECK((Order == std::vector<std::string>{ "change", "click" }));
	Order.clear();
	NativeSendMessage(GetDlgItem(F.Choices.GetHandle(), 1), BM_CLICK, 0, 0);
	CHECK((Order == std::vector<std::string>{ "click" }));
	Order.clear();
	F.Choices.SetItemIndex(1);
	F.Choices.SetColumns(1);
	CHECK(Order.empty());
	const auto Activate = [&]
	{
		return Detail::TBarTestAccess::DispatchMnemonic(F.Root, L'z');
	};
	for (unsigned Operation = 0; Operation < 6; ++Operation)
	{
		auto& G = F.Root.Create<TRadioGroup>();
		G.Parent = &F.Root;
		G.SetItems(std::array<std::wstring_view, 2>{ L"&Zed", L"two" });
		G.Realize();
		const TComponentRef<TRadioGroup> Self(G);
		unsigned Changes = 0, Clicks = 0;
		G.GetOnClick().BindRuntime(F.Root,
			[&](TComponent&)
			{
				++Clicks;
			});
		G.GetOnSelectionChange().BindRuntime(F.Root,
			[&](TComponent&)
			{
				++Changes;
				CHECK(G.GetItemIndex() == 0);
				if (Operation == 0)
					G.SetItemIndex(1);
				if (Operation == 1)
					G.SetEnabled(false);
				if (Operation == 2)
					G.SetItems(std::array<std::wstring_view, 1>{ L"replacement" });
				if (Operation == 3)
					G.RecreateHandle();
				if (Operation == 4)
					F.Root.Erase(G);
				if (Operation == 5)
					throw std::runtime_error("group selection callback");
			});
		if (Operation == 5)
			CHECK(Throws<std::runtime_error>(
				[&]
				{
					Activate();
				}));
		else
			CHECK(Activate());
		CHECK(Changes == 1 && Clicks == 0);
		if (Self)
			F.Root.Erase(*Self.Get());
	}
	if (Failures == FailuresBefore)
		std::puts("RADIO_GROUP_ACTIVATION changed=selection,click repeated=click setters=quiet retirement_cases=6 form_candidate_reentry=1");
	F.Clean();
}

void CheckBoxRadioKeyboard()
{
	using A = Detail::TCheckTestAccess;
	const auto FailuresBefore = Failures;
	TCheckedFixture F;
	F.Choices.SetItems(std::array<std::wstring_view, 3>{ L"&Pick", L"escaped && &Run", L"&Pick" });
	F.Realize();
	const ::DclTests::TDesktopBoundaryState DesktopBefore;
	const auto Focus = GetFocus(), Active = GetActiveWindow(), Capture = GetCapture();
	const auto Dispatch = [&](wchar_t Key)
	{
		return Detail::TBarTestAccess::DispatchMnemonic(F.Root, Key);
	};
	CHECK(Dispatch(L'p') && F.Choices.GetItemIndex() == 0 && F.Selections == 1 && F.GroupClicks == 1);
	CHECK(Dispatch(L'r') && F.Choices.GetItemIndex() == 1 && F.Selections == 2 && F.GroupClicks == 2);
	CHECK(Dispatch(L'r') && F.Selections == 2 && F.GroupClicks == 3);
	const auto Parts = A::Parts(F.Choices);
	A::Arrow(F.Choices, Parts[1], false);
	CHECK(F.Choices.GetItemIndex() == 2 && F.Selections == 3);
	A::Arrow(F.Choices, Parts[2], false);
	CHECK(F.Choices.GetItemIndex() == 0);
	A::Arrow(F.Choices, Parts[0], true);
	CHECK(F.Choices.GetItemIndex() == 2);
	CHECK(F.Selections == 5 && F.GroupClicks == 6);
	F.Choices.Visible = false;
	F.First.Caption = L"&Pick";
	F.Second.Caption = L"&Pick";
	CHECK(Dispatch(L'p') && F.Second.GetChecked() && !F.First.GetChecked());
	F.Second.Enabled = false;
	CHECK(Dispatch(L'p') && F.First.GetChecked());
	F.Second.Enabled = true;
	A::Arrow(F.First, false);
	CHECK(F.Second.GetChecked() && !F.First.GetChecked());
	A::Arrow(F.Second, true);
	CHECK(F.First.GetChecked());
	F.Second.Visible = false;
	const auto BeforeClicks = F.RadioClicks;
	A::Arrow(F.First, false);
	CHECK(F.First.GetChecked() && F.RadioClicks == BeforeClicks);
	F.Second.Visible = true;
	CHECK(NativeSendMessage(F.First.GetHandle(), WM_GETDLGCODE, VK_RIGHT, 0) & DLGC_WANTARROWS);
	const auto Target = Detail::TFormMnemonicAccess::Target(F.Group);
	CHECK(Target.Get() == &F.First);
	const auto BeforeChanges = F.RadioChanges;
	CHECK(Dispatch(L'f') && F.RadioChanges == BeforeChanges);
	F.Check.Caption = L"Fish && &Go";
	CHECK(Dispatch(L'g') && F.Check.GetChecked() && F.Clicks == 1);
	CHECK(!Dispatch(L'&'));
	F.Check.Enabled = false;
	CHECK(!Dispatch(L'g'));
	F.Check.Enabled = true;
	CHECK(GetFocus() == Focus && GetActiveWindow() == Active && GetCapture() == Capture);
	std::printf(
		"CHECKED_KEYBOARD lower_owner=1 native_focus_transfer=unrun positive_visible_syschar=unrun checks=%u radio_changes=%u selections=%u\n",
		F.Changes, F.RadioChanges, F.Selections);
	const auto Observe = [](const char*)
	{
		return TDesktopBoundaryState{};
	};
	const auto BeforeCreate = Observe("before-create");
	auto& Actions = F.Root.Create<TActionList>();
	F.Root.SetActionList(TComponentRef<TActionList>(Actions));
	auto& Source = Actions.Add();
	Source.Caption = L"Expired &Run";
	auto& Label = F.Root.Create<TLabel>();
	Label.Parent = &F.Root;
	Label.Caption = L"&Name";
	auto& Expired = F.Root.Create<TButton>();
	Expired.Parent = &F.Root;
	Expired.SetAction(TComponentRef<TAction>(Source));
	auto& Live = F.Root.Create<TButton>();
	Live.Parent = &F.Root;
	Live.Caption = L"&Run";
	Live.Style = TButtonStyle::CommandLink;
	Live.CommandLinkHint = L"Run the selected command";
	unsigned ExpiredClicks = 0, LiveClicks = 0;
	Expired.GetOnClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++ExpiredClicks;
		});
	Live.GetOnClick().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++LiveClicks;
		});
	Label.Realize();
	Expired.Realize();
	Live.Realize();
	CHECK((GetWindowLongPtrW(Live.GetHandle(), GWL_STYLE) & BS_TYPEMASK) == BS_COMMANDLINK);
	const auto AfterCreate = Observe("after-create");
	std::printf("CHECKED_EMBEDDED_TARGETS live=%p expired=%p label=%p", Live.GetHandle(), Expired.GetHandle(), Label.GetHandle());
	std::fputc(10, stdout);
	std::vector<TComponentRef<TControl>> Order;
	Order.reserve(F.Root.GetControlCount());
	for (std::size_t I = 0; I < F.Root.GetControlCount(); ++I)
	{
		auto& Child = F.Root.GetControl(I);
		if (&Child != &Live && &Child != &Expired && &Child != &Label)
			Order.emplace_back(Child);
	}
	Order.emplace_back(Live);
	Order.emplace_back(Expired);
	Order.emplace_back(Label);
	F.Root.ReorderControls(Order);
	const auto AfterReorder = Observe("after-reorder");
	Actions.Erase(Source);
	Actions.Update();
	const auto ExpiredWindow = Expired.GetHandle();
	const auto AfterExpiration = Observe("after-expiration");
	CHECK(Throws<std::logic_error>(
		[&]
		{
			(void)Expired.GetCaption();
		}));
	CHECK(Detail::TFormMnemonicAccess::CaptionKey(Expired) == L'R' && !IsWindowEnabled(ExpiredWindow));
	const auto BeforePush = Observe("before-push");
	CHECK(Dispatch(L'r') && LiveClicks == 1 && ExpiredClicks == 0);
	const auto AfterPush = Observe("after-push");
	CHECK(Detail::TFormMnemonicAccess::Target(Label).Get() == &Live);
	const auto BeforeLabel = Observe("before-label");
	CHECK(Dispatch(L'n') && LiveClicks == 1 && ExpiredClicks == 0 && Expired.GetHandle() == ExpiredWindow);
	const auto AfterLabel = Observe("after-label");
	CHECK(RunnerDesktopPreserved(DesktopBefore, BeforeCreate));
	CHECK(RunnerDesktopPreserved(BeforeCreate, AfterCreate));
	CHECK(RunnerDesktopPreserved(AfterCreate, AfterReorder));
	CHECK(RunnerDesktopPreserved(AfterReorder, AfterExpiration));
	CHECK(RunnerDesktopPreserved(AfterExpiration, BeforePush));
	CHECK(RunnerDesktopPreserved(AfterPush, BeforeLabel));
	CHECK(RunnerDesktopPreserved(BeforeLabel, AfterLabel));
	if (Failures == FailuresBefore)
		std::puts(
			"CHECKED_EXPIRED_PUSH_MNEMONIC lower_owner=1 strict_caption_refusal=1 installed_key=1 disabled_skip=1 duplicate_live=1 label_target=1 native_focus_transfer=unrun");
	F.Clean();
}

void CheckBoxRadioActions()
{
	TCheckedFixture F;
	auto& List = F.Root.Create<TActionList>();
	F.Root.SetActionList(TComponentRef<TActionList>(List));
	auto& CheckAction = List.Add();
	auto& FirstAction = List.Add();
	auto& SecondAction = List.Add();
	CheckAction.Caption = L"&Action check";
	CheckAction.Hint = L"Action hint";
	F.Check.SetState(TCheckBoxState::Grayed);
	F.Check.SetAction(TComponentRef<TAction>(CheckAction));
	F.First.SetAction(TComponentRef<TAction>(FirstAction));
	F.Second.SetAction(TComponentRef<TAction>(SecondAction));
	CHECK(F.Check.GetState() == TCheckBoxState::Unchecked && F.Check.GetLocalState() == TCheckBoxState::Grayed);
	CHECK(std::get<std::int64_t>(TCheckBox::StaticClass().FindProperty("State")->Get(F.Check)) == 2);
	CHECK(Throws<std::logic_error>(
		[&]
		{
			F.Check.SetChecked(true);
		}));
	CHECK(Throws<std::logic_error>(
		[&]
		{
			F.First.SetChecked(true);
		}));
	unsigned Executions = 0;
	CheckAction.GetOnExecute().BindRuntime(F.Root,
		[&](TComponent&)
		{
			++Executions;
			CheckAction.SetChecked(!CheckAction.GetChecked());
		});
	F.Realize();
	NativeSendMessage(F.Check.GetHandle(), BM_CLICK, 0, 0);
	CHECK(Executions == 1 && F.Check.GetChecked() && F.Check.GetLocalState() == TCheckBoxState::Grayed && F.Changes == 0 && F.Clicks == 0);
	CHECK(NativeSendMessage(F.Check.GetHandle(), BM_GETCHECK, 0, 0) == BST_CHECKED);
	FirstAction.SetChecked(true);
	CHECK(F.First.GetChecked() && !F.Second.GetChecked());
	CHECK(Throws<std::invalid_argument>(
			  [&]
			  {
				  SecondAction.SetChecked(true);
			  }) &&
		!SecondAction.GetChecked() && F.First.GetChecked());
	CHECK(F.RadioChanges == 0 && F.RadioClicks == 0);
	FirstAction.SetChecked(false);
	SecondAction.SetChecked(true);
	CHECK(F.Second.GetChecked());
	F.First.SetAction({});
	const auto Before = F.RadioClicks;
	NativeSendMessage(F.First.GetHandle(), BM_CLICK, 0, 0);
	CHECK(!F.First.GetChecked() && F.Second.GetChecked() && F.RadioClicks == Before);
	CHECK(Throws<std::invalid_argument>(
			  [&]
			  {
				  F.First.SetLocalChecked(true);
			  }) &&
		!F.First.GetLocalChecked() && F.Second.GetChecked());
	F.First.SetLocalChecked(false);
	SecondAction.SetChecked(false);
	F.Second.SetLocalChecked(true);
	const auto BeforeChanges = F.RadioChanges;
	NativeSendMessage(F.First.GetHandle(), BM_CLICK, 0, 0);
	CHECK(F.First.GetChecked() && !F.Second.GetLocalChecked() && !SecondAction.GetChecked() && F.RadioClicks == Before + 1 &&
		F.RadioChanges == BeforeChanges + 1);
	CHECK(NativeSendMessage(F.First.GetHandle(), BM_GETCHECK, 0, 0) == BST_CHECKED &&
		NativeSendMessage(F.Second.GetHandle(), BM_GETCHECK, 0, 0) == BST_UNCHECKED);
	F.Second.SetAction({});
	CHECK(!F.Second.GetChecked());
	F.First.SetLocalChecked(true);
	CHECK(F.First.GetLocalChecked() && !F.Second.GetLocalChecked());
	F.First.SetLocalChecked(false);
	F.Check.SetLocalState(TCheckBoxState::Unchecked);
	CHECK(F.Check.GetChecked() && F.Changes == 0);
	F.Check.SetAction({});
	CHECK(!F.Check.GetChecked() && F.Check.GetCaption() == F.Check.GetLocalCaption());
	F.Check.SetAction(TComponentRef<TAction>(CheckAction));
	CheckAction.GetOnUpdate().BindRuntime(F.Root,
		[&](TComponent&)
		{
			F.Check.SetAction({});
		});
	NativeSendMessage(F.Check.GetHandle(), BM_CLICK, 0, 0);
	CHECK(Executions == 1 && F.Clicks == 0 && !F.Check.GetAction().GetIdentity());
	CheckAction.GetOnUpdate().Clear();
	F.Check.SetAction(TComponentRef<TAction>(CheckAction));
	const auto Identity = CheckAction.GetIdentity();
	List.Erase(CheckAction);
	CHECK(!F.Check.GetAction() && F.Check.GetAction().GetIdentity() == Identity);
	NativeSendMessage(F.Check.GetHandle(), BM_CLICK, 0, 0);
	CHECK(Executions == 1 && F.Clicks == 0 && F.Changes == 0);
	F.Clean();
}
