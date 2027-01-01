void SelectionModesDesigner()
{
	TFixture F;
	auto Edit = F.Session().BeginEdit("Selection modes");
	const auto Id = Edit.Insert("TListBox", F.Root(), F.Root(), "ModeList", true,
		std::array{ TFormProperty{ "Items", ListFixture::Strings({ "a", "b", "c", "d" }) }, TFormProperty{ "SelectionMode", std::int64_t{ 3 } },
			TFormProperty{ "SelectedIndices", TIndexSet{ 1, 3 } } });
	CHECK(F.Session().Commit(std::move(Edit)));
	Access::Select(*F.Shell, Id);
	Access::Settle(*F.Shell);
	auto& Grid = F.Control<TPropertyGrid>("PropertiesGrid");
	CHECK(!Grid.FindRow("property:SelectedIndex") && F.Row("SelectedIndices").Value == L"1,3");
	CHECK(F.Row("SelectionMode").Editor == TPropertyEditorKind::Choice && F.Choices("SelectionMode").size() == 4);
	F.Type("SelectedIndices", L"0,2");
	F.Commit();
	CHECK(F.Row("SelectedIndices").Value == L"0,2");
	const auto Before = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	F.Type("SelectedIndices", L"2,0");
	F.Commit();
	CHECK(Grid.HasPendingEdit() && F.Session().GetUndoCount() == History && F.Snapshot().GetDocument() == Before.GetDocument());
	F.Cancel();
	const auto Choose = [&](std::wstring_view Token)
	{
		CHECK(Grid.SelectRow("property:SelectionMode") && Grid.BeginEdit());
		const auto Choices = F.Choices("SelectionMode");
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
	Choose(L"1");
	CHECK(F.Row("SelectedIndices").Value == L"0" && F.Session().GetUndoCount() == History + 1);
	CHECK(F.Session().Undo());
	Access::Select(*F.Shell, Id);
	Access::Settle(*F.Shell);
	CHECK(F.Snapshot().GetDocument() == Before.GetDocument() && F.Row("SelectedIndices").Value == L"0,2");
	CHECK(F.Session().Redo());
	Access::Select(*F.Shell, Id);
	Access::Settle(*F.Shell);
	CHECK(F.Row("SelectedIndices").Value == L"0");
	Choose(L"2");
	F.Type("SelectedIndices", L"1,3");
	F.Commit();
	auto Preview = Access::Preview(*F.Shell).GetReference<TListBox>(Id);
	CHECK(Preview);
	CHECK((Preview.Get()->GetSelectedIndices() == TIndexSet{ 1, 3 } && Preview.Get()->GetCurrentIndices() == TIndexSet{ 1, 3 }));
	const auto Window = Preview.Get()->GetHandle();
	for (const UINT Message : { LB_SETSEL, LB_SELITEMRANGE, LB_SELITEMRANGEEX, LB_SETCARETINDEX, LB_SETANCHORINDEX })
		NativeSendMessage(Window, Message, 0, 0);
	CHECK((Preview.Get()->GetCurrentIndices() == TIndexSet{ 1, 3 }));
	const auto Saved = F.Snapshot();
	F.Click(K::Copy);
	F.Click(K::Paste);
	const auto Copy = Access::Selected(*F.Shell);
	CHECK(Copy != Id);
	auto CopyPreview = Access::Preview(*F.Shell).GetReference<TListBox>(Copy);
	CHECK(CopyPreview);
	CHECK((CopyPreview.Get()->GetSelectedIndices() == TIndexSet{ 1, 3 } && CopyPreview.Get()->GetSelectionMode() == TSelectionMode::MultiSimple));
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Saved.GetDocument());
	Access::Select(*F.Shell, Id);
	Access::Settle(*F.Shell);
	Choose(L"0");
	CHECK(F.Row("SelectedIndices").Value.empty());
	const auto None = F.Snapshot();
	F.Type("SelectedIndices", L"0");
	F.Commit();
	CHECK(Grid.HasPendingEdit() && F.Snapshot().GetDocument() == None.GetDocument());
	F.Cancel();
	CHECK(!F.App.GetLastException() && !F.App.GetLastDeferredFailure());
}
