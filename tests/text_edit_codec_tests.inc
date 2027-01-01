void TextEditCodec()
{
	const auto Catalog = Builtins();
	auto Default = NormalizeForm(TextEditFixture::Document(), Catalog);
	auto& Edit = Node(Default, TextEditFixture::Edit);
	CHECK(std::get<bool>(Property(Edit, "WordWrap").Value) && !std::get<bool>(Property(Edit, "HorizontalScroll").Value));
	CHECK(Edit.Events.empty());
	CHECK(std::get<std::int64_t>(Property(Edit, "MaxLength").Value) == 32767 &&
		std::get<TColorValue>(Property(Edit, "BackgroundColor").Value) == TColorValue{ TSystemColor::Window });
	CHECK(!std::get<bool>(Property(Node(Default, TextEditFixture::Edit), "AutoHideVerticalScroll").Value));
	CHECK(std::get<std::string>(Property(Node(Default, TextEditFixture::Edit), "Caption").Value).empty());
	CHECK(ReadForm(WriteForm(Default, Catalog), Catalog) == Default);
	auto Multi = TextEditFixture::Document(
		{ { "Caption", std::string("one\r\ntwo") }, { "Multiline", true }, { "VerticalScroll", true }, { "WordWrap", false },
			{ "HorizontalScroll", true }, { "ReadOnly", true }, { "Border", false }, { "AutoHideVerticalScroll", true } },
		{ { "OnEditChange", "ChangeDraft" }, { "OnAccept", "AcceptDraft" }, { "OnCancel", "CancelDraft" } });
	const auto Normal = NormalizeForm(Multi, Catalog);
	const auto Bytes = WriteForm(Normal, Catalog);
	CHECK(ReadForm(Bytes, Catalog) == Normal && Node(Multi, TextEditFixture::Edit).Properties.size() == 8);
	auto Permuted = Multi;
	std::reverse(Permuted.GetData().Nodes[1].Properties.begin(), Permuted.GetData().Nodes[1].Properties.end());
	CHECK(WriteForm(Permuted, Catalog) == Bytes);
	for (const auto& Properties : std::array<std::vector<TFormProperty>, 7>{
			 { { { "HorizontalScroll", true } }, { { "VerticalScroll", true } }, { { "Multiline", std::int64_t{ 1 } } },
				 { { "Text", std::string("alias") } }, { { "BackgroundSystemColor", std::int64_t{ COLOR_WINDOW } } },
				 { { "MaxLength", std::int64_t{ -1 } } }, { { "MaxLength", std::int64_t{ 2147483648LL } } } } })
	{
		auto Bad = TextEditFixture::Document();
		Bad.GetData().Nodes[1].Properties = Properties;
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
	auto Capacity = TextEditFixture::Document({ { "Caption", std::string(40000, 'x') }, { "MaxLength", std::int64_t{ 50000 } },
		{ "BackgroundColor", TColorValue{ TSystemColor::ControlFace } } });
	const auto CapacityBytes = WriteForm(Capacity, Catalog);
	CHECK(ReadForm(CapacityBytes, Catalog) == NormalizeForm(Capacity, Catalog));
	std::reverse(Capacity.GetData().Nodes[1].Properties.begin(), Capacity.GetData().Nodes[1].Properties.end());
	CHECK(WriteForm(Capacity, Catalog) == CapacityBytes);
	for (const auto Count : { 32767u, 32768u })
	{
		auto Length = TextEditFixture::Document({ { "Caption", std::string(Count, 'x') } });
		CHECK(ReadForm(WriteForm(Length, Catalog), Catalog) == NormalizeForm(Length, Catalog));
	}
	auto Surrogate = TextEditFixture::Document({ { "Caption", std::string(32765, 'x') + "😀" } });
	CHECK(ReadForm(WriteForm(Surrogate, Catalog), Catalog) == NormalizeForm(Surrogate, Catalog));
	Surrogate.GetData().Nodes[1].Properties[0].Value = std::string(32766, 'x') + "😀";
	CHECK(ReadForm(WriteForm(Surrogate, Catalog), Catalog) == NormalizeForm(Surrogate, Catalog));
	for (const auto& Text : { std::string("line\r\nbreak"), std::string(40000, 'x') })
	{
		auto Full = TextEditFixture::Document({ { "Caption", Text }, { "MaxLength", std::int64_t{ 3 } } });
		CHECK(ReadForm(WriteForm(Full, Catalog), Catalog) == NormalizeForm(Full, Catalog));
		auto Complete = NormalizeForm(Full, Catalog);
		TFormFragment Part;
		Part.Nodes.push_back(Node(Complete, TextEditFixture::Edit));
		Part.Nodes[0].Parent = {};
		Part.OwnershipRoots = Part.SelectionRoots = Part.VisualRoots = { TextEditFixture::Edit };
		CHECK(ReadFragment(WriteFragment(Part, Catalog), Catalog) == NormalizeFragment(Part, Catalog));
	}
	TFormFragment Fragment;
	Fragment.Nodes.push_back(Normal.GetData().Nodes[1]);
	Fragment.Nodes[0].Parent = {};
	Fragment.OwnershipRoots = Fragment.SelectionRoots = Fragment.VisualRoots = { TextEditFixture::Edit };
	const auto FragmentBytes = WriteFragment(Fragment, Catalog);
	CHECK(ReadFragment(FragmentBytes, Catalog) == NormalizeFragment(Fragment, Catalog));
	CHECK(Throws<TFormError>(
		[&]
		{
			ReadForm(FragmentBytes, Catalog);
		}));
	CHECK(Throws<TFormError>(
		[&]
		{
			ReadFragment(Bytes, Catalog);
		}));
	auto Bad = Multi;
	Bad.GetData().Nodes[1].Events.emplace_back("NotPublished", "Unknown");
	CHECK(Throws<TFormError>(
		[&]
		{
			NormalizeForm(Bad, Catalog);
		}));
}
