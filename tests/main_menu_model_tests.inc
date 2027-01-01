void MenuModel()
{
	const auto Catalog = MenuFixture::Catalog();
	TEditingSessionOptions Options;
	Options.InitiallySaved = true;
	TEditingSession Session(MenuFixture::Document(true), Catalog, Options);
	const std::array<std::string_view, 2> Both{ MenuFixture::Menu, ActionFixture::List };
	Session.Select(Both);
	const auto Saved = Session.GetSnapshot();
	const auto* Identity = &Saved.GetDocument();
	const auto Selection = std::vector<std::string>(Session.GetSelection().begin(), Session.GetSelection().end());
	const auto Same = [&]
	{
		CHECK(&Session.GetSnapshot().GetDocument() == Identity && Session.GetUndoCount() == 0 && Session.GetRedoCount() == 0 &&
			!Session.IsContentModified() && std::vector<std::string>(Session.GetSelection().begin(), Session.GetSelection().end()) == Selection);
	};
	const auto Refuse = [&](auto&& Work)
	{
		CHECK(Throws<TFormError>(Work));
		Same();
	};
	Refuse(
		[&]
		{
			auto Edit = Session.BeginEdit("Invalid list clear");
			const std::array Patch{ TFormProperty("ActionList", TDocumentReference{}) };
			Edit.SetProperties(ActionFixture::Root, Patch);
			Session.Commit(std::move(Edit));
		});
	Refuse(
		[&]
		{
			auto Edit = Session.BeginEdit("Invalid kind");
			const std::array Patch{ TFormProperty("Kind", std::int64_t{ 2 }) };
			Edit.SetProperties(MenuFixture::Item, Patch);
			Session.Commit(std::move(Edit));
		});
	Refuse(
		[&]
		{
			auto Edit = Session.BeginEdit("Invalid delete");
			const std::array<std::string_view, 1> Ids{ ActionFixture::List };
			Edit.Delete(Ids);
			Session.Commit(std::move(Edit));
		});
	const auto Copy = CopyComponents(Session);
	CHECK(Copy.OwnershipRoots.size() == 2 && Copy.Nodes.size() == 8);
	CHECK(PasteComponents(Session, Copy, ActionFixture::Root, 0, 0, ActionFixture::Root));
	const auto& Pasted = Session.GetSnapshot().GetDocument();
	const auto Find = [&](std::string_view Id) -> const TFormNode&
	{
		for (const auto& N : Pasted.GetData().Nodes)
			if (N.Id == Id)
				return N;
		throw std::runtime_error("Missing pasted node.");
	};
	std::string Menu, List;
	for (const auto& Id : Session.GetSelection())
	{
		const auto& N = Find(Id);
		if (N.Class == "TMainMenu")
			Menu = Id;
		else if (N.Class == "TActionList")
			List = Id;
	}
	CHECK(!Menu.empty() && !List.empty() && Menu != MenuFixture::Menu && List != ActionFixture::List);
	const auto& Item = Find(Find(Find(Menu).Components[0]).Components[0]);
	const auto Ref = [&](const TFormNode& N, std::string_view Name) -> std::optional<std::string>
	{
		for (const auto& P : N.Properties)
			if (P.Name == Name)
				return std::get<TDocumentReference>(P.Value).Id;
		throw std::runtime_error("Missing reference.");
	};
	CHECK(Ref(Item, "Action") == Find(List).Components[0] && Ref(Find(ActionFixture::Root), "MainMenu") == MenuFixture::Menu &&
		Ref(Find(ActionFixture::Root), "ActionList") == ActionFixture::List);
	auto Attach = Session.BeginEdit("Attach cloned pair");
	const std::array Patch{ TFormProperty("ActionList", TDocumentReference(List)), TFormProperty("MainMenu", TDocumentReference(Menu)) };
	Attach.SetProperties(ActionFixture::Root, Patch);
	CHECK(Session.Commit(std::move(Attach)));
	CHECK(Session.Undo() && Session.Undo() && Session.GetSnapshot().GetDocument() == Saved.GetDocument() && !Session.IsContentModified());
	CHECK(Session.Redo() && Session.Redo());
	const std::array<std::string_view, 1> OnlyMenu{ MenuFixture::Menu };
	Session.Select(OnlyMenu);
	CHECK(!CopyComponents(Session).ExternalReferences.empty());
	auto Clear = Session.BeginEdit("Detach menu");
	const std::array ClearPatch{ TFormProperty("MainMenu", TDocumentReference{}) };
	Clear.SetProperties(ActionFixture::Root, ClearPatch);
	CHECK(Session.Commit(std::move(Clear)));
	const auto& Detached = Session.GetSnapshot().GetDocument();
	bool Retained = false;
	for (const auto& N : Detached.GetData().Nodes)
		if (N.Id == MenuFixture::Item)
			Retained = Ref(N, "Action") == ActionFixture::First;
	CHECK(Retained);
	auto Kind = Session.BeginEdit("Explicit kind change");
	const std::array KindPatch{ TFormProperty("Kind", std::int64_t{ 1 }), TFormProperty("Caption", std::string{}), TFormProperty("Enabled", true),
		TFormProperty("Checked", false), TFormProperty("Action", TDocumentReference{}) };
	Kind.SetProperties(MenuFixture::Item, KindPatch);
	Kind.ClearEvent(MenuFixture::Item, "OnClick");
	CHECK(Session.Commit(std::move(Kind)) && Session.Undo() && Session.Redo());
	const std::array DefaultPatch{ TFormProperty("Default", true) };
	auto Choose = Session.BeginEdit("Set default menu item");
	Choose.SetProperties(MenuFixture::Submenu, DefaultPatch);
	CHECK(Session.Commit(std::move(Choose)));
	const auto PriorDefault = Session.GetSnapshot();
	auto Replace = Session.BeginEdit("Replace default menu item");
	Replace.SetProperties(MenuFixture::Empty, DefaultPatch);
	CHECK(Session.Commit(std::move(Replace)) && Session.Undo());
	CHECK(Session.GetSnapshot().GetDocument() == PriorDefault.GetDocument());
	const std::array Radio{ TFormProperty("RadioItem", true), TFormProperty("Checked", true) };
	auto First = Session.BeginEdit("First radio choice");
	First.SetProperties(MenuFixture::Submenu, Radio);
	CHECK(Session.Commit(std::move(First)));
	const auto BeforeRadio = Session.GetSnapshot();
	auto Second = Session.BeginEdit("Second radio choice");
	Second.SetProperties(MenuFixture::Empty, Radio);
	CHECK(Session.Commit(std::move(Second)));
	const auto AfterRadio = Session.GetSnapshot();
	CHECK(Session.Undo() && Session.GetSnapshot().GetDocument() == BeforeRadio.GetDocument());
	CHECK(Session.Redo() && Session.GetSnapshot().GetDocument() == AfterRadio.GetDocument());
}
