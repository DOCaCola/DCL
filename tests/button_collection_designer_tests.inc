void DesignerButtonCollections()
{
	TFixture F;
	DesignerToolboxInput(*F.Shell, "TCategoryButtons");
	F.Pointer(F.Root(), 10, 30);
	Access::Settle(*F.Shell);
	const auto List = Access::Selected(*F.Shell);
	EditCheckedItems(F, "Categories",
		[](TForm& Dialog)
		{
			CheckedEditorButton(Dialog, "AddCategory");
			CheckedEditorButton(Dialog, "AddItem");
			CheckedEditorButton(Dialog, "OK");
		});
	const auto Saved = F.Snapshot();
	const auto& Category = Node(Saved.GetDocument(), Node(Saved.GetDocument(), List).Components.at(0));
	CHECK(Category.Class == "TButtonCategory" && Node(Saved.GetDocument(), Category.Components.at(0)).Class == "TButtonItem");
	F.Click(K::Undo);
	CHECK(Node(F.Snapshot().GetDocument(), List).Components.empty());
	F.Click(K::Redo);
	CHECK(F.Snapshot().GetDocument() == Saved.GetDocument());
}
