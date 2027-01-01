void MenuCodec()
{
	const auto Catalog = MenuFixture::Catalog();
	const auto Source = MenuFixture::Document(true);
	auto Normal = NormalizeForm(Source, Catalog);
	auto Minimal = Source;
	for (auto& N : Minimal.GetData().Nodes)
	{
		N.Events.clear();
		if (N.Id == ActionFixture::Root)
			N.Properties.clear();
		if (N.Id == MenuFixture::Item)
			N.Properties.clear();
	}
	const auto Named = [](TFormDocument& D, std::string_view Name) -> TFormNode&
	{
		return *std::ranges::find(D.GetData().Nodes, Name, &TFormNode::Name);
	};
	auto MinimalNormal = ReadForm(WriteForm(Minimal, Catalog), Catalog);
	CHECK(std::get<std::int64_t>(Property(Named(MinimalNormal, "RunItem"), "Kind").Value) == 0 &&
		!std::get<TDocumentReference>(Property(Named(MinimalNormal, "RunItem"), "Action").Value).Id &&
		!std::get<TDocumentReference>(Property(Node(MinimalNormal, ActionFixture::Root), "MainMenu").Value).Id);
	auto DefaultSeparator = Minimal;
	Node(DefaultSeparator, MenuFixture::Item).Properties = { { "Kind", std::int64_t{ 1 } }, { "Action", TDocumentReference(ActionFixture::First) } };
	CHECK(Throws<TFormError>(
		[&]
		{
			NormalizeForm(DefaultSeparator, Catalog);
		}));
	const auto Bytes = WriteForm(Source, Catalog);
	CHECK(WriteForm(ReadForm(Bytes, Catalog), Catalog) == Bytes);
	CHECK(std::get<bool>(Property(Named(MinimalNormal, "RunItem"), "Visible").Value));
	auto Hidden = Normal;
	Property(Node(Hidden, MenuFixture::Item), "Visible").Value = false;
	Property(Node(Hidden, MenuFixture::Submenu), "Visible").Value = false;
	auto HiddenRead = ReadForm(WriteForm(Hidden, Catalog), Catalog);
	CHECK(WriteForm(HiddenRead, Catalog) == WriteForm(Hidden, Catalog) && !std::get<bool>(Property(Named(HiddenRead, "RunItem"), "Visible").Value));
	CHECK(Named(HiddenRead, "File").Components == std::vector<std::string>({ Named(HiddenRead, "RunItem").Id, Named(HiddenRead, "Separator").Id }));
	CHECK(std::get<std::int64_t>(Property(Named(MinimalNormal, "RunItem"), "GroupIndex").Value) == 0);
	auto Grouped = Normal;
	Property(Node(Grouped, MenuFixture::Submenu), "GroupIndex").Value = std::int64_t{ 4 };
	CHECK(WriteForm(ReadForm(WriteForm(Grouped, Catalog), Catalog), Catalog) == WriteForm(Grouped, Catalog));
	Property(Node(Grouped, MenuFixture::Submenu), "Default").Value = true;
	Property(Node(Grouped, ActionFixture::Root), "Placement").Value = static_cast<std::int64_t>(TFormPlacement::DefaultPosition);
	Property(Node(Grouped, ActionFixture::Root), "WindowMenu").Value = TDocumentReference(MenuFixture::Submenu);
	const auto Saved = WriteForm(Grouped, Catalog);
	CHECK(WriteForm(ReadForm(Saved, Catalog), Catalog) == Saved);
	Property(Node(Grouped, MenuFixture::Empty), "Default").Value = true;
	try
	{
		NormalizeForm(Grouped, Catalog);
		CHECK(false);
	}
	catch (const TFormError& Error)
	{
		CHECK(Error.GetDiagnostic().ComponentId == MenuFixture::Empty && Error.GetDiagnostic().Path.ends_with("/properties/Default"));
	}
	CHECK(TForm::StaticClass().FindProperty("MainMenu")->GetReferenceLoadPhase() == TReferenceLoadPhase::Attachments);
	CHECK(TMenuItem::StaticClass().GetDeclaredGroups()[0].GetLoadPhase() == TPropertyGroupLoadPhase::BeforeOwnership);
	CHECK(Node(Normal, MenuFixture::Submenu).Components == std::vector<std::string>({ MenuFixture::Item, MenuFixture::Separator }));
	CHECK(std::get<std::string>(Property(Node(Normal, MenuFixture::Item), "Caption").Value) == "Local run");
	for (const auto Kind : { std::int64_t{ 1 }, std::int64_t{ 2 } })
	{
		auto Invalid = Normal;
		auto& Item = Node(Invalid, MenuFixture::Item);
		Property(Item, "Kind").Value = Kind;
		if (Kind == 1)
		{
			Property(Item, "Caption").Value = std::string{};
			Property(Item, "Enabled").Value = true;
			Property(Item, "Checked").Value = false;
		}
		CHECK(Throws<TFormError>(
			[&]
			{
				NormalizeForm(Invalid, Catalog);
			}));
		Property(Item, "Action").Value = TDocumentReference{};
		CHECK(Throws<TFormError>(
			[&]
			{
				NormalizeForm(Invalid, Catalog);
			}));
		Item.Events.clear();
		CHECK(NormalizeForm(Invalid, Catalog).GetData().Nodes.size() == 9);
	}
	auto Leaf = Normal;
	Property(Node(Leaf, MenuFixture::Submenu), "Kind").Value = std::int64_t{ 0 };
	CHECK(Throws<TFormError>(
		[&]
		{
			NormalizeForm(Leaf, Catalog);
		}));
	auto WrongList = Normal;
	Property(Node(WrongList, ActionFixture::Root), "ActionList").Value = TDocumentReference{};
	try
	{
		NormalizeForm(WrongList, Catalog);
		CHECK(false);
	}
	catch (const TFormError& E)
	{
		CHECK(E.GetDiagnostic().Code == TFormErrorCode::InvalidReference && E.GetDiagnostic().ComponentId == MenuFixture::Item &&
			E.GetDiagnostic().Path.ends_with("/properties/Action"));
	}
	Property(Node(WrongList, ActionFixture::Root), "MainMenu").Value = TDocumentReference{};
	CHECK(NormalizeForm(WrongList, Catalog).GetData().Nodes.size() == 9);
	for (const auto Caption : { std::string("separator"), std::string("bad\ttext") })
	{
		auto Invalid = Normal;
		Property(Node(Invalid, MenuFixture::Separator), "Caption").Value = Caption;
		CHECK(Throws<TFormError>(
			[&]
			{
				NormalizeForm(Invalid, Catalog);
			}));
	}
	TFormFragment Pair;
	Pair.Nodes.assign(Normal.GetData().Nodes.begin() + 1, Normal.GetData().Nodes.end());
	Pair.OwnershipRoots = Pair.SelectionRoots = { MenuFixture::Menu, ActionFixture::List };
	for (auto& N : Pair.Nodes)
		if (N.Class == "TMenuItem")
			Property(N, "Visible").Value = false;
	CHECK(ReadFragment(WriteFragment(Pair, Catalog), Catalog) == NormalizeFragment(Pair, Catalog));
	Pair.Nodes.resize(5);
	Pair.OwnershipRoots = Pair.SelectionRoots = { MenuFixture::Menu };
	CHECK(Throws<TFormError>(
		[&]
		{
			NormalizeFragment(Pair, Catalog);
		}));
}
