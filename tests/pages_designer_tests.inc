void PagesDesignerFoundation()
{
	const auto BeforeFailures = Failures;
	TFixture F;
	auto& S = *F.Shell;
	// The inspector toolbar orders categorized, alphabetical, then the properties and events pages.
	auto& Inspector = Access::InspectorToolbar(S);
	CHECK(Inspector.GetItemCount() == 5 && Inspector.GetItem(2).GetStyle() == TToolBarButtonStyle::Separator);
	CHECK(Inspector.GetItem(0).GetCaption() == L"Categorized" && Inspector.GetItem(1).GetCaption() == L"Alphabetical");
	CHECK(Inspector.GetItem(3).GetCaption() == L"Properties" && Inspector.GetItem(4).GetCaption() == L"Events");
	CHECK(Inspector.GetItem(0).GetChecked() && !Inspector.GetItem(1).GetChecked());
	CHECK(Inspector.GetItem(3).GetChecked() && !Inspector.GetItem(4).GetChecked() && !Access::InspectorEvents(S));
	CHECK(Access::Catalog(S).Find("TPageControl").IsPlaceable());
	CHECK(!Access::Catalog(S).Find("TTabSheet").IsPlaceable() && !F.Control<TListView>("Toolbox").FindItem("TTabSheet"));
	auto Edit = F.Session().BeginEdit("Pages designer fixture");
	const auto Pages = Edit.Insert("TPageControl", F.Root(), F.Root(), "Pages", false,
		std::array{ TFormProperty("Geometry",
						[&]
						{
							auto Geometry = std::get<Dcl::TChildGeometry>(
								std::get<Dcl::TControlGeometry>(*Dcl::TPageControl::StaticClass().FindDefault("Geometry")));
							Geometry.Width = 360;
							Geometry.Height = 220;
							return Dcl::TControlGeometry{ Geometry };
						}()),
			TFormProperty("TabPosition", std::int64_t{ 1 }) });
	const auto A = Edit.Insert("TTabSheet", Pages, Pages, "Page", true, std::array{ TFormProperty("Caption", std::string("First")) });
	const auto B = Edit.Insert("TTabSheet", Pages, Pages, "Page", true, std::array{ TFormProperty("Caption", std::string("Second")) });
	Edit.SetResultSelection(std::array<std::string_view, 1>{ Pages });
	CHECK(F.Session().Commit(std::move(Edit)));
	Access::Settle(S);
	CHECK(Access::HasPreview(S) && Access::PreviewError(S).empty() && Access::AdornmentError(S).empty());
	CHECK(!F.Row("TabPosition").ReadOnly && F.Choices("TabPosition").size() == 4);
	const auto Baseline = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	F.Select(B);
	auto* Control = Access::Preview(S).GetReference<TPageControl>(Pages).Get();
	CHECK(Control->GetTabPosition() == TTabPosition::Bottom);
	CHECK(Control->GetActivePage().Get() == Access::Preview(S).GetReference<TTabSheet>(B).Get() && !Control->GetConfiguredActivePage());
	CHECK(&F.Snapshot().GetDocument() == &Baseline.GetDocument() && F.Session().GetUndoCount() == History);
	const auto Scene = Access::PreparedScene(S);
	CHECK(Scene.Fixed && !Scene.Eligible && Scene.Shape.GripCount == 0);
	CHECK(!F.Control<TPropertyGrid>("PropertiesGrid").FindRow("property:Geometry") && F.Row("MinWidth").ReadOnly == false);
	RECT Tab{};
	CHECK(NativeSendMessage(Control->GetHandle(), TCM_GETITEMRECT, 0, reinterpret_cast<LPARAM>(&Tab)));
	F.Pointer(Pages, (Tab.left + Tab.right) / 2, (Tab.top + Tab.bottom) / 2);
	CHECK(Access::Selected(S) == A && Control->GetActivePage().Get() == Access::Preview(S).GetReference<TTabSheet>(A).Get());
	CHECK(F.Session().GetUndoCount() == History && !Control->GetConfiguredActivePage());
	F.Select(B);
	F.Click(K::AddPage);
	const auto Added = Access::Selected(S);
	CHECK(Node(F.Snapshot().GetDocument(), Added).Name == "Page3" &&
		std::get<std::string>(Value(Node(F.Snapshot().GetDocument(), Added), "Caption")) == "Page");
	CHECK(F.Session().GetUndoCount() == History + 1);
	F.Click(K::InsertPage);
	const auto Inserted = Access::Selected(S);
	CHECK(Node(F.Snapshot().GetDocument(), Inserted).Name == "Page4");
	F.Click(K::SetActivePage);
	const auto Configured = F.Snapshot();
	const auto ConfigHistory = F.Session().GetUndoCount();
	CHECK(std::get<TDocumentReference>(Value(Node(Configured.GetDocument(), Pages), "ActivePage")).Id == Inserted);
	F.Click(K::SetActivePage);
	CHECK(F.Session().GetUndoCount() == ConfigHistory);
	F.Click(K::Delete);
	CHECK(F.Session().GetUndoCount() == ConfigHistory + 1 &&
		!std::get<TDocumentReference>(Value(Node(F.Snapshot().GetDocument(), Pages), "ActivePage")).Id);
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Configured.GetDocument() && Access::Selected(S) == Inserted);
	CHECK(Access::Preview(S).GetReference<TPageControl>(Pages).Get()->GetConfiguredActivePage().Get() ==
		Access::Preview(S).GetReference<TTabSheet>(Inserted).Get());
	F.Select(Pages);
	CHECK(F.Choices("ActivePage").size() == 5 && F.Choices("ActivePage").front().Label == L"(auto)");
	F.Select(A);
	CHECK(!F.Row("TabVisible").ReadOnly);
	auto Hide = F.Session().BeginEdit("Hide first header");
	Hide.SetProperties(A, std::array{ TFormProperty{ "TabVisible", false } });
	CHECK(F.Session().Commit(std::move(Hide)));
	Access::Settle(S);
	F.Select(A);
	Control = Access::Preview(S).GetReference<TPageControl>(Pages).Get();
	CHECK(Control->GetActivePage().Get() == &Control->GetPage(0) && TabCtrl_GetItemCount(Control->GetHandle()) == 3);
	CHECK(TabCtrl_GetItemRect(Control->GetHandle(), 0, &Tab));
	F.Pointer(Pages, (Tab.left + Tab.right) / 2, (Tab.top + Tab.bottom) / 2);
	CHECK(Access::Selected(S) == B);
	CHECK(!F.App.GetLastException());
	if (Failures != BeforeFailures)
		throw TScenarioFailure{};
	std::printf(
		"7L_DESIGN_FOUNDATION classes=20 structural_sheet=1 tabs_tree_view_only=1 no_sheet_grips=1 naming=1 configured_delete_undo=1 filtered_reference=1\n");
}
