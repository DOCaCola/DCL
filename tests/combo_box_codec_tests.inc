void ComboCodec()
{
	const auto Catalog = Builtins();
	const auto Defaults = NormalizeForm(ComboFixture::Document(), Catalog);
	auto Data = ComboFixture::Document({ { "Items", ComboFixture::Strings({ "same", "", "same", "" }) }, { "SelectedIndex", std::int64_t{ 2 } },
										   { "Caption", std::string("same") } },
		{ { "OnSelectionChange", "Choice" }, { "OnEditChange", "Input" }, { "OnDropDown", "Populate" }, { "OnCloseUp", "Closed" } });
	const auto Normal = NormalizeForm(Data, Catalog);
	const auto Bytes = WriteForm(Normal, Catalog);
	CHECK(ReadForm(Bytes, Catalog) == Normal && Bytes.find("\"Caption\"") == Bytes.npos);
	CHECK(std::ranges::any_of(Defaults.GetData().Nodes[1].Properties,
		[](const auto& P)
		{
			return P.Name == "DropDownSizing" && std::get<std::int64_t>(P.Value) == 0;
		}));
	CHECK(Bytes.find("\"DropDownSizing\"") == Bytes.npos);
	CHECK(Bytes.find("AutoComplete") == Bytes.npos);
	const auto Completion = ComboFixture::Document({ { "AutoComplete", false }, { "AutoCompleteDelay", std::int64_t{ 725 } } });
	const auto CompletionBytes = WriteForm(Completion, Catalog);
	CHECK(CompletionBytes.find("\"AutoComplete\": false") != CompletionBytes.npos &&
		CompletionBytes.find("\"AutoCompleteDelay\": 725") != CompletionBytes.npos &&
		ReadForm(CompletionBytes, Catalog) == NormalizeForm(Completion, Catalog));
	auto Height = ComboFixture::Document(
		{ { "DropDownSizing", std::int64_t{ 1 } }, { "DropDownHeight", std::int64_t{ 187 } }, { "DropDownCount", std::int64_t{ 12 } } });
	const auto HeightBytes = WriteForm(Height, Catalog);
	CHECK(HeightBytes.find("\"DropDownSizing\": \"Height\"") != HeightBytes.npos && ReadForm(HeightBytes, Catalog) == NormalizeForm(Height, Catalog));
	std::reverse(Height.GetData().Nodes[1].Properties.begin(), Height.GetData().Nodes[1].Properties.end());
	CHECK(WriteForm(Height, Catalog) == HeightBytes);
	CHECK(std::ranges::any_of(Defaults.GetData().Nodes[1].Properties,
		[](const auto& P)
		{
			return P.Name == "DropDownCount" && std::get<std::int64_t>(P.Value) == 8;
		}));
	CHECK(Bytes.find("\"DropDownCount\"") == Bytes.npos);
	const auto Counted = ComboFixture::Document({ { "DropDownCount", std::int64_t{ 12 } } });
	const auto CountedBytes = WriteForm(Counted, Catalog);
	CHECK(CountedBytes.find("\"DropDownCount\": 12") != CountedBytes.npos && ReadForm(CountedBytes, Catalog) == NormalizeForm(Counted, Catalog));
	for (const auto Key : { "Height", "MinimumHeight" })
	{
		auto Bad = Data;
		Bad.GetData().Nodes[1].Properties.emplace_back(Key, std::int64_t{ 24 });
		Error(
			[&]
			{
				NormalizeForm(Bad, Catalog);
			},
			E::UnknownProperty, std::string("/root/components/0/properties/") + Key);
	}
	const auto& Items = std::get<TFormStringList>(Property(Node(Data, ComboFixture::Combo), "Items").Value);
	CHECK(Items.GetCount() == 4 && Items.GetItem(1).empty() && Items.GetItem(3).empty());
	CHECK(std::get<std::int64_t>(Property(Node(Data, ComboFixture::Combo), "SelectedIndex").Value) == 2);
	auto Permuted = Data;
	std::reverse(Permuted.GetData().Nodes[1].Properties.begin(), Permuted.GetData().Nodes[1].Properties.end());
	CHECK(WriteForm(Permuted, Catalog) == Bytes && Defaults.GetData().Version == 10);
	auto V1 = Data;
	V1.GetData().Version = 1;
	CHECK(Throws<TFormError>(
		[&]
		{
			NormalizeForm(V1, Catalog);
		}));
	CHECK(Throws<TFormError>(
		[&]
		{
			ReadForm(Replace(Bytes, "\"version\": 10", "\"version\": 1"), Catalog);
		}));
	TFormFragment Fragment;
	Fragment.Nodes.push_back(Normal.GetData().Nodes[1]);
	Fragment.Nodes[0].Parent = {};
	Fragment.OwnershipRoots = Fragment.SelectionRoots = Fragment.VisualRoots = { ComboFixture::Combo };
	const auto FragmentBytes = WriteFragment(Fragment, Catalog);
	CHECK(ReadFragment(FragmentBytes, Catalog) == NormalizeFragment(Fragment, Catalog));
	CHECK(Throws<TFormError>(
		[&]
		{
			ReadFragment(Replace(FragmentBytes, "\"version\": 10", "\"version\": 1"), Catalog);
		}));
	for (const auto& Props : std::array<std::vector<TFormProperty>, 13>{ { { { "DropDownSizing", std::int64_t{ -1 } } },
			 { { "DropDownSizing", std::int64_t{ 2 } } }, { { "Style", std::int64_t{ 2 } } }, { { "SelectedIndex", std::int64_t{ 0 } } },
			 { { "Items", ComboFixture::Strings({ "chosen" }) }, { "SelectedIndex", std::int64_t{ 0 } }, { "Caption", std::string("other") } },
			 { { "Caption", std::string("free") } }, { { "DropDownHeight", std::int64_t{ 0 } } }, { { "DropDownHeight", std::int64_t{ 32768 } } },
			 { { "DropDownCount", std::int64_t{ -1 } } }, { { "DropDownCount", std::int64_t{ 0 } } }, { { "DropDownCount", std::int64_t{ 4097 } } },
			 { { "Items", ComboFixture::Strings({ "line\nbreak" }) } }, { { "Items", ComboFixture::Strings({ std::string_view("a\0b", 3) }) } } } })
	{
		auto Bad = ComboFixture::Document();
		Bad.GetData().Nodes[1].Properties = Props;
		CHECK(Throws<TFormError>(
			[&]
			{
				NormalizeForm(Bad, Catalog);
			}));
		CHECK(Throws<TFormError>(
			[&]
			{
				WriteForm(Bad, Catalog);
			}));
	}
	for (const std::string Token : { "null", "1", "true", "[\"nested\"]", "{\"$ref\":null}" })
	{
		const auto Begin = Bytes.find("\"Items\": [");
		const auto End = Bytes.find(']', Begin);
		CHECK(Begin != Bytes.npos && End != Bytes.npos);
		auto Bad = Bytes;
		Bad.replace(Begin, End - Begin + 1, "\"Items\": [" + Token + "]");
		Error(
			[&]
			{
				ReadForm(Bad, Catalog);
			},
			E::InvalidType, Token.starts_with("{") ? "/root/components/0/properties/Items/0/$ref" : "/root/components/0/properties/Items/0");
	}
	auto Editable = ComboFixture::Document({ { "Style", std::int64_t{ 1 } }, { "Caption", std::string("free") } });
	CHECK(ReadForm(WriteForm(Editable, Catalog), Catalog) == NormalizeForm(Editable, Catalog));
	auto Limit = TFormLimits{};
	Limit.StringBytes = 64;
	auto Aggregate = ComboFixture::Document({ { "Items", ComboFixture::Strings({ std::string(33, 'a'), std::string(33, 'b') }) } });
	Error(
		[&]
		{
			NormalizeForm(Aggregate, Catalog, Limit);
		},
		E::LimitExceeded, "/root/components/0/properties/Items/1");
	Error(
		[&]
		{
			ReadForm(WriteForm(Aggregate, Catalog), Catalog, Limit);
		},
		E::LimitExceeded, "/root/components/0/properties/Items/1");
	std::vector<std::string_view> Entries(4096, "");
	auto Maximum = ComboFixture::Document({ { "Items", TFormStringList(Entries) } });
	CHECK(ReadForm(WriteForm(Maximum, Catalog), Catalog) == NormalizeForm(Maximum, Catalog));
	Entries.emplace_back();
	Maximum.GetData().Nodes[1].Properties[0].Value = TFormStringList(Entries);
	CHECK(ReadForm(WriteForm(Maximum, Catalog), Catalog) == NormalizeForm(Maximum, Catalog));
	const auto& Type = TComboBox::StaticClass();
	const auto Old = Type.PreparePersistentValues();
	std::array SizingPatch{ TPropertyAssignment{ "DropDownSizing", std::int64_t{ 1 } }, TPropertyAssignment{ "DropDownHeight", std::int64_t{ 187 } },
		TPropertyAssignment{ "DropDownCount", std::int64_t{ 12 } } };
	const auto Sized = Type.PreparePersistentPatch(Old.GetValues(), SizingPatch);
	std::reverse(SizingPatch.begin(), SizingPatch.end());
	const auto Reordered = Type.PreparePersistentPatch(Old.GetValues(), SizingPatch);
	for (const auto Name : { "DropDownSizing", "DropDownHeight", "DropDownCount" })
		CHECK(std::get<std::int64_t>(Sized.Get(Name)) == std::get<std::int64_t>(Reordered.Get(Name)));
	const TStringList Labels(std::array<std::wstring_view, 3>{ L"same", L"same", L"" });
	const auto Chosen = Type.PreparePersistentPatch(
		Old.GetValues(), std::array<TPropertyAssignment, 2>{ { { "Items", Labels }, { "SelectedIndex", std::int64_t{ 1 } } } });
	CHECK(std::get<std::wstring>(Chosen.Get("Caption")) == L"same");
	const auto Equal = Type.PreparePersistentPatch(Chosen.GetValues(), std::array<TPropertyAssignment, 1>{ { { "Items", Labels } } });
	CHECK(std::get<std::int64_t>(Equal.Get("SelectedIndex")) == 1);
	const auto Changed = Type.PreparePersistentPatch(Chosen.GetValues(), std::array<TPropertyAssignment, 1>{ { { "Items", TStringList{} } } });
	CHECK(std::get<std::int64_t>(Changed.Get("SelectedIndex")) == -1 && std::get<std::wstring>(Changed.Get("Caption")).empty());
	const auto Text = Type.PreparePersistentPatch(
		Chosen.GetValues(), std::array<TPropertyAssignment, 2>{ { { "Style", std::int64_t{ 1 } }, { "Caption", std::wstring(L"free") } } });
	CHECK(std::get<std::int64_t>(Text.Get("SelectedIndex")) == -1);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Type.PreparePersistentPatch(Text.GetValues(), std::array<TPropertyAssignment, 1>{ { { "Style", std::int64_t{ 0 } } } });
		}));
}
