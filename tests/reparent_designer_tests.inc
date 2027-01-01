void ReparentPlannerCases(TFixture& F, const std::string& Id, const std::string& Destination)
{
	const auto Before = F.Snapshot();
	const auto BeforeHistory = F.Session().GetUndoCount();
	auto Seed = F.Session().BeginEdit("Reparent planner cases");
	const auto Container = Seed.Insert("TPanel", F.Root(), F.Root(), "CarriedContainer", false,
		std::array{ TFormProperty("Align", std::int64_t{ 1 }), TFormProperty("LayoutOrder", std::int64_t{ 8 }) });
	const auto Child = Seed.Insert("TButton", Container, Container, "CarriedChild", false,
		std::array{ TFormProperty("Align", std::int64_t{ 1 }), TFormProperty("LayoutOrder", std::int64_t{ 42 }) });
	const auto Other = Seed.Insert("TButton", F.Root(), F.Root(), "MovedOther", false,
		std::array{ TFormProperty("Align", std::int64_t{ 1 }), TFormProperty("LayoutOrder", std::int64_t{ -17 }) });
	const auto Popup = Seed.Insert("TContextMenu", F.Root(), {}, "RetainedPopup", false);
	Seed.SetProperties(Id, std::array{ TFormProperty("ContextMenu", TDocumentReference(Popup)) });
	Seed.SetEventSymbol(Id, "OnEditChange", "ComboEdited");
	CHECK(F.Session().Commit(std::move(Seed)));
	Access::Settle(*F.Shell);
	const std::array<std::string_view, 4> Selection{ Other, Child, Container, Id };
	F.Session().Select(Selection);
	Access::Settle(*F.Shell);
	const auto Snapshot = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	const bool Modified = F.Session().IsContentModified();
	const auto Plan = Access::ParentPlan(*F.Shell);
	CHECK(Plan->Roots == (std::vector<std::string>{ Id, Container, Other }));
	auto Candidate = Access::ParentCandidate(*F.Shell, *Plan, Destination);
	const auto Validated = Candidate.Validate();
	const auto Order = std::find_if(Validated.GetData().ZOrder.begin(), Validated.GetData().ZOrder.end(),
		[&](const auto& V)
		{
			return V.Container == Destination;
		});
	CHECK(Order != Validated.GetData().ZOrder.end() && Order->Children == (std::vector<std::string>{ Id, Container, Other }));
	CHECK(Node(Validated, Child).Parent.Id == Container && Node(Validated, Id).Events == Node(Snapshot.GetDocument(), Id).Events);
	CHECK(std::get<TDocumentReference>(Value(Node(Validated, Id), "ContextMenu")).Id == Popup);
	CHECK(std::get<std::int64_t>(Value(Node(Validated, Child), "LayoutOrder")) == 42 &&
		std::get<std::int64_t>(Value(Node(Validated, Other), "LayoutOrder")) == -17);
	for (const auto& Moved : { Container, Other })
		for (const auto* Name : { "Align", "Geometry", "MinWidth", "MinHeight", "LayoutOrder" })
			CHECK(Value(Node(Validated, Moved), Name) == Value(Node(Snapshot.GetDocument(), Moved), Name));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			(void)Access::ParentCandidate(*F.Shell, *Plan, Child);
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			(void)Access::ParentCandidate(*F.Shell, *Plan, Container);
		}));
	CHECK(Access::ParentCandidate(*F.Shell, *Plan, F.Root()).Validate() == Snapshot.GetDocument());
	CHECK(&F.Snapshot().GetDocument() == &Snapshot.GetDocument() && F.Session().GetUndoCount() == History &&
		F.Session().IsContentModified() == Modified && std::ranges::equal(F.Session().GetSelection(), Selection));
	if (Failures)
		throw TScenarioFailure{};

	F.Select(F.Root());
	CHECK(!Access::ParentCurrent(*F.Shell, *Plan));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			(void)Access::ParentPlan(*F.Shell);
		}));
	F.Session().Select(std::array<std::string_view, 2>{ Id, Popup });
	Access::Settle(*F.Shell);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			(void)Access::ParentPlan(*F.Shell);
		}));
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Before.GetDocument() && F.Session().GetUndoCount() == BeforeHistory);
	F.Select(Id);
	std::puts(
		"7T_REPARENT_PLAN topmost=1 structural_sibling_order=1 layout_order_retained=1 aligned_bounds_retained=1 ids_references_events=1 atomic_refusal=1 root_nonvisual_refused=1 stale_selection=1");
}
