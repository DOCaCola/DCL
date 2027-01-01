void CheckBoxRadioDesigner()
{
	TFixture F;
	const auto& Catalog = Access::Catalog(*F.Shell);
	std::vector<unsigned> Icons;
	for (const auto Class : { "TCheckBox", "TRadioButton", "TGroupBox", "TRadioGroup" })
	{
		const auto& Entry = Catalog.Find(Class);
		CHECK(Entry.IsPlaceable() && Entry.IsVisual() && !Entry.TrayItem);
		CHECK(Entry.IconResource && LoadImageW(Entry.ResourceModule, MAKEINTRESOURCEW(Entry.IconResource), IMAGE_ICON, 16, 16, LR_SHARED));
		Icons.push_back(Entry.IconResource);
	}
	std::sort(Icons.begin(), Icons.end());
	CHECK(std::adjacent_find(Icons.begin(), Icons.end()) == Icons.end());
	CHECK(!Catalog.GetFormCatalog().Find("TButtonControl"));
	auto Edit = F.Session().BeginEdit("Checked family");
	const auto Frame = Edit.Insert("TGroupBox", F.Root(), F.Root(), "Frame", false);
	const auto Check = Edit.Insert("TCheckBox", F.Root(), Frame, "Check", false);
	const auto First = Edit.Insert("TRadioButton", F.Root(), Frame, "First", false, std::array{ TFormProperty("Checked", true) });
	const auto Second = Edit.Insert("TRadioButton", F.Root(), Frame, "Second", false);
	const auto Group = Edit.Insert("TRadioGroup", F.Root(), F.Root(), "Choices", false,
		std::array{ TFormProperty("Items", ListFixture::Strings({ "a", "b", "c" })), TFormProperty("ItemIndex", std::int64_t{ 1 }) });
	CHECK(F.Session().Commit(std::move(Edit)));
	Access::Select(*F.Shell, Check);
	Access::Settle(*F.Shell);
	auto& Grid = F.Control<TPropertyGrid>("PropertiesGrid");
	CHECK(F.Row("State").Editor == TPropertyEditorKind::Choice && F.Choices("State").size() == 3 && !Grid.FindRow("property:Checked"));
	const auto Choose = [&](std::string_view Property, std::wstring_view Token)
	{
		CHECK(Grid.SelectRow("property:" + std::string(Property)) && Grid.BeginEdit());
		const auto Choices = F.Choices(Property);
		const auto At = std::find_if(Choices.begin(), Choices.end(),
			[&](const auto& C)
			{
				return C.Token == Token;
			});
		CHECK(At != Choices.end());
		if (At == Choices.end())
			throw TScenarioFailure{};
		auto& Combo = dynamic_cast<Dcl::Detail::TGridPickEdit&>(*Grid.GetEditControl());
		Combo.SetSelectedIndex(static_cast<std::size_t>(At - Choices.begin()));
		NativeSendMessage(Combo.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
		Access::Settle(*F.Shell);
		CHECK(!Grid.HasPendingEdit());
	};
	Choose("State", L"2");
	CHECK(F.Row("AllowGrayed").Value == L"false");
	auto Preview = Access::Preview(*F.Shell).GetReference<TCheckBox>(Check);
	CHECK(Preview && Preview.Get()->GetState() == TCheckBoxState::Grayed);
	NativeSendMessage(Preview.Get()->GetHandle(), BM_CLICK, 0, 0);
	NativeSendMessage(Preview.Get()->GetHandle(), BM_SETCHECK, BST_CHECKED, 0);
	CHECK(
		Preview.Get()->GetState() == TCheckBoxState::Grayed && NativeSendMessage(Preview.Get()->GetHandle(), BM_GETCHECK, 0, 0) == BST_INDETERMINATE);
	Access::Select(*F.Shell, Second);
	Access::Settle(*F.Shell);
	const auto Before = F.Snapshot();
	const auto Undo = F.Session().GetUndoCount();
	Choose("Checked", L"true");
	CHECK(F.Session().GetUndoCount() == Undo + 1);
	auto FirstPreview = Access::Preview(*F.Shell).GetReference<TRadioButton>(First),
		 SecondPreview = Access::Preview(*F.Shell).GetReference<TRadioButton>(Second);
	CHECK(!FirstPreview.Get()->GetChecked() && SecondPreview.Get()->GetChecked());
	CHECK(F.Session().Undo());
	Access::Settle(*F.Shell);
	CHECK(F.Snapshot().GetDocument() == Before.GetDocument());
	CHECK(F.Session().Redo());
	Access::Settle(*F.Shell);
	Access::Select(*F.Shell, Group);
	Access::Settle(*F.Shell);
	CHECK(F.Row("Items").Editor == TPropertyEditorKind::Dialog);
	const auto Saved = F.Snapshot();
	F.Items(
		[&](TStringListDialog& D)
		{
			CHECK(D.GetHandle() != F.Shell->GetHandle() && !(GetWindowLongPtrW(D.GetHandle(), GWL_STYLE) & WS_CHILD) &&
				GetWindow(D.GetHandle(), GW_OWNER) == F.Shell->GetHandle());
			NativeSendMessage(Detail::TStringListDialogAccess::Cancel(D).GetHandle(), BM_CLICK, 0, 0);
		});
	CHECK(F.Snapshot().GetDocument() == Saved.GetDocument());
	F.Items(TStringList(std::array<std::wstring_view, 2>{ L"changed", L"items" }));
	auto GroupPreview = Access::Preview(*F.Shell).GetReference<TRadioGroup>(Group);
	CHECK(GroupPreview.Get()->GetItems().GetCount() == 2 && !GroupPreview.Get()->GetItemIndex());
	const auto Child = GetDlgItem(GroupPreview.Get()->GetHandle(), 1);
	CHECK(Child);
	NativeSendMessage(Child, BM_CLICK, 0, 0);
	NativeSendMessage(Child, BM_SETCHECK, BST_CHECKED, 0);
	CHECK(!GroupPreview.Get()->GetItemIndex() && NativeSendMessage(Child, BM_GETCHECK, 0, 0) == BST_UNCHECKED);
	auto Refused = F.Session().BeginEdit("Radio group rejects child");
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Refused.Insert("TButton", F.Root(), Group, "Forbidden", false);
		}));
	const auto CopyItems = GroupPreview.Get()->GetItems();
	const auto CopySource = F.Snapshot();
	F.Click(K::Copy);
	F.Click(K::Paste);
	const auto Copy = Access::Selected(*F.Shell);
	CHECK(Copy != Group);
	auto CopyPreview = Access::Preview(*F.Shell).GetReference<TRadioGroup>(Copy);
	CHECK(CopyPreview.Get()->GetItems() == CopyItems);
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == CopySource.GetDocument());
	CheckGroupContentLayout(Access::Preview(*F.Shell).GetRoot());
	CHECK(!F.App.GetLastException() && !F.App.GetLastDeferredFailure());
}
