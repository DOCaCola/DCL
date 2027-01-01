void DesignerCheckedItems()
{
	TFixture F;
	for (const auto* Class : { "TCheckListBox", "TCheckGroup", "TCheckComboBox" })
	{
		F.Select(F.Root());
		DesignerToolboxInput(*F.Shell, Class);
		F.Pointer(F.Root(), std::string_view(Class) == "TCheckGroup" ? 184 : 32, std::string_view(Class) == "TCheckComboBox" ? 200 : 48);
		Access::Settle(*F.Shell);
		const auto Id = Access::Selected(*F.Shell);
		EditCheckedItems(F, "Items",
			[](TForm& D)
			{
				AddCheckedEditorRows(D);
				CheckedEditorButton(D, "OK");
			});
		const auto Before = F.Snapshot();
		const auto Undo = F.Session().GetUndoCount();
		EditCheckedItems(F, "CheckedIndices",
			[](TForm& D)
			{
				ChooseCheckedEditorRow(D, 1);
				ToggleCheckedEditorRow(D);
				CheckedEditorButton(D, "OK");
			});
		const auto After = F.Snapshot();
		CHECK(F.Session().GetUndoCount() == Undo + 1);
		CHECK(std::get<TFormStringList>(Value(Node(After.GetDocument(), Id), "Items")) ==
			std::get<TFormStringList>(Value(Node(Before.GetDocument(), Id), "Items")));
		CHECK(std::get<TIndexSet>(Value(Node(After.GetDocument(), Id), "CheckedIndices")) == TIndexSet{ 1 });
		F.Click(K::Undo);
		CHECK(F.Snapshot().GetDocument() == Before.GetDocument());
		F.Click(K::Redo);
		CHECK(F.Snapshot().GetDocument() == After.GetDocument());
		EditCheckedItems(F, "DisabledIndices",
			[](TForm& D)
			{
				ChooseCheckedEditorRow(D, 1);
				CheckedEditorButton(D, "MoveUp");
				CheckedEditorButton(D, "Cancel");
			});
		CHECK(F.Snapshot().GetDocument() == After.GetDocument());
		EditCheckedItems(F, "Items",
			[](TForm& D)
			{
				ChooseCheckedEditorRow(D, 1);
				CheckedEditorButton(D, "MoveUp");
				CheckedEditorButton(D, "OK");
			});
		CHECK(std::get<TIndexSet>(Value(Node(F.Snapshot().GetDocument(), Id), "CheckedIndices")) == TIndexSet{ 0 });
		const auto Original = F.Snapshot().GetDocument();
		F.Click(K::Copy);
		F.Select(F.Root());
		F.Click(K::Paste);
		const auto Pasted = Access::Selected(*F.Shell);
		const auto Copy = F.Snapshot().GetDocument();
		CHECK(Pasted != Id && Node(Copy, Pasted).Class == Class);
		CHECK(std::get<TFormStringList>(Value(Node(Copy, Pasted), "Items")) == std::get<TFormStringList>(Value(Node(Original, Id), "Items")));
		for (const auto* Key : { "CheckedIndices", "DisabledIndices" })
			CHECK(std::get<TIndexSet>(Value(Node(Copy, Pasted), Key)) == std::get<TIndexSet>(Value(Node(Original, Id), Key)));
	}
	const auto Final = F.Snapshot();
	const auto Path = Directory / L"checked-items.dclForm";
	F.Path(Path);
	F.Click(K::SaveAs);
	F.Click(K::New);
	Open(F, Path);
	CHECK(F.Snapshot().GetDocument() == Final.GetDocument() && !F.App.GetLastException());
}
