void SplitterVisibleProof(TFixture& F)
{
	auto& S = *F.Shell;
	const auto Original = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	const auto Saved = Access::Path(S);
	const auto Selected = std::vector<std::string>(F.Session().GetSelection().begin(), F.Session().GetSelection().end());
	auto Edit = F.Session().BeginEdit("Visible splitter authoring fixture");
	Edit.SetProperties(F.Root(),
		std::array{ TFormProperty("Geometry",
			[&]
			{
				auto Geometry =
					std::get<Dcl::TFormGeometry>(std::get<Dcl::TControlGeometry>(Value(Node(F.Snapshot().GetDocument(), F.Root()), "Geometry")));
				Geometry.ClientSize.Width = 600;
				Geometry.ClientSize.Height = 400;
				return Dcl::TControlGeometry{ Geometry };
			}()) });
	const auto Host = Edit.Insert("TPanel", F.Root(), F.Root(), "SplitterHost", false,
		std::array{ TFormProperty("Geometry",
			[&]
			{
				auto Geometry = std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(*Dcl::TPanel::StaticClass().FindDefault("Geometry")));
				Geometry.Position.X = 20;
				Geometry.Position.Y = 20;
				Geometry.Width = 500;
				Geometry.Height = 320;
				return Dcl::TControlGeometry{ Geometry };
			}()) });
	const auto Edge = Edit.Insert("TPanel", Host, Host, "SplitterEdge", false,
		std::array{ TFormProperty("Align", std::int64_t{ 3 }),
			TFormProperty("Geometry",
				[&]
				{
					auto Geometry =
						std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(*Dcl::TPanel::StaticClass().FindDefault("Geometry")));
					Geometry.Width = 240;
					return Dcl::TControlGeometry{ Geometry };
				}()),
			TFormProperty("MinWidth", std::int64_t{ 120 }) });
	const auto Split = Edit.Insert("TSplitter", Host, Host, "Splitter", false);
	const auto Client = Edit.Insert("TPanel", Host, Host, "SplitterClient", false,
		std::array{ TFormProperty("Align", std::int64_t{ 5 }), TFormProperty("MinWidth", std::int64_t{ 100 }) });
	Edit.SetProperties(
		Split, std::array{ TFormProperty("EdgePane", TDocumentReference(Edge)), TFormProperty("ClientPane", TDocumentReference(Client)) });
	CHECK(F.Session().Commit(std::move(Edit)));
	F.Select(Split);
	Access::Settle(S);
	CHECK(IsWindowVisible(S.GetHandle()) && Access::HasPreview(S) && Access::AdornmentError(S).empty());
	const auto Seed = F.Snapshot();
	const auto SeedHistory = F.Session().GetUndoCount();
	CHECK(SeedHistory == History + 1 && Access::Scene(S).Id == Split && Access::Scene(S).Eligible && Access::Scene(S).Shape.GripCount == 1 &&
		Access::Scene(S).Shape.Grips[0].second == TGrip::E);
	SplitterOutline(S);
	auto* Native = Access::Preview(S).GetReference<TSplitter>(Split).Get();
	const auto Window = Native->GetHandle();
	NativeSendMessage(Window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(2, 20));
	NativeSendMessage(Window, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(32, 20));
	NativeSendMessage(Window, WM_LBUTTONUP, 0, MAKELPARAM(32, 20));
	NativeSendMessage(Window, WM_KEYDOWN, VK_RIGHT, 0);
	Access::Settle(S);
	CHECK(F.Snapshot().GetDocument() == Seed.GetDocument() && F.Session().GetUndoCount() == SeedHistory && !Native->GetIsResizing() &&
		!Detail::TLayoutTestAccess::Observe(*Native).Ghost && Native->GetOnMoved().GetBindingKind() == TEventBindingKind::Empty);
	SplitterGrip(F, 11);
	CHECK(std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(Node(F.Snapshot().GetDocument(), Split), "Geometry"))).Width.value() ==
			16 &&
		std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(Node(F.Snapshot().GetDocument(), Edge), "Geometry"))).Width.value() ==
			240 &&
		F.Session().GetUndoCount() == SeedHistory + 1);
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Seed.GetDocument());
	F.Click(K::Redo);
	F.Click(K::Undo);
	F.Select(Edge);
	SplitterGrip(F, 13);
	CHECK(std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(Node(F.Snapshot().GetDocument(), Edge), "Geometry"))).Width.value() ==
			253 &&
		F.Session().GetUndoCount() == SeedHistory + 1 &&
		std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(Value(Node(F.Snapshot().GetDocument(), Split), "Geometry"))).Width.value() ==
			5);
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Seed.GetDocument());
	F.Select(Split);
	SplitterOutline(S);
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Original.GetDocument() && F.Session().GetUndoCount() == History && Access::Path(S) == Saved);
	CHECK(std::equal(Selected.begin(), Selected.end(), F.Session().GetSelection().begin(), F.Session().GetSelection().end()));
	CHECK(!F.App.GetLastException());
	std::printf(
		"7M_VISIBLE_SPLITTER_AUTHORING existing_layout_actor=1 body_key_inert=1 own_grip_edits_splitter=1 pane_grip_edits_pane=1 exact_undo_document_selection=1 zero_additional_shows=1\n");
}
