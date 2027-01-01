void DesignerBands()
{
	TFixture F;
	auto Create = F.Session().BeginEdit("Place cool bar");
	const auto Pages = Create.Insert("TPageControl", F.Root(), F.Root(), "Pages", false,
		std::array{ TFormProperty("Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 360, 220 } }) });
	const auto Sheet = Create.Insert("TTabSheet", Pages, Pages, "Page", false);
	const auto Bar = Create.Insert("TCoolBar", Sheet, Sheet, "Commands", false);
	F.Session().Commit(std::move(Create));
	Access::Settle(*F.Shell);
	F.Select(Bar);
	DesignerToolboxInput(*F.Shell, "TToolBar");
	F.Pointer(Bar, 8, 8);
	Access::Settle(*F.Shell);
	const auto Toolbar = Access::Selected(*F.Shell);
	const auto Children = Node(F.Snapshot().GetDocument(), Bar).Components;
	if (Children.size() != 2)
		throw std::runtime_error("Expected a toolbar and its band after placement: " + Utf8(F.Status()));
	CHECK(Children.front() == Toolbar);
	const auto Band = Children.at(1);
	F.Select(Bar);
	CHECK(F.Row("Bands").Editor == TPropertyEditorKind::Dialog && F.Row("Bands").Value == L"1 bands");
	EditCheckedItems(F, "Bands",
		[&](TForm& Dialog)
		{
			CheckedEditorButton(Dialog, "Add");
			CheckedEditorButton(Dialog, "MoveUp");
			CheckedEditorButton(Dialog, "OK");
		});
	CHECK(Node(F.Snapshot().GetDocument(), Bar).Components.at(2) == Band);
	F.Select(Band);
	F.Type("Text", L"Actions");
	F.Commit();
	F.Select(Toolbar);
	F.Type("Name", L"ActionsToolbar");
	F.Commit();
	auto Place = F.Session().BeginEdit("Place a control bar band");
	const auto Strips = Place.Insert("TControlBar", F.Root(), F.Root(), "Strips", false);
	const auto Pane = Place.Insert("TPanel", F.Root(), Strips, "Pane", false);
	Place.SetProperties(Pane, std::array{ TFormProperty("BandTop", std::int64_t{ 52 }) });
	F.Session().Commit(std::move(Place));
	const auto File = Directory / L"Bands.dclForm";
	F.Path(File);
	F.Click(K::SaveAs);
	const auto Before = F.Snapshot();
	Open(F, File);
	const auto Rebind = [&](const std::string& Id)
	{
		return ReopenedId(Before.GetDocument(), F.Snapshot().GetDocument(), Id);
	};
	const auto LoadedBar = Rebind(Bar);
	const auto LoadedToolbar = Rebind(Toolbar);
	const auto LoadedBand = Rebind(Band);
	const auto LoadedPane = Rebind(Pane);
	CHECK(std::get<std::int64_t>(Value(Node(F.Snapshot().GetDocument(), LoadedPane), "BandTop")) == 52);
	CHECK(std::get<TDocumentReference>(Value(Node(F.Snapshot().GetDocument(), LoadedBand), "Control")).Id == LoadedToolbar);
	F.Select(LoadedToolbar);
	F.Click(K::Delete);
	CHECK(!std::get<TDocumentReference>(Value(Node(F.Snapshot().GetDocument(), LoadedBand), "Control")).Id);
	F.Click(K::Undo);
	CHECK(std::get<TDocumentReference>(Value(Node(F.Snapshot().GetDocument(), LoadedBand), "Control")).Id == LoadedToolbar);
	F.Select(LoadedBar);
	const auto& Catalog = GetBuiltinFormComponents()->GetCatalog();
	const auto Fragment = ReadFragment(WriteFragment(CopyComponents(F.Session()), Catalog), Catalog);
	CHECK(PasteComponents(F.Session(), Fragment, F.Root(), 1000, 1000));
	const auto Copy = F.Session().GetSelection().front();
	const auto Snapshot = F.Snapshot();
	const auto& Doc = Snapshot.GetDocument();
	const auto& CopiedBand = Node(Doc, Node(Doc, Copy).Components.at(2));
	const auto CopiedChild = std::get<TDocumentReference>(Value(CopiedBand, "Control")).Id;
	CHECK(CopiedChild && *CopiedChild != LoadedToolbar && Node(Doc, *CopiedChild).Parent.Id == Copy);
}
