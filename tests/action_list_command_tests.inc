void ActionAdmission(TFixture& F)
{
	using Access = Detail::TCommandTestAccess;
	const auto Counts = Access::Counts();
	TClassRegistry Registry;
	RegisterWindowsClasses(Registry);
	auto Created = Registry.Create("TActionList", TConstructionContext(F.Ui));
	auto& List = dynamic_cast<TActionList&>(*Created);
	auto Pending = Registry.Create("TAction", TConstructionContext(F.Ui));
	auto* Action = dynamic_cast<TAction*>(Pending.get());
	CHECK(Action && Action->GetActionId() == 0);
	Action->SetName("First");
	List.Adopt(std::move(Pending));
	CHECK(!Pending && List.GetActionCount() == 1 && List.GetAction(0).GetIdentity() == Action->GetIdentity() && Action->GetActionId() == 0x1000 &&
		List.Find(0x1000).Get() == Action);
	auto& Second = List.Create<TAction>();
	Second.SetName("Second");
	Second.SetShortcut(TShortcut{ 'S', true });
	CHECK(Second.GetActionId() == 0x1001 && List.GetActionCount() == 2);
	auto Wrong = MakeComponent<TComponent>(TConstructionContext(F.Ui));
	const auto WrongId = Wrong->GetIdentity();
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			List.Adopt(std::move(Wrong));
		}));
	CHECK(Wrong && Wrong->GetIdentity() == WrongId && !Wrong->GetOwner() && List.GetActionCount() == 2);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Second.Create<TComponent>();
		}));
	auto Orphan = MakeComponent<TAction>(TConstructionContext(F.Ui));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			F.Form->Adopt(std::move(Orphan));
		}));
	CHECK(Orphan && !Orphan->GetOwner() && !Orphan->Execute());
	auto Panel = MakeComponent<TPanel>(TConstructionContext(F.Ui));
	auto Plain = MakeComponent<TComponent>(TConstructionContext(F.Ui));
	for (TComponent* Owner : { static_cast<TComponent*>(F.Form.get()), static_cast<TComponent*>(Panel.get()), Plain.get() })
	{
		auto Candidate = MakeComponent<TAction>(TConstructionContext(F.Ui));
		const auto Id = Candidate->GetIdentity();
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				TAction::StaticClass().ValidateOwner(GetBuiltinFormComponents()->Describe(*Owner));
			}));
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				Owner->Adopt(std::move(Candidate));
			}));
		CHECK(Candidate && Candidate->GetIdentity() == Id && !Candidate->GetOwner() && Candidate->GetActionId() == 0);
	}
	TAction::StaticClass().ValidateOwner(TActionList::StaticClass());
	CHECK(List.GetActionCount() == 2 && Action->GetOwner() == &List);
	auto Duplicate = MakeComponent<TAction>(TConstructionContext(F.Ui));
	Duplicate->SetShortcut(TShortcut{ 'S', true });
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			List.Adopt(std::move(Duplicate));
		}));
	CHECK(Duplicate && Duplicate->GetActionId() == 0 && List.GetActionCount() == 2);
	auto Removed = List.Extract(*Action);
	CHECK(!List.Find(0x1000) && List.GetActionCount() == 1 && Action->GetActionId() == 0 && !Action->GetActionList());
	List.Adopt(std::move(Removed));
	CHECK(Action->GetActionId() == 0x1002 && List.GetAction(1).GetIdentity() == Action->GetIdentity());
	const auto& Type = TAction::StaticClass();
	const auto* Shortcut = Type.FindProperty("Shortcut");
	unsigned Chords = 0;
	for (std::uint16_t Key = 1; Key <= 255; ++Key)
		for (unsigned Mask = 0; Mask < 8; ++Mask)
		{
			const TShortcut S{ Key, (Mask & 1) != 0, (Mask & 2) != 0, (Mask & 4) != 0 };
			try
			{
				Action->SetShortcut(S);
			}
			catch (const std::invalid_argument&)
			{
				continue;
			}
			const auto Encoded = std::get<std::wstring>(Shortcut->Get(*Action));
			Action->SetShortcut({});
			Shortcut->Set(*Action, Encoded);
			CHECK(Action->GetShortcut() == S);
			CHECK(std::get<std::wstring>(Shortcut->Get(*Action)) == Encoded);
			++Chords;
		}
	CHECK(Chords > 500);
	Shortcut->Set(*Action, std::wstring{});
	CHECK(!Action->GetShortcut());
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Type.FindProperty("Caption")->Set(List, std::wstring(L"wrong"));
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Type.FindEvent("OnExecute")->Get(List);
		}));
	CHECK(Throws<std::out_of_range>(
		[&]
		{
			Type.FindProperty("ImageIndex")->Set(*Action, std::int64_t{ INT64_MAX });
		}));
	CHECK(Action->GetImageIndex() == -1);
	auto Host = MakeComponent<TForm>(TConstructionContext(F.Ui));
	Host->SetActionList(TComponentRef<TActionList>(List));
	CHECK(Host->GetActionList().Get() == &List && List.GetForm().Get() == Host.get() && !List.GetAcceleratorHandle());
	CHECK(Access::Counts().TablesCreated == Counts.TablesCreated);
	Host->SetActionList(Host->GetActionList());
	CHECK(Access::Counts().TablesCreated == Counts.TablesCreated);
	auto OtherHost = MakeComponent<TForm>(TConstructionContext(F.Ui));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			OtherHost->SetActionList(TComponentRef<TActionList>(List));
		}));
	CHECK(Host->GetActionList().Get() == &List && !OtherHost->GetActionList());
	Host->SetActionList({});
	CHECK(!Host->GetActionList() && !List.GetForm());
	TUiContext Foreign;
	auto ForeignList = MakeComponent<TActionList>(TConstructionContext(Foreign));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Host->SetActionList(TComponentRef<TActionList>(*ForeignList));
		}));
	auto DesignForm = MakeComponent<TForm>(TConstructionContext(F.Ui, TConstructionMode::Design()));
	auto& DesignList = DesignForm->Create<TList>();
	auto& DesignAction = DesignList.Create<TAction>();
	DesignAction.SetShortcut(TShortcut{ 'D', true });
	unsigned Calls = 0;
	DesignAction.GetOnExecute().BindRuntime(*DesignForm,
		[&](TComponent&)
		{
			++Calls;
		});
	DesignAction.GetOnUpdate().BindRuntime(*DesignForm,
		[&](TComponent&)
		{
			++Calls;
		});
	DesignForm->SetActionList(TComponentRef<TActionList>(DesignList));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Host->SetActionList(TComponentRef<TActionList>(DesignList));
		}));
	const auto Inert = [&]
	{
		CHECK(DesignAction.GetActionId() == 0 && !DesignList.Find(0));
		CHECK(!DesignAction.Execute() && !DesignList.Execute(0x1000));
		DesignList.Update();
		DesignAction.Update();
		DesignList.Invalidate();
		DesignList.RebuildAccelerators();
		CHECK(Calls == 0 && DesignList.Attempts == 0 && !DesignList.GetAcceleratorHandle() && Access::Counts().TablesCreated == Counts.TablesCreated);
	};
	Inert();
	auto& Canvas = F.Form->Create<TDesignSurface>();
	Canvas.Parent = F.Form.get();
	Canvas.Realize();
	Canvas.Attach(*DesignForm);
	Canvas.RefreshView();
	Inert();
	SendMessageW(DesignForm->GetHandle(), WM_COMMAND, MAKEWPARAM(0x1000, 1), 0);
	Inert();
	Canvas.Detach();
	Inert();
	CHECK(!F.App.GetLastException());
}

void ActionAutoCheck()
{
	TFixture F(TDesktopPolicy::Visible);
	auto& Form = *F.Form;
	auto& Action = F.Action;
	auto& Bar = Form.Create<TToolBar>();
	Bar.Parent = &Form;
	Bar.SetShowCaptions(true);
	auto& Tool = Bar.AddItem(TToolBarButtonStyle::Check);
	Tool.SetAction(TComponentRef<TAction>(Action));
	Bar.Realize();
	auto& Box = Form.Create<TCheckBox>();
	Box.Parent = &Form;
	Box.SetAction(TComponentRef<TAction>(Action));
	Box.Realize();
	const auto CheckViews = [&](bool Expected)
	{
		CHECK(Action.Checked == Expected && F.Item.GetChecked() == Expected && Tool.GetChecked() == Expected && Box.GetChecked() == Expected);
		CHECK(bool(F.NativeItem().fState & MFS_CHECKED) == Expected);
		CHECK(bool(SendMessageW(Bar.GetHandle(), TB_ISBUTTONCHECKED, Tool.GetNativeCommandId(), 0)) == Expected);
		CHECK(SendMessageW(Box.GetHandle(), BM_GETCHECK, 0, 0) == (Expected ? BST_CHECKED : BST_UNCHECKED));
		CHECK(Box.GetLocalState() == TCheckBoxState::Unchecked && !Tool.GetLocalChecked());
	};
	CHECK(!Action.AutoCheck && Action.Execute());
	CheckViews(false);
	const std::array Changes{ TPropertyAssignment{ "AutoCheck", true } };
	TAction::StaticClass().PrepareEdit(Action, Changes).Apply();
	CHECK(Action.AutoCheck);
	std::vector<bool> Seen;
	Action.GetOnExecute().BindRuntime(Form,
		[&](TComponent&)
		{
			Seen.push_back(Action.Checked);
		});
	F.QueueKey(Form.GetHandle(), 'Q', true);
	F.App.ProcessMessages();
	F.Keyboard.Restore();
	CheckViews(true);
	SendMessageW(Form.GetHandle(), WM_COMMAND, MAKEWPARAM(F.Item.GetNativeCommandId(), 0), 0);
	CheckViews(false);
	SendMessageW(Form.GetHandle(), WM_COMMAND, MAKEWPARAM(Tool.GetNativeCommandId(), 0), reinterpret_cast<LPARAM>(Bar.GetHandle()));
	CheckViews(true);
	SendMessageW(Box.GetHandle(), BM_CLICK, 0, 0);
	CheckViews(false);
	CHECK(Seen == std::vector<bool>({ true, false, true, false }));
	Action.Enabled = false;
	CHECK(!Action.Execute() && Seen.size() == 4);
	CheckViews(false);
	Action.Enabled = true;
	F.List.Before = [](TActionId)
	{
		return false;
	};
	CHECK(!Action.Execute() && Seen.size() == 4);
	CheckViews(false);
	F.List.Before = {};
	auto& Other = F.List.Add();
	Action.GroupIndex = 5;
	Other.GroupIndex = 5;
	Other.Checked = true;
	CHECK(Action.Execute() && !Other.Checked);
	CheckViews(true);
	CHECK(Action.Execute() && !Other.Checked && Seen.size() == 6 && Seen.back());
	CheckViews(true);
	Other.Checked = true;
	CheckViews(false);
	Action.GetOnUpdate().BindRuntime(Form,
		[&](TComponent&)
		{
			CHECK(!Action.Execute());
		});
	CHECK(!Action.Execute() && Seen.size() == 6 && Other.Checked);
	CheckViews(false);
	Action.GetOnUpdate().BindRuntime(Form,
		[&](TComponent&)
		{
			Action.Checked = false;
		});
	Action.GetOnExecute().BindRuntime(Form,
		[&](TComponent&)
		{
			Seen.push_back(Action.Checked);
			CHECK(!Action.Execute());
		});
	Action.GroupIndex = 0;
	Action.Checked = true;
	CHECK(Action.Execute() && Seen.size() == 7 && Seen.back());
	CheckViews(true);
	CHECK(!F.App.GetLastException() && F.DeferredHistoryUnchanged());
}

void LiveShortcutSet()
{
	TFixture F;
	auto& Other = F.List.Add();
	Other.SetShortcut(TShortcut{ 'Q', true, true });
	const auto Table = F.List.GetAcceleratorHandle();
	const auto Before = Detail::TCommandTestAccess::Counts().ShortcutValidations;
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Other.SetShortcut(F.Action.GetShortcut());
		}));
	CHECK(Detail::TCommandTestAccess::Counts().ShortcutValidations == Before + 1);
	CHECK(F.List.GetAcceleratorHandle() == Table);
	std::array<ACCEL, 2> Entries{};
	CHECK(CopyAcceleratorTableW(Table, Entries.data(), 2) == 2);
	CHECK(Entries[0].cmd == F.Action.GetActionId() && Entries[1].cmd == Other.GetActionId() && Entries[0].key == 'Q' && Entries[1].key == 'Q' &&
		(Entries[0].fVirt ^ Entries[1].fVirt) == FSHIFT);
	const std::array Values{ TPropertyAssignment{ "Shortcut", std::wstring(L"Ctrl+Alt+W") } };
	const auto Prior = Detail::TCommandTestAccess::Counts().ShortcutValidations;
	auto Edit = TAction::StaticClass().PrepareEdit(Other, Values);
	CHECK(Detail::TCommandTestAccess::Counts().ShortcutValidations == Prior + 1);
	F.Action.SetShortcut(TShortcut{ 'W', true, false, true });
	CHECK(!Edit.IsCurrent() &&
		Throws<std::logic_error>(
			[&]
			{
				Edit.Apply();
			}));
}
