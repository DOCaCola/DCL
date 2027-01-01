void ActionCodec()
{
	const auto Catalog = Builtins();
	const auto& Action = TAction::StaticClass();
	const auto Defaults = Action.PreparePersistentValues();
	CHECK(std::get<std::wstring>(Defaults.Get("Category")).empty() && std::get<std::wstring>(Defaults.Get("Shortcut")).empty() &&
		std::get<bool>(Defaults.Get("Enabled")) && !std::get<bool>(Defaults.Get("Checked")) && !std::get<bool>(Defaults.Get("AutoCheck")) &&
		std::get<std::int64_t>(Defaults.Get("ImageIndex")) == -1);
	auto Source = ActionFixture::Document(true);
	auto Normal = NormalizeForm(Source, Catalog);
	const auto Bytes = WriteForm(Source, Catalog);
	CHECK(Bytes.find("AutoCheck") == std::string::npos);
	auto Automatic = Source;
	Automatic.GetData().Nodes[2].Properties.push_back({ "AutoCheck", true });
	auto RoundTrip = ReadForm(WriteForm(Automatic, Catalog), Catalog);
	CHECK(std::get<bool>(Property(Node(RoundTrip, ActionFixture::First), "AutoCheck").Value));
	CHECK(ReadForm(Bytes, Catalog) == Normal);
	CHECK(std::get<TDocumentReference>(Property(Node(Normal, ActionFixture::Root), "ActionList").Value).Id == ActionFixture::List);
	CHECK(Node(Normal, ActionFixture::List).Components == std::vector<std::string>({ ActionFixture::First, ActionFixture::Second }));
	auto Null = Source;
	Null.GetData().Nodes[0].Properties[0].Value = TDocumentReference{};
	CHECK(ReadForm(WriteForm(Null, Catalog), Catalog) == NormalizeForm(Null, Catalog));
	auto Omitted = Source;
	Omitted.GetData().Nodes[0].Properties.clear();
	auto OmittedNormal = NormalizeForm(Omitted, Catalog);
	CHECK(std::get<TDocumentReference>(Property(Node(OmittedNormal, ActionFixture::Root), "ActionList").Value).Id == std::nullopt);
	for (const auto& Bad : std::array<TFormValue, 5>{ std::string(ActionFixture::List), std::int64_t{ 1 }, true,
			 TDocumentReference(ActionFixture::First), TDocumentReference("00000000000000000000000000000099") })
	{
		auto D = Source;
		D.GetData().Nodes[0].Properties[0].Value = Bad;
		CHECK(Throws<TFormError>(
			[&]
			{
				NormalizeForm(D, Catalog);
			}));
	}
	CHECK(Throws<TFormError>(
		[&]
		{
			ReadForm(Replace(Bytes, "\"version\": 10", "\"version\": 1"), Catalog);
		}));
	auto WrongOwner = Source;
	WrongOwner.GetData().Nodes[0].Components.push_back(ActionFixture::Second);
	WrongOwner.GetData().Nodes[1].Components.pop_back();
	CHECK(Throws<TFormError>(
		[&]
		{
			NormalizeForm(WrongOwner, Catalog);
		}));
	auto WrongChild = Source;
	WrongChild.GetData().Nodes[3].Class = "TComponent";
	WrongChild.GetData().Nodes[3].Properties.clear();
	CHECK(Throws<TFormError>(
		[&]
		{
			NormalizeForm(WrongChild, Catalog);
		}));
	auto Children = Source;
	Children.GetData().Nodes[1].Components.pop_back();
	Children.GetData().Nodes[2].Components.emplace_back(ActionFixture::Second);
	CHECK(Throws<TFormError>(
		[&]
		{
			NormalizeForm(Children, Catalog);
		}));
	auto Duplicate = Source;
	Duplicate.GetData().Nodes[3].Properties[1].Value = std::string("Ctrl+Shift+S");
	CHECK(Throws<TFormError>(
		[&]
		{
			NormalizeForm(Duplicate, Catalog);
		}));
	for (const std::string Bad : { "ctrl+S", "Shift+Ctrl+S", "Ctrl+Ctrl+S", "Ctrl+s", "Ctrl+ S", " Ctrl+S", "Ctrl+Return", "Ctrl+65", "Enter", "Esc",
			 "Tab", "F10", "Alt+F4", "Ctrl+Alt+F4", "Ctrl+", "Num+" })
	{
		auto D = Source;
		D.GetData().Nodes[2].Properties[1].Value = Bad;
		CHECK(Throws<TFormError>(
			[&]
			{
				NormalizeForm(D, Catalog);
			}));
	}
	auto NullShortcut = Source;
	NullShortcut.GetData().Nodes[2].Properties[1].Value = TDocumentReference{};
	CHECK(Throws<TFormError>(
		[&]
		{
			NormalizeForm(NullShortcut, Catalog);
		}));
	TFormFragment Fragment;
	Fragment.Nodes.assign(Normal.GetData().Nodes.begin() + 1, Normal.GetData().Nodes.end());
	Fragment.OwnershipRoots = Fragment.SelectionRoots = { ActionFixture::List };
	CHECK(ReadFragment(WriteFragment(Fragment, Catalog), Catalog) == NormalizeFragment(Fragment, Catalog));
	TFormFragment Item;
	Item.Nodes.push_back(Normal.GetData().Nodes[2]);
	Item.OwnershipRoots = Item.SelectionRoots = { ActionFixture::First };
	CHECK(ReadFragment(WriteFragment(Item, Catalog), Catalog) == NormalizeFragment(Item, Catalog));
}
