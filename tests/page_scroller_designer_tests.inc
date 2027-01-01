#define PAGER_DESIGN_CHECK(E)                                                                                                                        \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool Ok = static_cast<bool>(E);                                                                                                        \
		CHECK(Ok);                                                                                                                                   \
		if (!Ok)                                                                                                                                     \
		{                                                                                                                                            \
			std::fprintf(stderr, "PAGE_SCROLLER_DESIGN_OPERAND line=%d expression=%s\n", __LINE__, #E);                                              \
			throw TScenarioFailure{};                                                                                                                \
		}                                                                                                                                            \
	}                                                                                                                                                \
	while (false)

void PageScrollerDesigner()
{
	TFixture F;
	auto& S = *F.Shell;
	const auto ControlOf = [&](std::string_view Id) -> std::optional<std::string>
	{
		for (const auto& P : Node(F.Snapshot().GetDocument(), Id).Properties)
			if (P.Name == "Control")
				return std::get<TDocumentReference>(P.Value).Id;
		return std::nullopt;
	};
	const auto ParentOf = [&](std::string_view Id)
	{
		return Node(F.Snapshot().GetDocument(), Id).Parent.Id;
	};
	F.Select(F.Root());
	DesignerToolboxInput(S, "TPageScroller");
	F.Pointer(F.Root(), 20, 20);
	Access::Settle(S);
	const auto Pager = Access::Selected(S);
	PAGER_DESIGN_CHECK(Node(F.Snapshot().GetDocument(), Pager).Class == "TPageScroller" && !ControlOf(Pager));
	F.Select(Pager);
	PAGER_DESIGN_CHECK(!F.Row("Control").ReadOnly && !F.Row("ButtonSize").ReadOnly && !F.Row("Margin").ReadOnly && !F.Row("OnScroll").ReadOnly);
	const auto Place = [&](int X, int Y)
	{
		F.Select(Pager);
		DesignerToolboxInput(S, "TButton");
		F.Pointer(Pager, X, Y);
		Access::Settle(S);
		const auto Id = Access::Selected(S);
		PAGER_DESIGN_CHECK(ParentOf(Id) == Pager);
		return Id;
	};
	const auto Move = [&](std::string_view Id, std::string_view Destination)
	{
		F.Select(Id);
		const auto Plan = Access::ParentPlan(S);
		auto Candidate = Access::ParentCandidate(S, *Plan, Destination);
		PAGER_DESIGN_CHECK(F.Session().Commit(std::move(Candidate)));
		Access::Settle(S);
		PAGER_DESIGN_CHECK(ParentOf(Id) == Destination);
	};
	const auto Empty = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	const auto First = Place(4, 4);
	PAGER_DESIGN_CHECK(ControlOf(Pager) == First && F.Session().GetUndoCount() == History + 1);
	const auto Adopted = F.Snapshot();
	auto Second = Place(100, 4);
	PAGER_DESIGN_CHECK(ControlOf(Pager) == First && F.Session().GetUndoCount() == History + 2);
	F.Click(K::Undo);
	PAGER_DESIGN_CHECK(F.Snapshot().GetDocument() == Adopted.GetDocument());
	F.Click(K::Undo);
	PAGER_DESIGN_CHECK(F.Snapshot().GetDocument() == Empty.GetDocument());
	F.Click(K::Redo);
	F.Click(K::Redo);
	PAGER_DESIGN_CHECK(ControlOf(Pager) == First && ParentOf(Second) == Pager);
	const auto Preview = [&]
	{
		return Access::Preview(S).GetReference<TPageScroller>(Pager).Get();
	};
	PAGER_DESIGN_CHECK(Preview()->GetControl().Get() == Access::Preview(S).GetReference<TButton>(First).Get());
	{
		auto Edit = F.Session().BeginEdit("Align the adopted child");
		Edit.SetProperties(First, std::array{ TFormProperty("Align", std::int64_t{ 1 }) });
		PAGER_DESIGN_CHECK(Throws<TFormError>(
			[&]
			{
				(void)Edit.Validate();
			}));
	}
	{
		F.Select(First);
		const auto Before = F.Snapshot();
		const auto Count = F.Session().GetUndoCount();
		auto& G = F.Grid("Align");
		PAGER_DESIGN_CHECK(G.SelectRow(F.RowKey("Align")) && G.BeginEdit());
		const auto Choices = G.ResolveChoices(F.RowKey("Align"));
		const auto At = std::find_if(Choices.begin(), Choices.end(),
			[](const auto& C)
			{
				return C.Token == L"1";
			});
		PAGER_DESIGN_CHECK(At != Choices.end());
		auto* Editor = dynamic_cast<Dcl::Detail::TGridPickEdit*>(G.GetEditControl());
		PAGER_DESIGN_CHECK(Editor);
		Editor->SetSelectedIndex(static_cast<std::size_t>(At - Choices.begin()));
		NativeSendMessage(Editor->GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
		Access::Settle(S);
		PAGER_DESIGN_CHECK(G.HasPendingEdit() && G.GetError().find(L"Align None") != std::wstring_view::npos);
		PAGER_DESIGN_CHECK(&F.Snapshot().GetDocument() == &Before.GetDocument() && F.Session().GetUndoCount() == Count);
		F.Cancel();
	}
	{
		F.Select(Pager);
		std::set<std::wstring> Tokens;
		for (const auto& C : F.Choices("Control"))
			Tokens.insert(C.Token);
		PAGER_DESIGN_CHECK(
			(Tokens == std::set<std::wstring>{ L"", std::wstring(First.begin(), First.end()), std::wstring(Second.begin(), Second.end()) }));
	}
	{
		auto Edit = F.Session().BeginEdit("Adopt a foreign component");
		Edit.SetProperties(Pager, std::array{ TFormProperty("Control", TDocumentReference(F.Root())) });
		PAGER_DESIGN_CHECK(Throws<TFormError>(
			[&]
			{
				(void)Edit.Validate();
			}));
	}
	const auto Undo = F.Session().GetUndoCount();
	F.Select(First);
	F.Click(K::Delete);
	Access::Settle(S);
	PAGER_DESIGN_CHECK(!ControlOf(Pager) && ParentOf(Second) == Pager && F.Session().GetUndoCount() == Undo + 1 && !Preview()->GetControl());
	const auto Cleared = F.Snapshot();
	const auto Path = Directory / L"page-scroller-designer.dclForm";
	F.Path(Path);
	F.Click(K::SaveAs);
	F.Click(K::New);
	Open(F, Path);
	Second = ReopenedId(Cleared.GetDocument(), F.Snapshot().GetDocument(), Second);
	PAGER_DESIGN_CHECK(SameFile(F.Snapshot().GetDocument(), Cleared.GetDocument(), Access::Catalog(S).GetFormCatalog()) && !ControlOf(Pager) &&
		ParentOf(Second) == Pager);
	Move(Second, F.Root());
	PAGER_DESIGN_CHECK(!ControlOf(Pager));
	const auto Outside = F.Snapshot();
	const auto MoveHistory = F.Session().GetUndoCount();
	Move(Second, Pager);
	PAGER_DESIGN_CHECK(ControlOf(Pager) == Second && F.Session().GetUndoCount() == MoveHistory + 1);
	const auto MovedIn = F.Snapshot();
	F.Click(K::Undo);
	PAGER_DESIGN_CHECK(F.Snapshot().GetDocument() == Outside.GetDocument());
	F.Click(K::Redo);
	PAGER_DESIGN_CHECK(F.Snapshot().GetDocument() == MovedIn.GetDocument());
	Move(Second, F.Root());
	PAGER_DESIGN_CHECK(!ControlOf(Pager) && F.Session().GetUndoCount() == MoveHistory + 2);
	F.Click(K::Undo);
	PAGER_DESIGN_CHECK(F.Snapshot().GetDocument() == MovedIn.GetDocument());
	F.Select(Second);
	F.Click(K::Copy);
	F.Click(K::Delete);
	Access::Settle(S);
	PAGER_DESIGN_CHECK(!ControlOf(Pager));
	const auto PasteBefore = F.Snapshot();
	const auto PasteHistory = F.Session().GetUndoCount();
	F.Select(Pager);
	F.Click(K::Paste);
	Access::Settle(S);
	const auto Pasted = Access::Selected(S);
	PAGER_DESIGN_CHECK(Pasted != Second && ParentOf(Pasted) == Pager && ControlOf(Pager) == Pasted && F.Session().GetUndoCount() == PasteHistory + 1);
	F.Click(K::Undo);
	PAGER_DESIGN_CHECK(F.Snapshot().GetDocument() == PasteBefore.GetDocument());
	F.Click(K::Redo);
	F.Select(Pager);
	F.Click(K::Copy);
	F.Select(F.Root());
	F.Click(K::Paste);
	Access::Settle(S);
	const auto Copy = Access::Selected(S);
	const auto CopyTarget = ControlOf(Copy);
	PAGER_DESIGN_CHECK(Copy != Pager && Node(F.Snapshot().GetDocument(), Copy).Class == "TPageScroller" && CopyTarget && *CopyTarget != Pasted &&
		ParentOf(*CopyTarget) == Copy);
	F.Select(Copy);
	auto Fragment = CopyComponents(F.Session());
	const auto Drop = [&](std::vector<std::string>& Ids)
	{
		Ids.erase(std::remove(Ids.begin(), Ids.end(), *CopyTarget), Ids.end());
	};
	Fragment.Nodes.erase(std::remove_if(Fragment.Nodes.begin(), Fragment.Nodes.end(),
							 [&](const auto& N)
							 {
								 return N.Id == *CopyTarget;
							 }),
		Fragment.Nodes.end());
	for (auto& N : Fragment.Nodes)
		Drop(N.Components);
	for (auto& O : Fragment.ZOrder)
		Drop(O.Children);
	Fragment.ZOrder.erase(std::remove_if(Fragment.ZOrder.begin(), Fragment.ZOrder.end(),
							  [](const auto& O)
							  {
								  return O.Children.empty();
							  }),
		Fragment.ZOrder.end());
	Drop(Fragment.OwnershipRoots);
	Drop(Fragment.SelectionRoots);
	Drop(Fragment.VisualRoots);
	const auto Refusal = F.Snapshot();
	const auto RefusalHistory = F.Session().GetUndoCount();
	PAGER_DESIGN_CHECK(Throws<TFormError>(
		[&]
		{
			PasteComponents(F.Session(), Fragment, F.Root(), 600, 400);
		}));
	PAGER_DESIGN_CHECK(F.Snapshot().GetDocument() == Refusal.GetDocument() && F.Session().GetUndoCount() == RefusalHistory);
	const auto Saved = F.Snapshot();
	F.Path(Path);
	F.Click(K::SaveAs);
	PAGER_DESIGN_CHECK(SameFile(ReadFormFile(Path, Access::Catalog(S).GetFormCatalog()), Saved.GetDocument(), Access::Catalog(S).GetFormCatalog()));
	F.Click(K::New);
	Open(F, Path);
	PAGER_DESIGN_CHECK(SameFile(F.Snapshot().GetDocument(), Saved.GetDocument(), Access::Catalog(S).GetFormCatalog()));
	CustomClean(F);
	std::puts(
		"PAGE_SCROLLER_DESIGNER toolbox=real inspector=real adoption=place,move,paste one_step=1 second_child=unadopted align=refused,inspector choices=direct_children delete=cleared move_out=cleared load_adoption=0 fragment=remapped,refused save_reopen=exact");
}

#undef PAGER_DESIGN_CHECK
