constexpr char SplitHost[] = "00000000000000000000000000000002", SplitEdge[] = "00000000000000000000000000000005",
			   SplitId[] = "00000000000000000000000000000003", SplitClient[] = "00000000000000000000000000000004";

void SplitterDesignerLoad(TFixture& F)
{
	Access::LoadFixture(*F.Shell, Fs::path(DCL_FIXTURES) / L"splitter-layout.dclForm");
	Access::Settle(*F.Shell);
	CHECK(Access::HasPreview(*F.Shell) && Access::PreviewError(*F.Shell).empty());
}

void SplitterChoose(TFixture& F, std::string_view Property, std::string_view Token, bool Accepted = true)
{
	auto& Grid = F.Grid(Property);
	const auto Key = F.RowKey(Property);
	Access::InspectorPage(*F.Shell, false);
	CHECK(Grid.SelectRow(Key) && Grid.BeginEdit());
	auto& Editor = dynamic_cast<Dcl::Detail::TGridPickEdit&>(*Grid.GetEditControl());
	const auto Choices = Grid.ResolveChoices(Key);
	const std::wstring WideToken(Token.begin(), Token.end());
	const auto Found = std::find_if(Choices.begin(), Choices.end(),
		[&](const auto& C)
		{
			return C.Token == WideToken;
		});
	CHECK(Found != Choices.end());
	if (Found == Choices.end())
		throw TScenarioFailure{};
	Editor.SetSelectedIndex(static_cast<std::size_t>(Found - Choices.begin()));
	NativeSendMessage(Editor.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
	if (Accepted && Grid.HasPendingEdit())
		NativeSendMessage(Editor.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
	Access::Settle(*F.Shell);
	CHECK(Grid.HasPendingEdit() != Accepted);
}

void SplitterOutline(TDesignerShell& S)
{
	std::array<Detail::TProjectedAdornmentCell, 64> Cells;
	const auto Count = Detail::TDesignTestAccess::AdornmentCells(Access::Canvas(S), Cells);
	const auto Plane = Detail::TDesignTestAccess::Plane(Access::Canvas(S));
	CHECK(Plane && Count >= 4);
	if (!Plane || Count < 4)
		throw TScenarioFailure{};
	RECT Client{};
	CHECK(GetClientRect(Plane, &Client));
	TImageBitmap Image(Client.right, Client.bottom);
	NativeSendMessage(Plane, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Dc), PRF_CLIENT);
	bool Correct = true;
	for (std::size_t I = 0; I < Count; ++I)
	{
		const auto R = Cells[I].Bounds;
		const POINT P{ R.Left + (R.Width - 1) / 2, R.Top + (R.Height - 1) / 2 };
		auto Expected = Cells[I].Color;
		for (std::size_t J = I + 1; J < Count; ++J)
			if (Detail::PixelContains(Cells[J].Bounds, { P.x, P.y }))
				Expected = Cells[J].Color;
		const auto Actual = Image.Pixel(P.x, P.y);
		Correct = Correct && Actual == Expected;
		if (Actual != Expected)
			std::printf(
				"7M_SPLITTER_OUTLINE_FAILURE cell=%zu point=%ld,%ld actual=%06lx expected=%06lx plane=%p\n", I, P.x, P.y, Actual, Expected, Plane);
	}
	CHECK(Correct);
	if (!Correct)
	{
		Image.Save(Directory / L"7m-splitter-outline-failure.bmp");
		throw TScenarioFailure{};
	}
	std::printf("7M_SPLITTER_OUTLINE cells=%zu native_printclient_exact=1 existing_layout_show=1\n", Count);
}

void SplitterLogicalOutline(TDesignerShell& S)
{
	const auto Scene = Access::PreparedScene(S);
	const auto* Split = dynamic_cast<TSplitter*>(Scene.Selected.Get());
	CHECK(Split);
	if (!Split)
		throw TScenarioFailure{};
	const auto Expected = GeometryLayoutReady(Scene.Root, Scene.Align, Split->GetParent()->GetLayoutStatus()) &&
		AllowsGrip(TGrip::E, Scene.Root, Scene.Align, Scene.HeightKind);
	CHECK(Scene.Align == TAlign::Left && Scene.Eligible == Expected && Expected && Scene.Shape.Count > 0 && Scene.Shape.GripCount == 1 &&
		Scene.Shape.Grips[0].second == TGrip::E);
	std::printf("7M_LOGICAL_SPLITTER_OUTLINE cells=%zu grips=%zu eligible=%u inward_width_axis=1 rule7k=1 hidden=1\n", Scene.Shape.Count,
		Scene.Shape.GripCount, Scene.Eligible);
}

void SplitterGrip(TFixture& F, int Delta)
{
	auto& S = *F.Shell;
	const auto Scene = Access::PreparedScene(S);
	CHECK(Scene.Eligible && Scene.Shape.GripCount == 1 && Scene.Shape.Grips[0].second == TGrip::E);
	const auto R = Scene.Shape.Grips[0].first;
	const POINT P{ static_cast<LONG>((R.Left + R.Right) / 2), static_cast<LONG>((R.Top + R.Bottom) / 2) };
	const auto Window = Access::Canvas(S).GetHandle(), Plane = Detail::TDesignTestAccess::Plane(Access::Canvas(S));
	CHECK(Plane);
	if (!Plane)
		throw TScenarioFailure{};
	auto PlanePoint = P;
	MapWindowPoints(Window, Plane, &PlanePoint, 1);
	const auto PixelDelta = NativeLength(Access::Canvas(S), Delta);
	NativeSendMessage(Plane, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(PlanePoint.x, PlanePoint.y));
	NativeSendMessage(Window, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(P.x + PixelDelta, P.y));
	NativeSendMessage(Window, WM_LBUTTONUP, 0, MAKELPARAM(P.x + PixelDelta, P.y));
	Access::Settle(S);
}

void SplitterDesignerFoundation()
{
	const auto BeforeFailures = Failures;
	TFixture F;
	auto& S = *F.Shell;
	const auto& Entry = Access::Catalog(S).Find("TSplitter");
	CHECK(Entry.DisplayName == L"Splitter" && Entry.Category == L"Containers" && Entry.NameSeed == "Splitter" && Entry.IsPlaceable() &&
		Entry.IsVisual() && !Entry.TrayItem);
	CHECK(F.Control<TListView>("Toolbox").FindItem("TSplitter"));
	const auto Initial = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	DesignerToolboxInput(S, "TSplitter");
	F.Pointer(F.Root(), 17, 23);
	Access::Settle(S);
	const auto Placed = Access::Selected(S);
	const auto& N = Node(F.Snapshot().GetDocument(), Placed);
	CHECK(N.Class == "TSplitter" && N.Name == "Splitter1" && N.Parent.Id == F.Root() && Access::BrowserNode(S, Placed));
	CHECK(std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(N, "Geometry"))).Width.value() == 5 &&
		std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(N, "Geometry"))).Height.value() == 5 &&
		std::get<std::int64_t>(Value(N, "Align")) == 3 && !std::get<TDocumentReference>(Value(N, "EdgePane")).Id &&
		!std::get<TDocumentReference>(Value(N, "ClientPane")).Id && F.Session().GetUndoCount() == History + 1);
	CHECK(!F.Control<TPropertyGrid>("PropertiesGrid").FindRow("property:Caption") && F.Row("OnMoved").Editor == TPropertyEditorKind::Text);
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Initial.GetDocument());
	auto PagesEdit = F.Session().BeginEdit("Splitter sheet placement fixture");
	const auto Pages = PagesEdit.Insert("TPageControl", F.Root(), F.Root(), "Pages", false,
		std::array{ TFormProperty("Geometry",
			[&]
			{
				auto Geometry =
					std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(*Dcl::TPageControl::StaticClass().FindDefault("Geometry")));
				Geometry.Width = 360;
				Geometry.Height = 220;
				return Dcl::TControlGeometry{ Geometry };
			}()) });
	const auto Sheet = PagesEdit.Insert("TTabSheet", Pages, Pages, "Page", false);
	CHECK(F.Session().Commit(std::move(PagesEdit)));
	Access::Settle(S);
	F.Select(Sheet);
	RECT SheetClient{};
	CHECK(GetClientRect(Access::Preview(S).GetReference<TTabSheet>(Sheet).Get()->GetHandle(), &SheetClient));
	CHECK(PtInRect(&SheetClient, POINT{ 17, 23 }));
	DesignerToolboxInput(S, "TSplitter");
	F.Pointer(Sheet, 17, 23);
	Access::Settle(S);
	const auto SheetSplit = Access::Selected(S);
	const auto& SheetNode = Node(F.Snapshot().GetDocument(), Sheet);
	CHECK(Node(F.Snapshot().GetDocument(), SheetSplit).Class == "TSplitter" && Node(F.Snapshot().GetDocument(), SheetSplit).Parent.Id == Sheet &&
		std::find(SheetNode.Components.begin(), SheetNode.Components.end(), SheetSplit) != SheetNode.Components.end());
	CHECK(F.Session().GetUndoCount() == History + 2 && !Access::Preview(S).GetReference<TSplitter>(SheetSplit).Get()->GetEdgePane() &&
		!Access::Preview(S).GetReference<TSplitter>(SheetSplit).Get()->GetClientPane());
	F.Click(K::Undo);
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Initial.GetDocument());
	SplitterDesignerLoad(F);
	F.Select(SplitId);
	const auto CheckPaneWidth = [&](int Width)
	{
		const auto& Pane = Node(F.Snapshot().GetDocument(), SplitEdge);
		const auto Geometry = std::get<TControlGeometry>(Value(Pane, "Geometry"));
		const auto& Live = *Access::Preview(S).GetReference<TPanel>(SplitEdge).Get();
		const auto Assigned = Live.GetNativeBounds().value().Width;
		CHECK(std::get<TChildGeometry>(Geometry).Width == Width && Live.GetGeometry() == Geometry &&
			Assigned == LogicalToPixels(TLogicalSize{ Width, 0 }, Live.GetWindowDpi().value()).Width);
	};
	const auto ReparentBefore = F.Snapshot();
	const auto ReparentHistory = F.Session().GetUndoCount();
	const auto ReparentPlan = Access::ParentPlan(*F.Shell);
	CHECK(std::none_of(ReparentPlan->Choices.begin(), ReparentPlan->Choices.end(),
		[&](const auto& C)
		{
			return C.Id == F.Root();
		}));
	CHECK(Throws<TFormError>(
		[&]
		{
			(void)Access::ParentCandidate(*F.Shell, *ReparentPlan, F.Root());
		}));
	CHECK(&F.Snapshot().GetDocument() == &ReparentBefore.GetDocument() && F.Session().GetUndoCount() == ReparentHistory);
	CHECK(F.Row("EdgePane").Editor == TPropertyEditorKind::Reference && F.Choices("EdgePane").size() == 2 && F.Choices("ClientPane").size() == 2);
	CheckPaneWidth(240);
	Access::InspectorPage(S, false);
	auto& Grid = F.Grid("EdgePane");
	CHECK(Grid.SelectRow("property:EdgePane"));
	Access::Settle(S);
	SplitterLogicalOutline(S);
	const auto Bound = F.Snapshot();
	const auto BoundHistory = F.Session().GetUndoCount();
	auto* Split = Access::Preview(S).GetReference<TSplitter>(SplitId).Get();
	const auto Window = Split->GetHandle();
	NativeSendMessage(Window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(2, 20));
	NativeSendMessage(Window, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(32, 20));
	NativeSendMessage(Window, WM_LBUTTONUP, 0, MAKELPARAM(32, 20));
	NativeSendMessage(Window, WM_KEYDOWN, VK_RIGHT, 0);
	Access::Settle(S);
	CHECK(&F.Snapshot().GetDocument() == &Bound.GetDocument() && F.Session().GetUndoCount() == BoundHistory && !Split->GetIsResizing() &&
		!Detail::TLayoutTestAccess::Observe(*Split).Ghost);
	SplitterChoose(F, "EdgePane", SplitEdge);
	CHECK(F.Session().GetUndoCount() == BoundHistory);
	CHECK(F.Choices("Align").size() == 4);
	SplitterChoose(F, "Align", "2", false);
	CHECK(F.Grid("Align").HasPendingEdit() && F.Snapshot().GetDocument() == Bound.GetDocument() && F.Session().GetUndoCount() == BoundHistory);
	F.Cancel();
	F.Type("LayoutOrder", L"-1");
	F.Commit();
	CHECK(F.Grid("LayoutOrder").HasPendingEdit() && F.Snapshot().GetDocument() == Bound.GetDocument());
	F.Cancel();
	F.Type("MinWidth", L"-1");
	F.Commit();
	CHECK(F.Grid("MinWidth").HasPendingEdit() && F.Session().GetUndoCount() == BoundHistory);
	F.Cancel();
	F.Select(SplitEdge);
	F.Type("Geometry.width", L"260");
	F.Commit();
	Access::Settle(S);
	CHECK(F.Session().GetUndoCount() == BoundHistory + 1 &&
		std::get<Dcl::TChildGeometry>(Access::Preview(S).GetReference<TPanel>(SplitEdge).Get()->GetGeometry()).Width.value() == 260);
	F.Select(SplitId);
	CheckPaneWidth(260);
	const auto Batches = Detail::TLayoutTestAccess::ResizeBatches();
	Access::Refresh(S);
	const auto After = Detail::TLayoutTestAccess::ResizeBatches();
	CHECK(After.BuildingCaptures > Batches.BuildingCaptures && After.BuildingAllocations == Batches.BuildingAllocations);
	Access::FailPreview(S);
	F.Click(K::RetryPreview);
	CHECK(!Access::HasPreview(S));
	F.Click(K::RetryPreview);
	CHECK(Access::HasPreview(S) && F.Session().GetUndoCount() == BoundHistory + 1);
	F.Select(SplitId);
	SplitterLogicalOutline(S);
	CHECK(!F.App.GetLastException());
	if (Failures != BeforeFailures)
		throw TScenarioFailure{};
	std::printf(
		"7M_DESIGN_FOUNDATION class20_toolbox_tree=1 unbound_left5=1 sheet_placement_owner_parent=1 filtered_refs=1 description=1 inert_native=1 logical_outline=1 one_history_noop_refusal_undo=1 building_allocations=0 retry=1\n");
}
