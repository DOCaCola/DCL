class TMenuDestructionReceipt final : public TComponent
{
public:
	TMenuDestructionReceipt(TConstructionKey Key, unsigned& Count)
		: TComponent(Key)
		, Count_(Count)
	{
	}

private:
	~TMenuDestructionReceipt() noexcept override
	{
		++Count_;
	}

	unsigned& Count_;
};

HTREEITEM MenuNativeNode(TTreeView& Tree, TComponentRef<TTreeNode> Node)
{
	const auto Find = [&](auto&& Visit, HTREEITEM Item) -> HTREEITEM
	{
		for (; Item;
			Item = reinterpret_cast<HTREEITEM>(NativeSendMessage(Tree.GetHandle(), TVM_GETNEXTITEM, TVGN_NEXT, reinterpret_cast<LPARAM>(Item))))
		{
			TVITEMW Data{};
			Data.mask = TVIF_PARAM;
			Data.hItem = Item;
			CHECK(NativeSendMessage(Tree.GetHandle(), TVM_GETITEMW, 0, reinterpret_cast<LPARAM>(&Data)));
			if (static_cast<TComponentId>(Data.lParam) == Node.GetIdentity())
				return Item;
			const auto Child =
				reinterpret_cast<HTREEITEM>(NativeSendMessage(Tree.GetHandle(), TVM_GETNEXTITEM, TVGN_CHILD, reinterpret_cast<LPARAM>(Item)));
			if (auto Result = Visit(Visit, Child))
				return Result;
		}
		return nullptr;
	};
	return Find(Find, reinterpret_cast<HTREEITEM>(NativeSendMessage(Tree.GetHandle(), TVM_GETNEXTITEM, TVGN_ROOT, 0)));
}

void MenuTool(TMenuEditor& Editor, std::string_view Name)
{
	auto& Bar = Access::MenuToolbar(Editor);
	auto& Item = RequireComponent<TToolBarButton>(Bar, Name);
	const auto Rectangle = Dcl::Detail::PixelBoundsToRect(
		Bar.GetItemRect(
			   [&]
			   {
				   for (std::size_t I = 0; I < Bar.GetItemCount(); ++I)
					   if (&Bar.GetItem(I) == &Item)
						   return I;
				   throw std::logic_error("Missing menu tool.");
			   }())
			.value());
	const auto Point = MAKELPARAM((Rectangle.left + Rectangle.right) / 2, (Rectangle.top + Rectangle.bottom) / 2);
	NativeSendMessage(Bar.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, Point);
	NativeSendMessage(Bar.GetHandle(), WM_LBUTTONUP, 0, Point);
}

void MenuEditorWorkflow()
{
	TFixture F;
	auto& S = *F.Shell;
	auto Seed = F.Session().BeginEdit("Editor fixture");
	const auto Main = Seed.Insert("TMainMenu", F.Root(), {}, "MainMenu");
	const auto First = Seed.Insert("TMenuItem", Main, {}, "First", false, std::array{ TFormProperty("Caption", std::string("First")) });
	const auto Sub = Seed.Insert("TMenuItem", Main, {}, "Submenu", false, std::array{ TFormProperty("Kind", std::int64_t{ 2 }) });
	const auto Child = Seed.Insert("TMenuItem", Sub, {}, "Child");
	const auto Other = Seed.Insert("TMainMenu", F.Root(), {}, "OtherMenu");
	Seed.SetResultSelection(std::array<std::string_view, 1>{ Main });
	CHECK(F.Session().Commit(std::move(Seed)));
	Access::Settle(S);
	const auto Before = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	F.Click(K::MenuEditor);
	auto Editor = Access::MenuEditor(S, Main);
	if (!Editor)
		std::fprintf(stderr, "MENU_EDITOR_OPEN_FAILURE status=[%ls] count=%zu selection=%s\n", F.Status().c_str(), Access::MenuEditorCount(S),
			Access::Selected(S).c_str());
	CHECK(Editor && Access::MenuEditorCount(S) == 1);
	if (!Editor)
		throw TScenarioFailure{};
	const auto Window = Editor.Get()->GetHandle();
	CHECK(Window && GetWindow(Window, GW_OWNER) == S.GetHandle() && !IsWindowVisible(Window));
	CHECK(Editor.Get()->GetBorderStyle() == TFormBorderStyle::ToolWindow && Editor.Get()->GetUseOwnerCommands() && Access::MenuReady(*Editor.Get()));
	auto& Tree = Access::MenuTree(*Editor.Get());
	auto& Toolbar = Access::MenuToolbar(*Editor.Get());
	CHECK(Tree.GetRootCount() == 1 && Tree.GetRoot(0).GetChildCount() == 2 && Toolbar.GetItemCount() == 8);
	CommandGlyphOracle::CheckToolbar(Toolbar,
		{ { 0, 7, "menu-add-item.ico" }, { 1, 8, "menu-add-separator.ico" }, { 2, 9, "menu-add-submenu.ico" }, { 4, 10, "menu-move-up.ico" },
			{ 5, 11, "menu-move-down.ico" }, { 7, 6, "delete.ico" } });
	CHECK(Access::MenuNode(*Editor.Get(), Sub).Get()->GetText().find(L"(empty caption)") != std::wstring_view::npos);
	CHECK(&F.Snapshot().GetDocument() == &Before.GetDocument() && F.Session().GetUndoCount() == History);
	F.Click(K::MenuEditor);
	CHECK(Access::MenuEditor(S, Main).GetIdentity() == Editor.GetIdentity() && Access::MenuEditorCount(S) == 1);
	F.Select(Child);
	CHECK(Tree.GetSelectedNode().GetIdentity() == Access::MenuNode(*Editor.Get(), Child).GetIdentity());
	F.Select(Other);
	F.Click(K::MenuEditor);
	auto Second = Access::MenuEditor(S, Other);
	CHECK(Second && Access::MenuEditorCount(S) == 2);
	CHECK(!Tree.GetSelectedNode());
	const auto Outside = F.Snapshot();
	const auto OutsideUndo = F.Session().GetUndoCount();
	const auto AddId = RequireComponent<TToolBarButton>(Toolbar, "AddItem").GetNativeCommandId();
	CHECK(!(NativeSendMessage(Toolbar.GetHandle(), TB_GETSTATE, AddId, 0) & TBSTATE_ENABLED));
	NativeSendMessage(Window, WM_COMMAND, MAKEWPARAM(AddId, 0), reinterpret_cast<LPARAM>(Toolbar.GetHandle()));
	Access::Settle(S);
	CHECK(&F.Snapshot().GetDocument() == &Outside.GetDocument() && F.Session().GetUndoCount() == OutsideUndo);
	Tree.SetSelectedNode(Access::MenuNode(*Editor.Get(), First));
	const auto Item = MenuNativeNode(Tree, Access::MenuNode(*Editor.Get(), First));
	NativeSendMessage(
		Tree.GetHandle(), TVM_SELECTITEM, TVGN_CARET, reinterpret_cast<LPARAM>(MenuNativeNode(Tree, Access::MenuNode(*Editor.Get(), Sub))));
	NativeSendMessage(Tree.GetHandle(), TVM_SELECTITEM, TVGN_CARET, reinterpret_cast<LPARAM>(Item));
	Access::Settle(S);
	CHECK(F.Session().GetSelection().size() == 1 && F.Session().GetSelection().front() == First && F.Row("Caption").Value == L"First");
	const auto AddedUndo = F.Session().GetUndoCount();
	MenuTool(*Editor.Get(), "AddItem");
	Access::Settle(S);
	const auto Added = Access::Selected(S);
	CHECK(Added != First && Node(F.Snapshot().GetDocument(), Main).Components.back() == Added && F.Session().GetUndoCount() == AddedUndo + 1);
	MenuTool(*Editor.Get(), "MoveUp");
	Access::Settle(S);
	CHECK(Node(F.Snapshot().GetDocument(), Main).Components[1] == Added);
	F.Click(K::Undo);
	CHECK(Node(F.Snapshot().GetDocument(), Main).Components.back() == Added);
	F.Click(K::Redo);
	F.Type("Caption", L"Editor rename");
	F.Commit();
	CHECK(Access::MenuNode(*Editor.Get(), Added).Get()->GetText().find(L"Editor rename") != std::wstring_view::npos);
	F.Select(Main);
	F.Type("Name", L"RenamedMenu");
	F.Commit();
	CHECK(Editor.Get()->GetCaption().find(L"RenamedMenu") != std::wstring_view::npos);
	const auto Refused = F.Snapshot();
	const auto RefusedUndo = F.Session().GetUndoCount();
	F.Type("Name", L"bad name");
	MenuTool(*Editor.Get(), "AddItem");
	Access::Settle(S);
	CHECK(&F.Snapshot().GetDocument() == &Refused.GetDocument() && F.Session().GetUndoCount() == RefusedUndo && F.Grid("Name").HasPendingEdit());
	F.Cancel();

	struct TMenuViewFailure
	{
		static LRESULT CALLBACK Procedure(HWND W, UINT M, WPARAM P, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
		{
			auto& Armed = *reinterpret_cast<bool*>(Data);
			if (M == TVM_INSERTITEMW && Armed)
			{
				Armed = false;
				return 0;
			}
			if (M == WM_NCDESTROY)
				RemoveWindowSubclass(W, Procedure, Id);
			return DefSubclassProc(W, M, P, L);
		}
	};

	const auto DeferredBefore = Access::DeferredReceipts(S, TDeferredFailureSource::EditorPreview);
	bool Armed = true;
	CHECK(SetWindowSubclass(Tree.GetHandle(), TMenuViewFailure::Procedure, 0x7F8, reinterpret_cast<DWORD_PTR>(&Armed)));
	const auto FailureUndo = F.Session().GetUndoCount();
	auto Fault = F.Session().BeginEdit("Committed menu view failure");
	const auto FaultItem = Fault.Insert("TMenuItem", Main, {}, "FaultItem");
	Fault.SetResultSelection(std::array<std::string_view, 1>{ FaultItem });
	CHECK(F.Session().Commit(std::move(Fault)));
	Access::Settle(S);
	CHECK(!Armed && !Access::MenuReady(*Editor.Get()) && !Tree.HandleAllocated() && !Toolbar.HandleAllocated() &&
		F.Session().GetUndoCount() == FailureUndo + 1 && Node(F.Snapshot().GetDocument(), FaultItem).Class == "TMenuItem" &&
		!F.App.GetLastException());
	CHECK(Access::DeferredReceipts(S, TDeferredFailureSource::EditorPreview) == DeferredBefore + 1 && Editor.Get()->GetHandle() == Window);
	const auto FailureSource = F.Snapshot();
	DeferredDesignerPump(
		S,
		[&]
		{
			return Access::MenuReady(*Editor.Get()) && Tree.HandleAllocated() && Toolbar.HandleAllocated();
		},
		false);
	CHECK(Access::MenuReady(*Editor.Get()) && Editor.Get()->GetHandle() == Window && &F.Snapshot().GetDocument() == &FailureSource.GetDocument() &&
		F.Session().GetUndoCount() == FailureUndo + 1 && !F.App.GetLastException());
	F.Click(K::MenuEditor);
	CHECK(Access::MenuReady(*Editor.Get()) && Tree.HandleAllocated() && Toolbar.HandleAllocated() && Access::MenuNode(*Editor.Get(), FaultItem) &&
		Tree.GetRoot(0).GetChildCount() == Node(F.Snapshot().GetDocument(), Main).Components.size());
	unsigned CloseDestroyed = 0;
	Editor.Get()->Create<TMenuDestructionReceipt>(CloseDestroyed);
	{
		TDispatchScope Dispatch(S.GetContext());
		NativeSendMessage(Window, WM_CLOSE, 0, 0);
		CHECK(CloseDestroyed == 0);
	}
	CHECK(CloseDestroyed == 1);
	CHECK(!Editor && Access::MenuEditorCount(S) == 1 && !IsWindow(Window));
	auto& Projection = F.Control<TComboBox>("BrowserProjection");
	for (unsigned Mode = 0; Mode < 2; ++Mode)
	{
		F.Select(First);
		NativeSendMessage(Projection.GetHandle(), CB_SETCURSEL, Mode, 0);
		NativeSendMessage(GetParent(Projection.GetHandle()), WM_COMMAND, MAKEWPARAM(Projection.GetControlId(), CBN_SELCHANGE),
			reinterpret_cast<LPARAM>(Projection.GetHandle()));
		auto& Browser = F.Control<TTreeView>("Components");
		const auto ActivationBefore = F.Snapshot();
		NativeSendMessage(Browser.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
		NativeSendMessage(Browser.GetHandle(), WM_KEYUP, VK_RETURN, 0);
		Access::Settle(S);
		auto Activated = Access::MenuEditor(S, Main);
		CHECK(Activated && Access::MenuEditorCount(S) == 2 && &F.Snapshot().GetDocument() == &ActivationBefore.GetDocument());
		if (Activated)
			NativeSendMessage(Activated.Get()->GetHandle(), WM_CLOSE, 0, 0);
	}
	NativeSendMessage(Projection.GetHandle(), CB_SETCURSEL, 0, 0);
	NativeSendMessage(GetParent(Projection.GetHandle()), WM_COMMAND, MAKEWPARAM(Projection.GetControlId(), CBN_SELCHANGE),
		reinterpret_cast<LPARAM>(Projection.GetHandle()));
	F.Select(Main);
	auto& Tray = F.Control<TListView>("ComponentTray");
	NativeSendMessage(Tray.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
	NativeSendMessage(Tray.GetHandle(), WM_KEYUP, VK_RETURN, 0);
	Access::Settle(S);
	auto Activated = Access::MenuEditor(S, Main);
	CHECK(Activated && Access::MenuEditorCount(S) == 2);
	if (Activated)
		NativeSendMessage(Activated.Get()->GetHandle(), WM_CLOSE, 0, 0);
	F.Select(Main);
	F.Click(K::MenuEditor);
	Editor = Access::MenuEditor(S, Main);
	CHECK(Editor);
	const auto DeleteWindow = Editor.Get()->GetHandle();
	unsigned DeleteDestroyed = 0;
	Editor.Get()->Create<TMenuDestructionReceipt>(DeleteDestroyed);
	{
		TDispatchScope Dispatch(S.GetContext());
		F.Click(K::Delete);
		CHECK(DeleteDestroyed == 0);
	}
	CHECK(DeleteDestroyed == 1);
	CHECK(!Editor && !IsWindow(DeleteWindow) && Access::MenuEditorCount(S) == 1);
	F.Click(K::Undo);
	CHECK(!Access::MenuEditor(S, Main));
	F.Select(Main);
	F.Click(K::MenuEditor);
	Editor = Access::MenuEditor(S, Main);
	CHECK(Editor);
	F.Click(K::New);
	CHECK(Editor && Second && Access::MenuEditorCount(S) == 2);
	F.Decide(TQuestionResult::DontSave);
	F.Click(K::New);
	CHECK(!Editor && !Second && Access::MenuEditorCount(S) == 0 && !F.App.GetLastException());
}

void DesignerActionBands()
{
	TFixture F;
	auto Edit = F.Session().BeginEdit("Add action manager");
	const auto Manager = Edit.Insert("TActionManager", F.Root(), {}, "Commands");
	Edit.SetResultSelection(std::array<std::string_view, 1>{ Manager });
	CHECK(F.Session().Commit(std::move(Edit)));
	Access::Settle(*F.Shell);
	F.Click(K::MenuEditor);
	auto Editor = Access::MenuEditor(*F.Shell, Manager);
	CHECK(Editor && Access::MenuReady(*Editor.Get()) && !IsWindowVisible(Editor.Get()->GetHandle()));
	if (!Editor)
		throw TScenarioFailure{};
	MenuTool(*Editor.Get(), "AddItem");
	Access::Settle(*F.Shell);
	const auto Bar = Access::Selected(*F.Shell);
	CHECK(Node(F.Snapshot().GetDocument(), Bar).Class == "TActionBarItem");
	MenuTool(*Editor.Get(), "AddItem");
	Access::Settle(*F.Shell);
	CHECK(Node(F.Snapshot().GetDocument(), Access::Selected(*F.Shell)).Class == "TActionClientItem");
	F.Click(K::Undo);
	CHECK(Node(F.Snapshot().GetDocument(), Bar).Components.empty());
}

void DesignerCustomize()
{
	TFixture F;
	auto Edit = F.Session().BeginEdit("Configure runtime customization");
	const auto Manager = Edit.Insert("TActionManager", F.Root(), {}, "Commands");
	const auto Dialog = Edit.Insert("TCustomizeDlg", F.Root(), {}, "Customize");
	Edit.SetProperties(Dialog, std::array{ TFormProperty("ActionManager", TDocumentReference(Manager)) });
	Edit.SetResultSelection(std::array<std::string_view, 1>{ Dialog });
	CHECK(F.Session().Commit(std::move(Edit)));
	Access::Settle(*F.Shell);
	CHECK(Access::Selected(*F.Shell) == Dialog);
	CHECK(std::get<TDocumentReference>(Value(Node(F.Snapshot().GetDocument(), Dialog), "ActionManager")).Id == Manager);
	CHECK(TCustomizeDlg::StaticClass().FindEvent("OnShow") && TCustomizeDlg::StaticClass().FindEvent("OnClose"));
}

void DesignerRibbon()
{
	TFixture F;
	const auto& Catalog = GetBuiltinFormComponents()->GetCatalog();
	auto Draft = F.Session().BeginEdit("Add ribbon");
	const auto Ribbon = Draft.Insert("TRibbon", F.Root(), F.Root(), "Ribbon");
	Draft.SetResultSelection(std::array<std::string_view, 1>{ Ribbon });
	CHECK(F.Session().Commit(std::move(Draft)));
	Access::Settle(*F.Shell);
	F.Click(K::RibbonEditor);
	auto Editor = Access::MenuEditor(*F.Shell, Ribbon);
	CHECK(Editor && Access::MenuReady(*Editor.Get()) && !IsWindowVisible(Editor.Get()->GetHandle()));
	MenuTool(*Editor.Get(), "AddPage");
	Access::Settle(*F.Shell);
	const auto Page = Access::Selected(*F.Shell);
	MenuTool(*Editor.Get(), "AddRibbonGroup");
	Access::Settle(*F.Shell);
	const auto Group = Access::Selected(*F.Shell);
	F.Type("KeyTip", L"G");
	F.Commit();
	const auto Snapshot = F.Snapshot();
	const auto& D = Snapshot.GetDocument();
	CHECK(Node(D, Group).Parent.Id == Page && Node(D, Page).Parent.Id == Ribbon);
	const auto Bar = std::get<TDocumentReference>(Value(Node(D, Group), "ActionBar")).Id.value();
	CHECK(WriteForm(ReadForm(WriteForm(D, Catalog), Catalog), Catalog) == WriteForm(D, Catalog));
	F.Click(K::Undo);
	CHECK(std::get<std::string>(Value(Node(F.Snapshot().GetDocument(), Group), "KeyTip")).empty());
	MenuTool(*Editor.Get(), "AddItem");
	Access::Settle(*F.Shell);
	const auto& Clients = Node(F.Snapshot().GetDocument(), Bar).Components;
	CHECK(Clients.size() == 1 && Clients.front() == Access::Selected(*F.Shell));
	Access::Place(*F.Shell, "TRibbonQuickAccessToolbar", Ribbon);
	Access::Settle(*F.Shell);
	const auto Quick = Access::Selected(*F.Shell);
	Access::Place(*F.Shell, "TRibbonComboBox", Group);
	Access::Settle(*F.Shell);
	const auto Zoom = Access::Selected(*F.Shell);
	const auto Placed = F.Snapshot();
	const auto& Document = Placed.GetDocument();
	CHECK(std::get<TDocumentReference>(Value(Node(Document, Quick), "ActionBar")).Id.has_value());
	const auto& GroupClients = Node(Document, Bar).Components;
	CHECK(GroupClients.size() == 2 && std::get<TDocumentReference>(Value(Node(Document, GroupClients.back()), "Control")).Id == Zoom);
	CHECK(WriteForm(ReadForm(WriteForm(Document, Catalog), Catalog), Catalog) == WriteForm(Document, Catalog));
	auto Conflict = F.Session().BeginEdit("Add conflicting menu");
	Conflict.Insert("TActionMainMenuBar", F.Root(), F.Root(), "Menu");
	bool Rejected = false;
	try
	{
		(void)Conflict.Validate();
	}
	catch (const TFormError& Error)
	{
		Rejected = std::string_view(Error.what()).find("main menu") != std::string_view::npos;
	}
	CHECK(Rejected);
	CHECK(!F.App.GetLastException() && !F.App.GetLastDeferredFailure());
}
