void VerifyCheckedControls(TWorkbenchForm& Root)
{
	auto& F = Root.FormFields;
	auto& Check = *F.Field_TriState.Get();
	auto& First = *F.Field_PrimaryRadio.Get();
	auto& Second = *F.Field_SecondaryRadio.Get();
	auto& Group = *F.Field_RadioModes.Get();
	Require(
		First.GetParent() == F.Field_Features.Get() && Second.GetParent() == F.Field_Features.Get() && Check.GetParent() == F.Field_Features.Get(),
		"Checked controls visual grouping differs");
	Require(Check.GetState() == TCheckBoxState::Grayed && Check.GetAllowGrayed() && Check.GetAutoCheck() && !First.GetChecked() &&
			Second.GetChecked() && Group.GetItemIndex() == 1 && Group.GetColumns() == 2 && Group.GetItems().GetCount() == 3,
		"Authored checked configuration differs");
	const auto Click = [](TWinControl& C)
	{
		SendMessageW(C.GetHandle(), BM_CLICK, 0, 0);
	};
	const auto ItemClick = [&](int Index)
	{
		const auto W = GetDlgItem(Group.GetHandle(), Index + 1);
		Require(W != nullptr, "RadioGroup native item missing");
		SendMessageW(W, BM_CLICK, 0, 0);
	};
	const auto Exact = [&](std::size_t Begin, std::initializer_list<std::string_view> Names)
	{
		Require(Root.Trace.size() == Begin + Names.size(), "Checked event count differs");
		for (const auto Name : Names)
		{
			const auto& E = Root.Trace[Begin++];
			Require(E.Symbol == Name, "Checked event order differs");
			const auto& R = Root.Receipts.at(E.Symbol);
			Require(E.Sender == R.Sender, "Checked typed sender differs");
		}
	};
	auto Begin = Root.Trace.size();
	Check.SetState(TCheckBoxState::Unchecked);
	Check.SetAutoCheck(false);
	Click(Check);
	Check.SetAutoCheck(true);
	Click(Check);
	Click(Check);
	Click(Check);
	Exact(Begin,
		{ "TriState_OnClick", "TriState_OnChange", "TriState_OnClick", "TriState_OnChange", "TriState_OnClick", "TriState_OnChange",
			"TriState_OnClick" });
	const std::array States{ TCheckBoxState::Unchecked, TCheckBoxState::Grayed, TCheckBoxState::Grayed, TCheckBoxState::Checked,
		TCheckBoxState::Checked, TCheckBoxState::Unchecked, TCheckBoxState::Unchecked };
	for (std::size_t I = 0; I < States.size(); ++I)
		Require(Root.Trace[Begin + I].CheckState == States[I], "Callback check state differs");
	First.SetChecked(true);
	Begin = Root.Trace.size();
	Click(Second);
	Click(Second);
	First.SetAutoCheck(false);
	Click(First);
	Exact(Begin, { "PrimaryRadio_OnChange", "SecondaryRadio_OnChange", "SecondaryRadio_OnClick", "SecondaryRadio_OnClick", "PrimaryRadio_OnClick" });
	for (std::size_t I = Begin; I < Root.Trace.size(); ++I)
		Require(
			!Root.Trace[I].First && Root.Trace[I].Second && Root.Trace[I].FirstNative == BST_UNCHECKED && Root.Trace[I].SecondNative == BST_CHECKED,
			"Radio cohort was not complete before callbacks");
	Group.SetItemIndex({});
	Begin = Root.Trace.size();
	ItemClick(0);
	ItemClick(0);
	Exact(Begin, { "RadioModes_OnSelectionChange", "RadioModes_OnClick", "RadioModes_OnClick" });
	for (std::size_t I = Begin; I < Root.Trace.size(); ++I)
		Require(Root.Trace[I].GroupIndex == 0, "RadioGroup callback index differs");
	Begin = Root.Trace.size();
	const auto Items = Group.GetItems();
	Group.SetItemIndex(2);
	Group.SetColumns(1);
	std::vector<std::wstring_view> ItemViews;
	ItemViews.reserve(Items.GetCount());
	for (std::size_t I = 0; I < Items.GetCount(); ++I)
		ItemViews.push_back(Items.GetItem(I));
	Group.SetItems(ItemViews, 1);
	Group.SetColumns(2);
	Require(Root.Trace.size() == Begin, "Programmatic RadioGroup write invoked a handler");
	auto& Action = *Dcl::GetFormComponent<Dcl::TAction>(*F.Field_Actions.Get(), "Run").Get();
	const auto OriginalChecked = Action.GetChecked();
	Action.SetChecked(false);
	for (auto* C : std::array<TButtonControl*, 3>{ &Check, &First, &Second })
		C->SetAction(TComponentRef<TAction>(Action));
	Begin = Root.Trace.size();
	Click(Check);
	Exact(Begin, { "Run_OnUpdate", "Run_OnExecute" });
	Require(!Check.GetChecked() && !First.GetChecked() && !Second.GetChecked(), "Bound Action projection differs");
	for (auto* C : std::array<TButtonControl*, 3>{ &Check, &First, &Second })
		C->SetAction({});
	auto& Temporary = F.Field_Actions.Get()->Add();
	Check.SetAction(TComponentRef<TAction>(Temporary));
	F.Field_Actions.Get()->Erase(Temporary);
	Begin = Root.Trace.size();
	Click(Check);
	Require(Root.Trace.size() == Begin, "Expired Action fell back to a local event");
	Check.SetAction({});
	Begin = Root.Trace.size();
	Action.SetChecked(OriginalChecked);
	Check.SetState(TCheckBoxState::Grayed);
	First.SetAutoCheck(true);
	First.SetChecked(false);
	Second.SetChecked(true);
	Require(Root.Trace.size() == Begin, "Restoring configured states invoked a handler");
	std::puts(
		"WORKBENCH_CHECKED_NATIVE check=cycle_and_manual radio=cohort_and_repeat group=change_then_click action=exclusive expired=no_fallback setters=quiet");
}
