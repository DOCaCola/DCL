TFormNode UnknownDataNode()
{
	constexpr std::string_view Text = R"({
      "version":10,
      "root":{"class":"TForm","name":"Form1",
       "parent":null,"properties":{},"events":{},"components":[
        {"class":"UnavailableData","name":"MissingData",
         "properties":{},"events":{},"components":[]}]},
      "zOrder":{"Form1":[]}})";
	const auto Document = ReadForm(Text, Builtins(), {}, TFormDocumentPolicy::DesignerPreserveUnknown);
	auto Result = Document.GetData().Nodes[1];
	Result.Id = Ident(90);
	return Result;
}

void UnknownGraphRules()
{
	const auto Policy = TFormDocumentPolicy::DesignerPreserveUnknown;
	const auto Catalog = Builtins();
	for (const auto Position : { std::size_t{ 0 }, std::size_t{ 2 }, std::size_t{ 3 } })
	{
		auto Document = ReadForm(UnknownFixture(), Catalog, {}, Policy);
		Property(Node(Document, Ident(2)), "Align").Value = std::int64_t{ 5 };
		Property(Node(Document, Ident(4)), "Align").Value = std::int64_t{ 5 };
		auto& Nodes = Document.GetData().Nodes;
		const auto Missing = Node(Document, Ident(3));
		Nodes.erase(std::find_if(Nodes.begin(), Nodes.end(),
			[&](const auto& N)
			{
				return N.Id == Missing.Id;
			}));
		Nodes.insert(Nodes.begin() + Position, Missing);
		try
		{
			NormalizeForm(Document, Catalog, {}, Policy);
			CHECK(false);
		}
		catch (const TFormError& Error)
		{
			CHECK(Error.GetDiagnostic().Code == E::InvalidValue);
			CHECK(Error.GetDiagnostic().ComponentId == Ident(2));
			CHECK(Error.GetDiagnostic().ComponentClass == "TPanel");
			CHECK(Error.GetDiagnostic().Expected == "A layout parent permits one visible Client child.");
		}
	}
	auto Menu = NormalizeForm(MenuFixture::Document(), Catalog);
	auto Unknown = UnknownDataNode();
	Unknown.Components.push_back(MenuFixture::Item);
	auto& Submenu = Node(Menu, MenuFixture::Submenu);
	Submenu.Components.erase(std::find(Submenu.Components.begin(), Submenu.Components.end(), MenuFixture::Item));
	Submenu.Components.insert(Submenu.Components.begin(), Unknown.Id);
	Menu.GetData().Nodes.push_back(Unknown);
	auto& Item = Node(Menu, MenuFixture::Item);
	Property(Item, "Kind").Value = std::int64_t{ 1 };
	Property(Item, "Caption").Value = std::string("");
	Property(Item, "Enabled").Value = true;
	Property(Item, "Checked").Value = false;
	try
	{
		NormalizeForm(Menu, Catalog, {}, Policy);
		CHECK(false);
	}
	catch (const TFormError& Error)
	{
		CHECK(Error.GetDiagnostic().Code == E::InvalidReference);
		CHECK(Error.GetDiagnostic().ComponentId == MenuFixture::Item);
		CHECK(Error.GetDiagnostic().Expected == "Clear Action before selecting this kind.");
	}
	Property(Item, "Action").Value = TDocumentReference{};
	Item.Events.emplace_back("OnClick", "Clicked");
	try
	{
		NormalizeForm(Menu, Catalog, {}, Policy);
		CHECK(false);
	}
	catch (const TFormError& Error)
	{
		CHECK(Error.GetDiagnostic().Code == E::InvalidEvent);
		CHECK(Error.GetDiagnostic().ComponentId == MenuFixture::Item);
	}
	auto Toolbar = NormalizeForm(ToolbarFixture::Document(), Catalog);
	Unknown = UnknownDataNode();
	Toolbar.GetData().Nodes.front().Components.push_back(Unknown.Id);
	Toolbar.GetData().Nodes.push_back(Unknown);
	Property(Node(Toolbar, ActionFixture::List), "Images").Value = TDocumentReference(Unknown.Id);
	Property(Node(Toolbar, ToolbarFixture::Local), "ImageIndex").Value = std::int64_t{ 99 };
	try
	{
		NormalizeForm(Toolbar, Catalog, {}, Policy);
		CHECK(false);
	}
	catch (const TFormError& Error)
	{
		CHECK(Error.GetDiagnostic().Code == E::InvalidValue);
		CHECK(Error.GetDiagnostic().ComponentId == ToolbarFixture::Local);
	}
	Property(Node(Toolbar, ToolbarFixture::Bar), "Images").Value = TDocumentReference(Unknown.Id);
	const auto Deferred = NormalizeForm(Toolbar, Catalog, {}, Policy);
	CHECK(std::any_of(Deferred.GetData().Unresolved.begin(), Deferred.GetData().Unresolved.end(),
		[&](const auto& Rule)
		{
			return Rule.Id == Unknown.Id && Rule.Rule == "ToolbarImageIndex";
		}));
	for (const auto Class : { "TToolBar", "TPageControl", "TTreeView" })
	{
		TFormDocument Document;
		auto& Data = Document.GetData();
		Data.Root = Ident(1);
		TFormNode Root;
		Root.Id = Data.Root;
		Root.Class = "TForm";
		Root.Name = "Form1";
		Root.HasParent = true;
		Root.Components = { Ident(2) };
		TFormNode Container;
		Container.Id = Ident(2);
		Container.Class = Class;
		Container.Name = "Container";
		Container.HasParent = true;
		Container.Parent = TDocumentReference(Root.Id);
		Unknown = UnknownDataNode();
		Container.Components = { Unknown.Id, Ident(98) };
		TFormNode Wrong;
		Wrong.Id = Ident(98);
		Wrong.Class = "TComponent";
		Wrong.Name = "WrongChild";
		Data.Nodes = { Root, Container, Unknown, Wrong };
		Data.ZOrder.emplace_back(Root.Id).Children.push_back(Container.Id);
		if (Container.Class == "TPageControl")
			Data.ZOrder.emplace_back(Container.Id);
		try
		{
			NormalizeForm(Document, GetBuiltinFormComponents()->GetCatalog(), {}, Policy);
			CHECK(false);
		}
		catch (const TFormError& Error)
		{
			CHECK(Error.GetDiagnostic().Code == E::InvalidOwnership);
			CHECK(Error.GetDiagnostic().ComponentId == Container.Id);
			CHECK(Error.GetDiagnostic().ComponentClass == Container.Class);
		}
	}
	std::printf("7V_PARTIAL_GRAPH sibling_orders=3 menu_local=2 image_known_and_unknown=1 compositions=3\n");
}
