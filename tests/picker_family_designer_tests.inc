void DesignerPickerFamily()
{
	TFixture F;
	int X = 10;
	for (auto Name : { "TColorBox", "TColorListBox", "TComboBoxEx" })
	{
		F.Select(F.Root());
		DesignerToolboxInput(*F.Shell, Name);
		F.Pointer(F.Root(), X, 30);
		X += 174;
		Access::Settle(*F.Shell);
		const auto Id = Access::Selected(*F.Shell);
		CHECK(Node(F.Snapshot().GetDocument(), Id).Class == Name);
		if (std::string_view(Name) != "TComboBoxEx")
		{
			F.Items(TStringList(std::array<std::wstring_view, 1>{ L"Lake=#182838" }), "CustomColors");
			continue;
		}
		EditCheckedItems(F, "Items",
			[&](TForm& Dialog)
			{
				CheckedEditorButton(Dialog, "Add");
				for (const auto& [Field, Text] : { std::pair{ "ItemCaption", L"Child" }, std::pair{ "Indent", L"2" } })
				{
					const auto Edit = RequireComponent<TTextEdit>(Dialog, Field).GetHandle();
					NativeSendMessage(Edit, EM_SETSEL, 0, -1);
					NativeSendMessage(Edit, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(Text));
				}
				CheckedEditorButton(Dialog, "OK");
			});
		const auto Items = std::get<TComboExItems>(Value(Node(F.Snapshot().GetDocument(), Id), "Items"));
		CHECK(Items.GetCount() == 1 && Items.Get(0).Caption == L"Child" && Items.Get(0).Indent == 2);
	}
	const auto Original = F.Snapshot();
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() != Original.GetDocument());
	F.Click(K::Redo);
	CHECK(F.Snapshot().GetDocument() == Original.GetDocument());
	const auto Path = Directory / L"color-and-image-selectors.dclForm";
	F.Path(Path);
	F.Click(K::SaveAs);
	F.Click(K::New);
	Open(F, Path);
	CHECK(F.Snapshot().GetDocument() == Original.GetDocument() && !F.App.GetLastException());
}
