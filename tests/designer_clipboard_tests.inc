void ClipboardWorkflow(TFixture& F)
{
	auto& Clip = *TTestClipboardScope::Current;
	Clip.Clear();
	F.Click(K::New);
	const auto Root = F.Root();
	auto Seed = F.Session().BeginEdit("Clipboard fixture");
	const std::array Bounds{ TFormProperty{ "Geometry", TControlGeometry{ TChildGeometry{ { 20, 20 }, 180, 100 } } } };
	const auto P = Seed.Insert("TPanel", Root, Root, "Panel", true, Bounds);
	const auto B = Seed.Insert("TButton", Root, P, "Button");
	const auto D = Seed.Insert("TComponent", Root, {}, "Data");
	const auto Owned = Seed.Insert("TComponent", P, {}, "OwnedData");
	CHECK(F.Session().Commit(std::move(Seed)));
	Access::Settle(*F.Shell);
	const auto Select = [&](std::initializer_list<std::string_view> Ids)
	{
		F.Session().Select(std::span(Ids.begin(), Ids.size()));
		Access::Settle(*F.Shell);
	};
	const auto Action = [&](const char* Name) -> TAction&
	{
		return RequireComponent<TAction>(RequireComponent<TActionList>(*F.Shell, "Commands"), Name);
	};
	Select({ Root });
	CHECK(!Action("Copy").GetEnabled() && !Action("Cut").GetEnabled() && !Action("Paste").GetEnabled());
	Select({ P, D });
	const auto Original = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	const auto Open = Clip.Opens;
	CHECK(Action("Copy").GetEnabled() && Action("Cut").GetEnabled());
	F.Click(K::Copy);
	CHECK(Clip.Opens == Open + 1 && !Clip.Opened && Clip.Present && Clip.Owner == F.Shell->GetHandle());
	CHECK(F.Snapshot().GetDocument() == Original.GetDocument() && F.Session().GetUndoCount() == History && F.Session().GetSelection().size() == 2);
	const auto Fragment = ReadFragment(Clip.Bytes(), Catalog());
	CHECK(Fragment.Nodes.size() == 4 && Fragment.SelectionRoots == std::vector<std::string>({ P, D }));
	CHECK(Action("Paste").GetEnabled());
	const auto NotifySerial = Access::CommandSerial(*F.Shell);
	const auto NotifyOpens = Clip.Opens;
	const auto NotifyDocument = F.Snapshot();
	NativeSendMessage(F.Shell->GetHandle(), WM_CLIPBOARDUPDATE, 0, 0);
	CHECK(Access::CommandSerial(*F.Shell) == NotifySerial && Clip.Opens == NotifyOpens && F.Snapshot().GetDocument() == NotifyDocument.GetDocument());
	Select({ Root });
	F.Click(K::Paste);
	CHECK(F.Session().GetUndoCount() == History + 1 && F.Session().GetSelection().size() == 2 &&
		F.Snapshot().GetDocument().GetData().Nodes.size() == 9);
	const auto Pasted = F.Snapshot();
	const auto PastedIds = std::vector<std::string>(F.Session().GetSelection().begin(), F.Session().GetSelection().end());
	CHECK(Node(Pasted.GetDocument(), PastedIds[0]).Name == "Panel2" && Node(Pasted.GetDocument(), PastedIds[1]).Name == "Data2");
	const auto& PastedOwner = Node(Pasted.GetDocument(), PastedIds[0]);
	CHECK(PastedOwner.Components.size() == 1);
	const auto MappedOwned = PastedOwner.Components.front();
	CHECK(MappedOwned != Owned && Node(Pasted.GetDocument(), MappedOwned).Name == "OwnedData1" && !Node(Pasted.GetDocument(), MappedOwned).HasParent);
	CHECK(F.Control<TListView>("ComponentTray").GetItems().GetCount() == 4 && F.Control<TListView>("ComponentTray").FindItem(MappedOwned));
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Original.GetDocument());
	F.Click(K::Redo);
	CHECK(F.Snapshot().GetDocument() == Pasted.GetDocument() && F.Session().GetSelection()[0] == PastedIds[0]);
	for (auto Fault : { TTestClipboardScope::TFail::Open, TTestClipboardScope::TFail::Empty, TTestClipboardScope::TFail::Set,
			 TTestClipboardScope::TFail::Allocate, TTestClipboardScope::TFail::Lock })
	{
		Select({ P, D });
		Clip.Put("previous");
		const auto Before = F.Snapshot();
		const auto H = F.Session().GetUndoCount();
		Clip.Fail = Fault;
		F.Click(K::Cut);
		Clip.Check();
		CHECK(F.Snapshot().GetDocument() == Before.GetDocument() && F.Session().GetUndoCount() == H && !Clip.Opened);
		CHECK(!F.App.GetLastException());
		CHECK(Access::OperationError(*F.Shell));
		try
		{
			std::rethrow_exception(Access::OperationError(*F.Shell));
		}
		catch (const Detail::TClipboardError& E)
		{
			CHECK(E.code().category() == std::system_category() && !E.GetOperation().empty());
			CHECK(F.Status().find(L"system error " + std::to_wstring(E.code().value())) != std::wstring::npos);
		}
		CHECK(Clip.Present == (Fault != TTestClipboardScope::TFail::Set));
		if (Fault == TTestClipboardScope::TFail::Set)
			CHECK(F.Status().find(L"Clipboard emptied but not published: SetClipboardData") != std::wstring::npos);
		else if (Fault != TTestClipboardScope::TFail::Empty)
			CHECK(F.Status().find(L"Clipboard unchanged:") != std::wstring::npos);
		if (Clip.Present)
			CHECK(Clip.Bytes() == "previous");
	}
	Clip.Put("{");
	Select({ Root });
	const auto Malformed = F.Snapshot();
	const auto MH = F.Session().GetUndoCount();
	F.Click(K::Paste);
	CHECK(F.Snapshot().GetDocument() == Malformed.GetDocument() && F.Session().GetUndoCount() == MH && !Clip.Opened);
	Select({ P, D });
	F.Click(K::Copy);
	Select({ Root });
	const auto GetHistory = F.Session().GetUndoCount();
	const auto Freed = Clip.ApplicationFrees;
	Clip.Fail = TTestClipboardScope::TFail::Get;
	const auto GetBefore = F.Snapshot();
	F.Click(K::Paste);
	CHECK(F.Snapshot().GetDocument() == GetBefore.GetDocument() && F.Session().GetUndoCount() == GetHistory && !F.App.GetLastException() &&
		!Clip.Opened && Clip.ApplicationFrees == Freed);
	Clip.DuringGet = [&]
	{
		auto External = F.Session().BeginEdit("Native read reentrancy");
		External.Rename(B, "ReadChanged");
		CHECK(F.Session().Commit(std::move(External)));
	};
	F.Click(K::Paste);
	Clip.DuringGet = {};
	Clip.Check();
	CHECK(F.Session().GetUndoCount() == GetHistory + 1 && F.Snapshot().GetDocument().GetData().Nodes.size() == 9 && !Clip.Opened &&
		Clip.ApplicationFrees == Freed);
	CHECK(F.Status().find(L"Paste refused: the editing context changed") != std::wstring::npos);
	const auto AfterRead = F.Snapshot();
	Select({ P });
	F.Type("Geometry.width", L"invalid");
	const auto DraftOpens = Clip.Opens;
	F.Click(K::Copy);
	CHECK(Clip.Opens == DraftOpens && F.Control<TPropertyGrid>("PropertiesGrid").HasPendingEdit());
	F.Cancel();
	unsigned Reentered = 0;
	Clip.DuringSet = [&]
	{
		++Reentered;
		F.Click(K::New);
		CHECK(F.Snapshot().GetDocument() == AfterRead.GetDocument());
	};
	F.Click(K::Copy);
	Clip.DuringSet = {};
	Clip.Check();
	CHECK(Reentered == 1 && F.Snapshot().GetDocument() == AfterRead.GetDocument());
	Clip.DuringSet = [&]
	{
		Select({ Root });
	};
	const auto Stale = F.Snapshot();
	const auto SH = F.Session().GetUndoCount();
	F.Click(K::Cut);
	Clip.DuringSet = {};
	Clip.Check();
	CHECK(F.Snapshot().GetDocument() == Stale.GetDocument() && F.Session().GetUndoCount() == SH && Clip.Present &&
		F.Status().find(L"copied but not cut") != std::wstring::npos);
	Select({ P, D });
	F.Click(K::Cut);
	CHECK(F.Session().GetUndoCount() == SH + 1 && F.Snapshot().GetDocument().GetData().Nodes.size() == 5 && Clip.Present);
	F.Click(K::Undo);
	CHECK(F.Snapshot().GetDocument() == Stale.GetDocument());
	// Real menu selection executes the shared action after native tracking has returned.
	Select({ B });
	TDesignerContextInput Menu(*F.Shell);
	Menu.Choose = L"&Copy";
	Menu.Inspect = [&](TActionClients& Items)
	{
		CHECK(!Clip.Opened);
		CHECK(Items.GetItem(7).CanExecute());
	};
	auto& Window = *Access::Preview(*F.Shell).GetReference<TWinControl>(B).Get();
	POINT Point{ 5, 5 };
	CHECK(ClientToScreen(Window.GetHandle(), &Point));
	const auto BeforeMenu = F.Snapshot();
	NativeSendMessage(Window.GetHandle(), WM_CONTEXTMENU, reinterpret_cast<WPARAM>(Window.GetHandle()), MAKELPARAM(Point.x, Point.y));
	Menu.Check();
	Clip.Check();
	CHECK(Menu.Opened == 1 && Menu.Destroyed == 1 && !Menu.PopupWindow && !Clip.Opened && F.Snapshot().GetDocument() == BeforeMenu.GetDocument());
	// A surviving ordinary reference can reject deletion after a successful publication.
	TEditingSession Dependency(GraphFixture::Graph(), GraphFixture::Classes());
	const std::array DependencySelection{ GraphFixture::PanelId };
	Dependency.Select(DependencySelection);
	const auto DependencyFragment = CopyComponents(Dependency);
	const auto DependencyBytes = WriteFragment(DependencyFragment, GraphFixture::Classes());
	const auto DependencyBefore = Dependency.GetSnapshot();
	const auto DependencyHistory = Dependency.GetUndoCount();
	Detail::ClipboardPublish(F.Shell->GetHandle(), 0xC123, DependencyBytes);
	CHECK(Clip.Present && !Clip.Opened);
	std::vector<std::string_view> Deletion;
	for (const auto& N : DependencyFragment.Nodes)
		Deletion.push_back(N.Id);
	auto RefusedCut = Dependency.BeginEdit("Cut with surviving reference");
	RefusedCut.Delete(Deletion);
	CHECK(Throws<TFormError>(
		[&]
		{
			Dependency.Commit(std::move(RefusedCut));
		}));
	CHECK(Clip.Bytes() == DependencyBytes && Dependency.GetSnapshot().GetDocument() == DependencyBefore.GetDocument() &&
		Dependency.GetUndoCount() == DependencyHistory);
	Clip.Clear();
	Select({ Root });
	const auto MarkerSnapshot = F.Snapshot();
	const auto MarkerHistory = F.Session().GetUndoCount();
	const auto MarkerSelection = std::vector<std::string>(F.Session().GetSelection().begin(), F.Session().GetSelection().end());
	F.Session().PrepareSavedMarker(MarkerSnapshot).Publish();
	CHECK(!F.Session().IsContentModified());
	CHECK(&F.Snapshot().GetDocument() == &MarkerSnapshot.GetDocument() && F.Session().GetUndoCount() == MarkerHistory);
	CHECK(std::vector<std::string>(F.Session().GetSelection().begin(), F.Session().GetSelection().end()) == MarkerSelection);
}
