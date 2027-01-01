void ListCodec()
{
	const auto Catalog = Builtins();
	auto Report = ListFixture::Document();
	auto& View = Report.GetData().Nodes[1];
	View.Class = "TListView";
	std::vector<TFormListColumn> Columns(257, TFormListColumn{ "Label", 30 });
	std::vector<TFormListItem> Items;
	std::vector<TFormListGroup> Groups;
	for (int I = 0; I < 4097; ++I)
	{
		auto Key = std::to_string(I);
		Groups.push_back({ Key, "Group" });
		Items.push_back({ Key, "Row", Key, {}, std::vector<std::string>(I == 0 ? 256 : 16, "") });
	}
	View.Properties = { TFormProperty("Columns", TFormListColumnCollection(Columns)), TFormProperty("Items", TFormListItemCollection(Items)),
		TFormProperty("Groups", TFormListGroupCollection(Groups)) };
	const auto Stock = GetBuiltinFormComponents();
	const auto& All = Stock->GetCatalog();
	CHECK(ReadForm(WriteForm(Report, All), All) == NormalizeForm(Report, All));
	const auto& Type = TListBox::StaticClass();
	const auto Defaults = Type.PreparePersistentValues();
	CHECK(std::get<TIndexSet>(Defaults.Get("SelectedIndices")).GetCount() == 0 && std::get<std::int64_t>(Defaults.Get("SelectionMode")) == 1);
	CHECK(Type.FindProperty("SelectedIndex")->GetRole() == TPropertyRole::RuntimeOnly && !Type.FindDefault("SelectedIndex"));
	const auto Source = ListFixture::Document({ { "Items", ListFixture::Strings({ "same", "", "same", "" }) }, { "SelectedIndices", TIndexSet{ 3 } },
												  { "Caption", std::string("independent\ncaption") } },
		{ { "OnSelectionChange", "Choose" } });
	const auto Normal = NormalizeForm(Source, Catalog);
	const auto Bytes = WriteForm(Normal, Catalog);
	CHECK(ReadForm(Bytes, Catalog) == Normal);
	auto Permuted = Source;
	std::reverse(Permuted.GetData().Nodes[1].Properties.begin(), Permuted.GetData().Nodes[1].Properties.end());
	CHECK(WriteForm(Permuted, Catalog) == Bytes);
	TFormFragment Fragment;
	Fragment.Nodes.push_back(Normal.GetData().Nodes[1]);
	Fragment.Nodes[0].Parent = {};
	Fragment.OwnershipRoots = Fragment.SelectionRoots = Fragment.VisualRoots = { ListFixture::List };
	CHECK(ReadFragment(WriteFragment(Fragment, Catalog), Catalog) == NormalizeFragment(Fragment, Catalog));
	const TStringList Labels(std::array<std::wstring_view, 3>{ L"same", L"", L"same" });
	const auto Chosen = Type.PreparePersistentPatch(
		Defaults.GetValues(), std::array{ TPropertyAssignment{ "Items", Labels }, TPropertyAssignment{ "SelectedIndices", TIndexSet{ 2 } } });
	const auto Equal = Type.PreparePersistentPatch(Chosen.GetValues(), std::array{ TPropertyAssignment{ "Items", Labels } });
	CHECK(std::get<TIndexSet>(Equal.Get("SelectedIndices")) == TIndexSet{ 2 });
	const auto Cleared = Type.PreparePersistentPatch(Chosen.GetValues(), std::array{ TPropertyAssignment{ "Items", TStringList{} } });
	CHECK(std::get<TIndexSet>(Cleared.Get("SelectedIndices")).GetCount() == 0);
	for (const auto& Properties : std::array<std::vector<TFormProperty>, 6>{ { { { "SelectedIndex", std::int64_t{ -1 } } },
			 { { "SelectedIndices", TIndexSet{ 0 } } }, { { "Items", ListFixture::Strings({ "one" }) }, { "SelectedIndices", TIndexSet{ 1 } } },
			 { { "Items", ListFixture::Strings({ "a", "b" }) }, { "SelectedIndices", TIndexSet{ 0, 1 } } },
			 { { "Items", ListFixture::Strings({ "a" }) }, { "SelectionMode", std::int64_t{ 0 } }, { "SelectedIndices", TIndexSet{ 0 } } },
			 { { "SelectionMode", std::int64_t{ 4 } } } } })
	{
		auto Bad = ListFixture::Document();
		Bad.GetData().Nodes[1].Properties = Properties;
		CHECK(Throws<TFormError>(
			[&]
			{
				NormalizeForm(Bad, Catalog);
			}));
	}
	auto Multi = ListFixture::Document(
		{ { "Items", ListFixture::Strings({ "a", "b", "c" }) }, { "SelectionMode", std::int64_t{ 3 } }, { "SelectedIndices", TIndexSet{ 0, 2 } } });
	const auto MultiBytes = WriteForm(Multi, Catalog);
	CHECK(ReadForm(MultiBytes, Catalog) == NormalizeForm(Multi, Catalog));
	const auto Begin = MultiBytes.find("\"SelectedIndices\": [");
	const auto End = MultiBytes.find(']', Begin);
	CHECK(Begin != std::string::npos && End != std::string::npos);
	for (const auto Token : { "-1", "0,0", "2,0", "true", "1.0", "null", "[]", "99" })
	{
		auto Bad = MultiBytes;
		Bad.replace(Begin, End - Begin + 1, std::string("\"SelectedIndices\": [") + Token + "]");
		CHECK(Throws<TFormError>(
			[&]
			{
				ReadForm(Bad, Catalog);
			}));
	}
	const auto CheckArrayError = [&](std::string_view Token, E Code, std::string_view Path)
	{
		auto Bad = MultiBytes;
		Bad.replace(Begin, End - Begin + 1, std::string("\"SelectedIndices\": [") + std::string(Token) + "]");
		Error(
			[&]
			{
				ReadForm(Bad, Catalog);
			},
			Code, Path);
	};
	CheckArrayError("0,\"x\"", E::InvalidType, "/root/components/0/properties/SelectedIndices/1");
	CheckArrayError("-1", E::InvalidValue, "/root/components/0/properties/SelectedIndices/0");
	const auto MultiValues = Type.PreparePersistentPatch(Chosen.GetValues(),
		std::array{ TPropertyAssignment{ "SelectionMode", std::int64_t{ 3 } }, TPropertyAssignment{ "SelectedIndices", TIndexSet{ 0, 2 } } });
	const auto One = Type.PreparePersistentPatch(MultiValues.GetValues(), std::array{ TPropertyAssignment{ "SelectionMode", std::int64_t{ 1 } } });
	CHECK(std::get<TIndexSet>(One.Get("SelectedIndices")) == TIndexSet{ 0 });
	const auto None = Type.PreparePersistentPatch(MultiValues.GetValues(), std::array{ TPropertyAssignment{ "SelectionMode", std::int64_t{ 0 } } });
	CHECK(!std::get<TIndexSet>(None.Get("SelectedIndices")).GetCount());
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Type.PreparePersistentPatch(MultiValues.GetValues(),
				std::array{ TPropertyAssignment{ "SelectionMode", std::int64_t{ 1 } }, TPropertyAssignment{ "SelectedIndices", TIndexSet{ 0, 2 } } });
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Type.PreparePersistentPatch(MultiValues.GetValues(), std::array{ TPropertyAssignment{ "SelectedIndex", std::int64_t{ 0 } } });
		}));
	const auto Indices = TIndexSet{ 2, 0, 2 };
	CHECK((Indices == TIndexSet{ 0, 2 }));
	const auto Original = Indices;
	CHECK(Indices.GetCount() == 2 && Indices.Contains(2) && Indices.GetItem(0) == 0 && Original == Indices);
	auto Unknown = MultiBytes;
	const auto Class = Unknown.find("\"TListBox\"");
	CHECK(Class != std::string::npos);
	Unknown.replace(Class, std::string("\"TListBox\"").size(), "\"TUnavailableSelection\"");
	const auto Policy = TFormDocumentPolicy::DesignerPreserveUnknown;
	const auto Opaque = ReadForm(Unknown, Catalog, {}, Policy);
	const auto Saved = WriteForm(Opaque, Catalog, {}, Policy);
	CHECK(ReadForm(Saved, Catalog, {}, Policy) == Opaque);
	const auto Fields = Opaque.GetData().Nodes[1].Opaque->GetProperties();
	const auto Held = std::find_if(Fields.begin(), Fields.end(),
		[](const auto& P)
		{
			return P.GetName() == "SelectedIndices";
		});
	CHECK(
		Held != Fields.end() && Held->GetJson().find('2') != std::string_view::npos && Saved.find(std::string(Held->GetJson())) != std::string::npos);
}
