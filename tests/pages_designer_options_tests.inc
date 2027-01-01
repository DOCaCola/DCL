void PagesDesignerOptions()
{
	const auto BeforeFailures = Failures;
	TFixture F;
	auto& S = *F.Shell;
	auto Seed = F.Session().BeginEdit("Page options fixture");
	Seed.SetProperties(F.Root(),
		std::array{ TFormProperty("Geometry",
			[&]
			{
				auto Geometry =
					std::get<Dcl::TFormGeometry>(std::get<Dcl::TControlGeometry>(Value(Node(F.Snapshot().GetDocument(), F.Root()), "Geometry")));
				Geometry.ClientSize.Width = 640;
				Geometry.ClientSize.Height = 480;
				return Dcl::TControlGeometry{ Geometry };
			}()) });
	const auto C = Seed.Insert("TPageControl", F.Root(), F.Root(), "Outer", false,
		std::array{ TFormProperty("Geometry",
			[&]
			{
				auto Geometry =
					std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(*Dcl::TPageControl::StaticClass().FindDefault("Geometry")));
				Geometry.Width = 400;
				Geometry.Height = 280;
				return Dcl::TControlGeometry{ Geometry };
			}()) });
	const auto A = Seed.Insert("TTabSheet", C, C, "A", false), B = Seed.Insert("TTabSheet", C, C, "B", false);
	const auto Nested = Seed.Insert("TPageControl", B, B, "Inner", false, std::array{ TFormProperty("Align", std::int64_t{ 5 }) });
	const auto X = Seed.Insert("TTabSheet", Nested, Nested, "X", false), Y = Seed.Insert("TTabSheet", Nested, Nested, "Y", false);
	const auto Child = Seed.Insert("TButton", Y, Y, "Child", false);
	const auto Empty = Seed.Insert("TPageControl", F.Root(), F.Root(), "Empty", false,
		std::array{ TFormProperty("Geometry",
			[&]
			{
				auto Geometry =
					std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(*Dcl::TPageControl::StaticClass().FindDefault("Geometry")));
				Geometry.Position.X = 450;
				return Dcl::TControlGeometry{ Geometry };
			}()) });
	const auto Ordinary = Seed.Insert("TPanel", F.Root(), F.Root(), "Ordinary", false,
		std::array{ TFormProperty("Geometry",
			[&]
			{
				auto Geometry = std::get<Dcl::TChildGeometry>(std::get<Dcl::TControlGeometry>(*Dcl::TPanel::StaticClass().FindDefault("Geometry")));
				Geometry.Position.X = 450;
				Geometry.Position.Y = 100;
				Geometry.Width = 100;
				Geometry.Height = 50;
				return Dcl::TControlGeometry{ Geometry };
			}()) });
	Seed.SetProperties(C, std::array{ TFormProperty("ActivePage", TDocumentReference(A)) });
	Seed.SetProperties(Nested, std::array{ TFormProperty("ActivePage", TDocumentReference(X)) });
	CHECK(F.Session().Commit(std::move(Seed)));
	Access::Settle(S);
	const auto History = F.Session().GetUndoCount();
	const auto Initial = F.Snapshot();
	F.Select(Child);
	CHECK(Access::Preview(S).GetReference<TPageControl>(C).Get()->GetActivePage().Get() == Access::Preview(S).GetReference<TTabSheet>(B).Get());
	const auto LocalVisibility = [&]
	{
		for (const auto& Id : std::array{ C, Nested })
		{
			auto* Pages = Access::Preview(S).GetReference<TPageControl>(Id).Get();
			for (std::size_t I = 0; I < Pages->GetPageCount(); ++I)
				CHECK(((GetWindowLongPtrW(Pages->GetPage(I).GetHandle(), GWL_STYLE) & WS_VISIBLE) != 0) ==
					(Pages->GetActivePage().Get() == &Pages->GetPage(I)));
		}
	};
	LocalVisibility();
	CHECK(Access::Preview(S).GetReference<TPageControl>(Nested).Get()->GetActivePage().Get() == Access::Preview(S).GetReference<TTabSheet>(Y).Get());
	CHECK(F.Session().GetUndoCount() == History && &F.Snapshot().GetDocument() == &Initial.GetDocument());
	const auto BatchesBefore = Detail::TLayoutTestAccess::ResizeBatches();
	Access::Refresh(S);
	CHECK(Access::Preview(S).GetReference<TPageControl>(Nested).Get()->GetActivePage().Get() == Access::Preview(S).GetReference<TTabSheet>(Y).Get());
	LocalVisibility();
	const auto BatchesAfter = Detail::TLayoutTestAccess::ResizeBatches();
	CHECK(BatchesAfter.BuildingAllocations == BatchesBefore.BuildingAllocations && BatchesAfter.BuildingCaptures > BatchesBefore.BuildingCaptures);
	std::printf("7L_PAGE_BUILDING captures=%llu allocations=%llu\n", BatchesAfter.BuildingCaptures - BatchesBefore.BuildingCaptures,
		BatchesAfter.BuildingAllocations - BatchesBefore.BuildingAllocations);
	F.Select(C);
	auto& Grid = F.Control<TPropertyGrid>("PropertiesGrid");
	const auto PageMenu = Access::ContextTemplate(S);
	auto& PageItems = *PageMenu.Get()->ActionBar.Get();
	CHECK(PageItems.GetItem(2).GetCaption() == L"Pages" && PageItems.GetItem(2).GetComponentCount() == 6);
	CHECK(PageItems.GetItem(2).GetItem(0).GetAction().GetIdentity() == Access::CommandAction(S, K::AddPage).GetIdentity());
	F.Select(Ordinary);
	const auto OrdinaryMenu = Access::ContextTemplate(S);
	auto& OrdinaryItems = *OrdinaryMenu.Get()->ActionBar.Get();
	CHECK(OrdinaryMenu.GetIdentity() != PageMenu.GetIdentity() && OrdinaryItems.GetComponentCount() + 1 == PageItems.GetComponentCount() &&
		OrdinaryItems.GetItem(2).GetSeparator());
	F.Select(C);
	CHECK(Access::ContextTemplate(S).GetIdentity() == PageMenu.GetIdentity());
	const auto Choose = [&](std::string_view Sheet)
	{
		CHECK(Grid.SelectRow("property:ActivePage") && Grid.BeginEdit());
		auto& Combo = dynamic_cast<Dcl::Detail::TGridPickEdit&>(*Grid.GetEditControl());
		const auto Choices = Grid.ResolveChoices("property:ActivePage");
		const std::wstring Token(Sheet.begin(), Sheet.end());
		const auto At = std::find_if(Choices.begin(), Choices.end(),
			[&](const auto& V)
			{
				return V.Token == Token;
			});
		CHECK(At != Choices.end());
		Combo.SetSelectedIndex(static_cast<std::size_t>(At - Choices.begin()));
		NativeSendMessage(Combo.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
		if (Grid.HasPendingEdit())
			NativeSendMessage(Combo.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
		Access::Settle(S);
		CHECK(!Grid.HasPendingEdit());
	};
	Choose(A);
	CHECK(F.Session().GetUndoCount() == History &&
		Access::Preview(S).GetReference<TPageControl>(C).Get()->GetActivePage().Get() == Access::Preview(S).GetReference<TTabSheet>(A).Get());
	LocalVisibility();
	const std::array<std::string_view, 2> Targets{ C, Nested };
	F.Session().Select(Targets);
	Access::Settle(S);
	CHECK(F.Row("ActivePage").Mixed && F.Choices("ActivePage").size() == 1 && F.Choices("ActivePage").front().Label == L"(auto)");
	Choose({});
	CHECK(F.Session().GetUndoCount() == History + 1 && !std::get<TDocumentReference>(Value(Node(F.Snapshot().GetDocument(), C), "ActivePage")).Id &&
		!std::get<TDocumentReference>(Value(Node(F.Snapshot().GetDocument(), Nested), "ActivePage")).Id);
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Initial.GetDocument());
	F.Click(K::Redo);
	F.Select(A);
	const auto OrderBefore = F.Snapshot();
	const auto OrderHistory = F.Session().GetUndoCount();
	CHECK(!Access::CommandAction(S, K::MovePageLeft).Get()->GetEnabled());
	F.Click(K::MovePageLeft);
	CHECK(F.Session().GetUndoCount() == OrderHistory);
	F.Click(K::MovePageRight);
	CHECK(F.Session().GetUndoCount() == OrderHistory + 1 &&
		Node(F.Snapshot().GetDocument(), C).Components == Node(OrderBefore.GetDocument(), C).Components);
	CHECK(Access::Preview(S).GetReference<TPageControl>(C).Get()->GetPage(0).GetIdentity() ==
		Access::Preview(S).GetReference<TTabSheet>(B).GetIdentity());
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == OrderBefore.GetDocument());
	F.Select(C);
	const auto PlaceHistory = F.Session().GetUndoCount();
	DesignerToolboxInput(S, "TButton");
	auto* Pages = Access::Preview(S).GetReference<TPageControl>(C).Get();
	RECT Tab{};
	CHECK(NativeSendMessage(Pages->GetHandle(), TCM_GETITEMRECT, 0, reinterpret_cast<LPARAM>(&Tab)));
	F.Pointer(C, (Tab.left + Tab.right) / 2, (Tab.top + Tab.bottom) / 2);
	Access::Settle(S);
	CHECK(F.Session().GetUndoCount() == PlaceHistory && Access::Armed(S) == "TButton");
	F.Click(K::Pointer);
	F.Select(Empty);
	DesignerToolboxInput(S, "TButton");
	F.Pointer(Empty, 5, 5);
	Access::Settle(S);
	CHECK(F.Session().GetUndoCount() == PlaceHistory && Access::Preview(S).GetReference<TPageControl>(Empty).Get()->GetPageCount() == 0);
	F.Click(K::Pointer);
	F.Select(B);
	const auto NudgeBefore = F.Snapshot();
	const auto NudgeHistory = F.Session().GetUndoCount();
	SetFocus(Access::Canvas(S).GetHandle());
	CHECK(GetFocus() == Access::Canvas(S).GetHandle());
	TDesignInput Key;
	Key.Kind = TDesignInputKind::KeyDown;
	Key.Key = VK_RIGHT;
	Key.Control = true;
	Key.Generation = Access::Canvas(S).GetViewGeneration();
	Access::Typed(S, Key);
	Access::Settle(S);
	CHECK(&F.Snapshot().GetDocument() == &NudgeBefore.GetDocument() && F.Session().GetUndoCount() == NudgeHistory && !Access::Active(S));
	F.Select(B);
	Access::UpdateModalCommands(S);
	CHECK(Access::CommandAction(S, K::AddPage).Get()->GetEnabled());
	Access::FailPreview(S);
	F.Click(K::RetryPreview);
	CHECK(!Access::HasPreview(S) && !Access::CommandAction(S, K::AddPage).Get()->GetEnabled() &&
		!Access::CommandAction(S, K::Delete).Get()->GetEnabled());
	F.Click(K::RetryPreview);
	CHECK(Access::HasPreview(S) && Access::CommandAction(S, K::AddPage).Get()->GetEnabled());
	CHECK(!F.App.GetLastException());
	if (Failures != BeforeFailures)
		throw TScenarioFailure{};
	std::printf(
		"7L_DESIGN_OPTIONS nested_reveal_refresh=1 same_config_preview_navigation=1 multi_reference_intersection=1 atomic_auto_undo=1 visual_order_noop_boundary=1 header_empty_placement_refusal=1 failed_preview_commands=1\n");
}
