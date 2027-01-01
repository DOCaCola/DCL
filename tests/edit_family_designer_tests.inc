void DesignerEditFamily()
{
	TFixture F;

	struct TEditCase
	{
		const char* Class;
		const char* Property;
		const wchar_t* Text;
	};

	constexpr std::array Cases{ TEditCase{ "TMaskEdit", "EditMask", L"00-00" }, TEditCase{ "THotKey", "HotKey", L"Ctrl+K" },
		TEditCase{ "TLabeledEdit", "LabelCaption", L"Name" }, TEditCase{ "TButtonedEdit", "RightButtonCaption", L"Find" },
		TEditCase{ "TNumericUpDown", "Value", L"12" }, TEditCase{ "TDomainUpDown", "ItemIndex", L"1" },
		TEditCase{ "TPathEdit", "DialogTitle", L"Select a folder" } };
	for (std::size_t I = 0; I < Cases.size(); ++I)
	{
		const auto& Entry = Cases[I];
		F.Select(F.Root());
		DesignerToolboxInput(*F.Shell, Entry.Class);
		F.Pointer(F.Root(), 24 + static_cast<int>(I % 2) * 180, 24 + static_cast<int>(I / 2) * 58);
		Access::Settle(*F.Shell);
		const auto Id = Access::Selected(*F.Shell);
		CHECK(Node(F.Snapshot().GetDocument(), Id).Class == Entry.Class);
		const bool Domain = std::string_view(Entry.Class) == "TDomainUpDown";
		if (Domain)
		{
			const std::array<std::wstring_view, 2> Choices{ L"North", L"South" };
			F.Items(TStringList(Choices));
		}
		if (std::string_view(Entry.Class) == "THotKey")
		{
			CHECK(!F.Row("ReadOnly").ReadOnly && ChooseTextFlag(F, "ReadOnly", true));
			CHECK(std::get<bool>(Value(Node(F.Snapshot().GetDocument(), Id), "ReadOnly")));
		}
		F.Type(Entry.Property, Entry.Text);
		F.Commit();
		const auto Applied = F.Snapshot();
		const auto& Authored = Value(Node(Applied.GetDocument(), Id), Entry.Property);
		if (Domain)
			CHECK(std::get<std::int64_t>(Authored) == 1);
		else
			CHECK(Wide(std::get<std::string>(Authored)) == Entry.Text);
	}
	const auto Original = F.Snapshot();
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() != Original.GetDocument());
	F.Click(K::Redo);
	CHECK(F.Snapshot().GetDocument() == Original.GetDocument());
	const auto Path = Directory / L"edit-family.dclForm";
	F.Path(Path);
	F.Click(K::SaveAs);
	F.Click(K::New);
	Open(F, Path);
	CHECK(F.Snapshot().GetDocument() == Original.GetDocument() && !F.App.GetLastException());
}
