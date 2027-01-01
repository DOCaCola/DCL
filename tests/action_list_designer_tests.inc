void ActionWorkflow()
{
	const auto Token = [](std::string_view Id)
	{
		return std::wstring(Id.begin(), Id.end());
	};
	TFixture F;
	auto& S = *F.Shell;
	auto& Grid = F.Control<TPropertyGrid>("PropertiesGrid");
	auto& Clip = *TTestClipboardScope::Current;
	Clip.Clear();
	auto Seed = F.Session().BeginEdit("Action fixture");
	const auto L = Seed.Insert("TActionList", F.Root(), {}, "Actions", false);
	const auto A = Seed.Insert("TAction", L, {}, "First", false,
		std::array{ TFormProperty{ "Caption", std::string("Run") }, TFormProperty{ "Shortcut", std::string("Ctrl+A") } });
	const auto B = Seed.Insert("TAction", L, {}, "Second", false,
		std::array{ TFormProperty{ "Caption", std::string("Run") }, TFormProperty{ "Shortcut", std::string("Ctrl+B") } });
	const auto Owner = Seed.Insert("TComponent", F.Root(), {}, "Data", false);
	const auto Other = Seed.Insert("TActionList", Owner, {}, "Actions", false);
	Seed.SetEventSymbol(A, "OnExecute", "RunAction");
	Seed.SetEventSymbol(A, "OnUpdate", "UpdateAction");
	CHECK(F.Session().Commit(std::move(Seed)));
	Access::Settle(S);
	const auto Action = [&](const char* Name) -> TAction&
	{
		return RequireComponent<TAction>(RequireComponent<TActionList>(S, "Commands"), Name);
	};
	auto& Tray = F.Control<TListView>("ComponentTray");
	auto& Toolbox = F.Control<TListView>("Toolbox");
	CHECK(Toolbox.FindItem("TActionList") && !Toolbox.FindItem("TAction") && Tray.FindItem(L) && Tray.FindItem(Other) && !Tray.FindItem(A) &&
		!Tray.FindItem(B));
	F.Select(Other);
	CHECK(Tray.FindItem(L)->Text == L"Actions" && Tray.FindItem(Other)->Text == L"Actions");
	CHECK(Tray.FindItem(L)->ToolTip == L"Form1/Actions" && Tray.FindItem(Other)->ToolTip == L"Form1/Data/Actions");
	CHECK(Access::BrowserNode(S, A).Get()->GetParentNode().GetIdentity() == Access::BrowserNode(S, L).GetIdentity());
	F.Select(L);
	CHECK(Action("AddAction").GetEnabled() && !Action("MoveUp").GetEnabled());
	const auto H = F.Session().GetUndoCount();
	F.Click(K::AddAction);
	const auto Added = Access::Selected(S);
	CHECK(Node(F.Snapshot().GetDocument(), Added).Class == "TAction" && F.Session().GetUndoCount() == H + 1 &&
		Node(F.Snapshot().GetDocument(), L).Components == std::vector<std::string>({ A, B, Added }));
	const auto BeforeOrder = F.Snapshot();
	const auto Visual = BeforeOrder.GetDocument().GetData().ZOrder;
	CHECK(Action("MoveUp").GetEnabled() && !Action("MoveDown").GetEnabled());
	F.Click(K::MoveUp);
	CHECK(Node(F.Snapshot().GetDocument(), L).Components == std::vector<std::string>({ A, Added, B }) &&
		F.Snapshot().GetDocument().GetData().ZOrder == Visual && Access::Selected(S) == Added);
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == BeforeOrder.GetDocument());
	F.Click(K::Redo);
	F.Click(K::MoveDown);
	CHECK(Node(F.Snapshot().GetDocument(), L).Components == std::vector<std::string>({ A, B, Added }));
	F.Select(A);
	CHECK(F.Row("Caption").Value == L"Run" && F.Row("Shortcut").Value == L"Ctrl+A");
	Access::InspectorPage(S, true);
	CHECK(F.Row("OnExecute").Value == L"RunAction" && F.Row("OnUpdate").Value == L"UpdateAction");
	Access::InspectorPage(S, false);
	const auto PendingBefore = F.Snapshot();
	const auto PH = F.Session().GetUndoCount();
	F.Type("Shortcut", L"Ctrl+B");
	F.Commit();
	CHECK(Grid.HasPendingEdit() && &F.Snapshot().GetDocument() == &PendingBefore.GetDocument());
	F.Click(K::AddAction);
	F.Click(K::MoveDown);
	CHECK(Grid.HasPendingEdit() && F.Session().GetUndoCount() == PH && &F.Snapshot().GetDocument() == &PendingBefore.GetDocument());
	F.Cancel();
	auto& Projection = F.Control<TComboBox>("BrowserProjection");
	NativeSendMessage(Projection.GetHandle(), CB_SETCURSEL, 1, 0);
	NativeSendMessage(
		S.GetHandle(), WM_COMMAND, MAKEWPARAM(Projection.GetControlId(), CBN_SELCHANGE), reinterpret_cast<LPARAM>(Projection.GetHandle()));
	CHECK(Access::BrowserNode(S, A).Get()->GetParentNode().GetIdentity() == Access::BrowserNode(S, L).GetIdentity());
	const auto Reference = [&](std::string_view Target)
	{
		F.Select(F.Root());
		CHECK(Grid.SelectRow("property:ActionList") && Grid.BeginEdit());
		auto& Combo = dynamic_cast<Dcl::Detail::TGridPickEdit&>(*Grid.GetEditControl());
		const auto Choices = Grid.ResolveChoices("property:ActionList");
		const auto Wanted = Token(Target);
		const auto At = std::find_if(Choices.begin(), Choices.end(),
			[&](const auto& C)
			{
				return C.Token == Wanted;
			});
		CHECK(At != Choices.end());
		Combo.SetSelectedIndex(static_cast<std::size_t>(At - Choices.begin()));
		NativeSendMessage(Combo.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
		CHECK(!Grid.HasPendingEdit() && Grid.GetError().empty());
		Access::Settle(S);
	};
	F.Select(F.Root());
	CHECK(!F.Row("ActionList").ReadOnly && F.Row("ActionList").Editor == TPropertyEditorKind::Reference && F.Choices("ActionList").size() == 3);
	CHECK(F.Choices("ActionList")[1].Token == Token(L) && F.Choices("ActionList")[2].Token == Token(Other) &&
		F.Choices("ActionList")[1].Label == L"Form1/Actions : Action List" &&
		F.Choices("ActionList")[2].Label == L"Form1/Data/Actions : Action List");
	F.Session().PrepareSavedMarker(F.Snapshot()).Publish();
	const auto Saved = Detail::TEditingAccess::Get(F.Session()).Saved->Document;
	const auto Noop = F.Snapshot();
	const auto NH = F.Session().GetUndoCount();
	const auto Selection = Detail::TEditingAccess::Get(F.Session()).Selection;
	Reference({});
	CHECK(&F.Snapshot().GetDocument() == &Noop.GetDocument() && F.Session().GetUndoCount() == NH && !F.Session().IsContentModified() &&
		Detail::TEditingAccess::Get(F.Session()).Saved->Document == Saved && Detail::TEditingAccess::Get(F.Session()).Selection == Selection);
	Reference(L);
	CHECK(std::get<TDocumentReference>(Value(Node(F.Snapshot().GetDocument(), F.Root()), "ActionList")).Id == L &&
		F.Session().GetUndoCount() == NH + 1 && F.Session().IsContentModified());
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Noop.GetDocument() && !F.Session().IsContentModified());
	F.Click(K::Redo);
	CHECK(F.Row("ActionList").ChoiceToken == Token(L));
	CHECK(Grid.SelectRow("property:ActionList") && Grid.BeginEdit());
	auto Rename = F.Session().BeginEdit("Candidate rename");
	Rename.Rename(Other, "RenamedActions");
	CHECK(F.Session().Commit(std::move(Rename)));
	Access::Settle(S);
	CHECK(!Grid.HasPendingEdit());
	CHECK(Grid.BeginEdit());
	auto EraseCandidate = F.Session().BeginEdit("Candidate removal");
	EraseCandidate.Delete(std::array<std::string_view, 1>{ Other });
	CHECK(F.Session().Commit(std::move(EraseCandidate)));
	Access::Settle(S);
	CHECK(!Grid.HasPendingEdit() && F.Choices("ActionList").size() == 2);
	F.Select(L);
	const auto Refused = F.Snapshot();
	const auto RH = F.Session().GetUndoCount();
	const auto RS = Detail::TEditingAccess::Get(F.Session()).Saved->Document;
	const auto OrderedSelection = Detail::TEditingAccess::Get(F.Session()).Selection;
	F.Click(K::Delete);
	CHECK(&F.Snapshot().GetDocument() == &Refused.GetDocument() && F.Session().GetUndoCount() == RH &&
		Detail::TEditingAccess::Get(F.Session()).Saved->Document == RS && Detail::TEditingAccess::Get(F.Session()).Selection == OrderedSelection);
	F.Click(K::Cut);
	CHECK(Clip.Present && F.Status().find(L"copied but not cut") != std::wstring::npos && &F.Snapshot().GetDocument() == &Refused.GetDocument() &&
		F.Session().GetUndoCount() == RH);
	const auto Whole = ReadFragment(Clip.Bytes(), Catalog());
	CHECK(Whole.Nodes.size() == 4 && Whole.OwnershipRoots == std::vector<std::string>{ L } &&
		Whole.Nodes[0].Components == std::vector<std::string>({ A, B, Added }));
	F.Select(F.Root());
	F.Click(K::Paste);
	const auto CopiedList = Access::Selected(S);
	CHECK(CopiedList != L && Node(F.Snapshot().GetDocument(), CopiedList).Components.size() == 3 &&
		std::get<TDocumentReference>(Value(Node(F.Snapshot().GetDocument(), F.Root()), "ActionList")).Id == L);
	F.Select(A);
	F.Click(K::Copy);
	const auto Single = ReadFragment(Clip.Bytes(), Catalog());
	CHECK(Single.Nodes.size() == 1 && Single.OwnershipRoots == std::vector<std::string>{ A } && Single.Nodes[0].Events.size() == 2);
	F.Select(L);
	const auto Duplicate = F.Snapshot();
	const auto DH = F.Session().GetUndoCount();
	F.Click(K::Paste);
	CHECK(&F.Snapshot().GetDocument() == &Duplicate.GetDocument() && F.Session().GetUndoCount() == DH);
	F.Select(F.Root());
	F.Click(K::Paste);
	CHECK(&F.Snapshot().GetDocument() == &Duplicate.GetDocument());
	F.Session().Select(std::array<std::string_view, 2>{ A, Owner });
	Access::Settle(S);
	F.Click(K::Copy);
	const auto Mixed = ReadFragment(Clip.Bytes(), Catalog());
	CHECK(Mixed.OwnershipRoots.size() == 2);
	F.Select(CopiedList);
	const auto MixedBefore = F.Snapshot();
	const auto MixedHistory = F.Session().GetUndoCount();
	F.Click(K::Paste);
	CHECK(&F.Snapshot().GetDocument() == &MixedBefore.GetDocument() && F.Session().GetUndoCount() == MixedHistory);
	F.Select(A);
	F.Click(K::Copy);
	auto Destination = F.Session().BeginEdit("New action destination");
	const auto Empty = Destination.Insert("TActionList", F.Root(), {}, "EmptyActions");
	CHECK(F.Session().Commit(std::move(Destination)));
	F.Select(Empty);
	F.Click(K::Paste);
	const auto Pasted = Access::Selected(S);
	CHECK(Pasted != A && Node(F.Snapshot().GetDocument(), Empty).Components == std::vector<std::string>{ Pasted } &&
		Node(F.Snapshot().GetDocument(), Pasted).Events == Node(F.Snapshot().GetDocument(), A).Events);
	Reference({});
	F.Select(L);
	F.Click(K::Delete);
	const auto Final = F.Snapshot();
	CHECK(std::none_of(Final.GetDocument().GetData().Nodes.begin(), Final.GetDocument().GetData().Nodes.end(),
		[&](const auto& N)
		{
			return N.Id == L;
		}));
	F.Click(K::Undo);
	CHECK(Node(F.Snapshot().GetDocument(), L).Components.size() == 3);
	Clip.Clear();
	CHECK(!F.App.GetLastException());
}
