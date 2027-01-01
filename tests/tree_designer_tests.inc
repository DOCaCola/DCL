#define TREE_CHECK(E)                                                                                                                                \
	do                                                                                                                                               \
	{                                                                                                                                                \
		const bool Passed = static_cast<bool>(E);                                                                                                    \
		CHECK(Passed);                                                                                                                               \
		if (!Passed)                                                                                                                                 \
			throw TScenarioFailure{};                                                                                                                \
	}                                                                                                                                                \
	while (false)

struct TTreeDesignerSeed
{
	std::string Tree, First, Child, Second, Images, Dormant, DormantNode;

	explicit TTreeDesignerSeed(TFixture& F, bool WithImages = false)
	{
		auto E = F.Session().BeginEdit("Seed tree designer");
		Tree = E.Insert("TTreeView", F.Root(), F.Root(), "Tree", true,
			std::array{ TFormProperty("Geometry", TControlGeometry(TChildGeometry{ { 0, 0 }, 220, 180 })) });
		First = E.Insert("TTreeNode", Tree, {}, "First", false, std::array{ TFormProperty("Text", std::string("First text")) });
		Child = E.Insert("TTreeNode", Tree, {}, "Child", false,
			std::array{ TFormProperty("ParentNode", TDocumentReference(First)), TFormProperty("Text", std::string("Child text")) });
		Second = E.Insert("TTreeNode", Tree, {}, "Second", false,
			std::array{ TFormProperty("NodeOrder", std::int64_t{ 1 }), TFormProperty("Text", std::string("Second text")) });
		E.SetEventSymbol(Second, "OnExpandedChange", "KeepSecondEvent");
		E.SetProperties(Tree, std::array{ TFormProperty("SelectedNode", TDocumentReference(Child)) });
		if (WithImages)
		{
			Images = E.Insert("TImageList", F.Root(), {}, "TreeImages", false, std::array{ TFormProperty("Images", ImageFixture::Collection()) });
			E.SetProperties(Tree, std::array{ TFormProperty("Images", TDocumentReference(Images)) });
			E.SetProperties(
				First, std::array{ TFormProperty("ImageIndex", std::int64_t{ 2 }), TFormProperty("SelectedImageIndex", std::int64_t{ 0 }) });
			E.SetProperties(
				Child, std::array{ TFormProperty("ImageIndex", std::int64_t{ 1 }), TFormProperty("SelectedImageIndex", std::int64_t{ 2 }) });
			Dormant = E.Insert("TTreeView", F.Root(), F.Root(), "Dormant");
			DormantNode = E.Insert("TTreeNode", Dormant, {}, "DormantNode", false,
				std::array{ TFormProperty("ImageIndex", std::int64_t{ INT_MAX }), TFormProperty("SelectedImageIndex", std::int64_t{ INT_MAX }) });
		}
		E.SetResultSelection(std::array<std::string_view, 1>{ Child });
		TREE_CHECK(F.Session().Commit(std::move(E)));
		Access::Settle(*F.Shell);
	}
};

std::function<void(TTreeItemsEditor&)> TreeEditorActor;
bool TreeEditorContinuation = false;

template<class TF>
void TreeEdit(TF& F, const std::function<void(TTreeItemsEditor&)>& Actor)
{
	TreeEditorActor = Actor;
	Access::TreeEditorOpened(
		*F.Shell,
		+[](TTreeItemsEditor& E)
		{
			TModalCompletion Completion(E);
			TreeEditorContinuation = false;
			TreeEditorActor(E);
			if (TreeEditorContinuation)
				Completion.Dialog = {};
		});
	F.Click(K::TreeItems);
	TreeEditorActor = {};
}

void TreeTool(TTreeItemsEditor& E, unsigned Index)
{
	auto& Bar = Access::TreeToolbar(E);
	const auto R = Dcl::Detail::PixelBoundsToRect(Bar.GetItemRect(Index).value());
	const auto Point = MAKELPARAM((R.left + R.right) / 2, (R.top + R.bottom) / 2);
	NativeSendMessage(Bar.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, Point);
	NativeSendMessage(Bar.GetHandle(), WM_LBUTTONUP, 0, Point);
}

void TreeEditorSelect(TTreeItemsEditor& E, std::string_view Id)
{
	auto& Tree = Access::EditorTree(E);
	const auto View = Access::EditorNode(E, Id);
	TREE_CHECK(View);
	for (auto P = View.Get()->GetParentNode(); P; P = P.Get()->GetParentNode())
		P.Get()->SetExpanded(true);
	const auto Item = MenuNativeNode(Tree, View);
	TREE_CHECK(Item);
	NativeSendMessage(Tree.GetHandle(), TVM_SELECTITEM, TVGN_CARET, reinterpret_cast<LPARAM>(Item));
	TREE_CHECK(Access::TreeSelection(E) == Id);
}

void TreeField(TTreeItemsEditor& E, std::string_view Name, std::wstring_view Text)
{
	auto& Edit = RequireComponent<TTextEdit>(E, Name);
	Edit.SelectAll();
	const std::wstring Owned(Text);
	NativeSendMessage(Edit.GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(Owned.c_str()));
}

void TreeButton(TTreeItemsEditor& E, std::string_view Name)
{
	NativeSendMessage(RequireComponent<TButton>(E, Name).GetHandle(), BM_CLICK, 0, 0);
}

void TreeChoice(TTreeItemsEditor& E, std::string_view Name, unsigned Index)
{
	auto& Combo = RequireComponent<TComboBox>(E, Name);
	NativeSendMessage(Combo.GetHandle(), CB_SETCURSEL, Index, 0);
	NativeSendMessage(E.GetHandle(), WM_COMMAND, MAKEWPARAM(Combo.GetControlId(), CBN_SELCHANGE), reinterpret_cast<LPARAM>(Combo.GetHandle()));
}

std::string TreeParent(const TFormDocument& D, std::string_view Id)
{
	const auto R = std::get<TDocumentReference>(Value(Node(D, Id), "ParentNode"));
	return R.Id ? *R.Id : "";
}

void TreeDesignerWorkflow()
{
	TFixture F;
	auto& S = *F.Shell;
	TTreeDesignerSeed Seed(F, true);
	const auto Saved = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	TREE_CHECK(F.Row("Name").ReadOnly && F.Row("Text").ReadOnly && F.Row("ParentNode").ReadOnly && !F.Row("OnExpandedChange").ReadOnly);
	TREE_CHECK(!Access::Catalog(S).Find("TTreeNode").IsPlaceable() && !Access::Catalog(S).Find("TTreeNode").TrayItem);
	TREE_CHECK(!F.Row("TextColor").ReadOnly && !F.Row("Checked").ReadOnly && !F.Row("CheckState").ReadOnly);
	const auto Scene = Access::PreparedScene(S);
	TREE_CHECK(Scene.Fixed && !Scene.Eligible && Scene.Shape.GripCount == 0 &&
		Scene.Selected.GetIdentity() == Access::Preview(S).GetReference<TTreeView>(Seed.Tree).GetIdentity());
	TREE_CHECK(Access::BrowserNode(S, Seed.Child).Get()->GetParentNode().GetIdentity() ==
		Access::BrowserNode(S, Seed.First).Get()->GetParentNode().GetIdentity());
	TREE_CHECK(!F.Control<TListView>("ComponentTray").FindItem(Seed.Child));
	F.Select(Seed.Tree);
	TREE_CHECK(
		!F.Row("Images").ReadOnly && !F.Row("SelectedNode").ReadOnly && !F.Control<TPropertyGrid>("PropertiesGrid").FindRow("property:Caption"));
	const auto Foreign = std::wstring(Seed.DormantNode.begin(), Seed.DormantNode.end());
	const auto SelectedNodeChoices = F.Choices("SelectedNode");
	TREE_CHECK(std::none_of(SelectedNodeChoices.begin(), SelectedNodeChoices.end(),
		[&](const auto& C)
		{
			return C.Token == Foreign;
		}));
	F.Session().Select(std::array<std::string_view, 2>{ Seed.Tree, Seed.Dormant });
	Access::Settle(S);
	TREE_CHECK(!Access::CommandAction(S, K::TreeItems).Get()->GetEnabled());
	F.Select(Seed.Child);
	std::string Added;
	TreeEdit(F,
		[&](TTreeItemsEditor& E)
		{
			TREE_CHECK(Access::TreeReady(E) && E.GetDialogActive() && GetWindow(E.GetHandle(), GW_OWNER) == S.GetHandle() &&
				!IsWindowVisible(E.GetHandle()));
			auto& Tools = Access::TreeToolbar(E);
			TREE_CHECK(Tools.GetItemCount() == 8 && Tools.GetImages() && Tools.GetImages().Get()->GetCount() == 8);
			CommandGlyphOracle::CheckToolbar(Tools,
				{ { 0, 0, "menu-add-item.ico" }, { 1, 1, "menu-add-submenu.ico" }, { 2, 2, "delete.ico" }, { 3, 3, "menu-move-up.ico" },
					{ 4, 4, "menu-move-down.ico" }, { 5, 5, "tree-indent.ico" }, { 6, 6, "tree-outdent.ico" }, { 7, 7, "command-retry.ico" } });
			RECT Client{};
			TREE_CHECK(GetClientRect(Tools.GetHandle(), &Client));
			for (std::size_t I = 0; I < Tools.GetItemCount(); ++I)
			{
				const auto R = Dcl::Detail::PixelBoundsToRect(Tools.GetItemRect(I).value());
				TREE_CHECK(R.left >= 0 && R.right <= Client.right);
			}
			TREE_CHECK(Access::EditorNode(E, Seed.Child).Get()->GetParentNode().GetIdentity() == Access::EditorNode(E, Seed.First).GetIdentity());
			const auto Native = MenuNativeNode(Access::EditorTree(E), Access::EditorNode(E, Seed.First));
			TVITEMW Item{};
			Item.mask = TVIF_IMAGE | TVIF_SELECTEDIMAGE;
			Item.hItem = Native;
			TREE_CHECK(NativeSendMessage(Access::EditorTree(E).GetHandle(), TVM_GETITEMW, 0, reinterpret_cast<LPARAM>(&Item)));
			TREE_CHECK(Item.iImage == 2 && Item.iSelectedImage == 0);
			const auto Draft = Access::TreeDraft(E);
			TreeEditorSelect(E, Seed.Second);
			NativeSendMessage(Access::EditorTree(E).GetHandle(), WM_KEYDOWN, VK_LEFT, 0);
			TREE_CHECK(Access::TreeDraft(E) == Draft && &F.Snapshot().GetDocument() == &Saved.GetDocument() && F.Session().GetUndoCount() == History);
			TreeTool(E, 1);
			Added = Access::TreeSelection(E);
			TREE_CHECK(TreeParent(Access::TreeDraft(E), Added) == Seed.Second);
			TreeField(E, "NodeName", L"First");
			TREE_CHECK(!Access::TreeFieldsValid(E) && !RequireComponent<TButton>(E, "TreeOK").GetEnabled());
			TREE_CHECK(Access::TreeError(E) != nullptr);
			TreeField(E, "NodeName", L"AcceptedNewNode");
			TREE_CHECK(Access::TreeFieldsValid(E));
			TreeField(E, "NodeText", L"Edited UTF-16 ✓");
			TREE_CHECK(Access::EditorNode(E, Added).Get()->GetText().find(L"Edited UTF-16 ✓") != std::wstring_view::npos);
			TreeField(E, "NodeImage", L"3");
			TREE_CHECK(!Access::TreeFieldsValid(E));
			TreeField(E, "NodeImage", L"1");
			TREE_CHECK(Access::TreeFieldsValid(E));
			Detail::TImageListDialogAccess::Opened(+[](TImageListDialog& D)
				{
					TModalCompletion Completion(D);
					TREE_CHECK(!IsWindowVisible(D.GetHandle()) && Detail::TImageListDialogAccess::Grid(D).GetItems().GetCount() == 3);
					NativeSendMessage(Detail::TImageListDialogAccess::None(D).GetHandle(), BM_CLICK, 0, 0);
					NativeSendMessage(Detail::TImageListDialogAccess::Ok(D).GetHandle(), BM_CLICK, 0, 0);
				});
			TreeButton(E, "ChooseNodeImage");
			TREE_CHECK(std::get<std::int64_t>(Value(Node(Access::TreeDraft(E), Added), "ImageIndex")) == -1);
			TreeChoice(E, "NodeCheckState", 2);
			TREE_CHECK(Access::EditorNode(E, Added).Get()->Checked && std::get<bool>(Value(Node(Access::TreeDraft(E), Added), "Checked")));
			TreeChoice(E, "NodeExpanded", 1);
			TREE_CHECK(std::get<bool>(Value(Node(Access::TreeDraft(E), Added), "Expanded")));
			TreeChoice(E, "InitialSelection", 1);
			TREE_CHECK(std::get<TDocumentReference>(Value(Node(Access::TreeDraft(E), Seed.Tree), "SelectedNode")).Id == Seed.First);
			TreeTool(E, 6);
			TREE_CHECK(TreeParent(Access::TreeDraft(E), Added).empty());
			TreeTool(E, 3);
			TreeTool(E, 4);
			TreeTool(E, 5);
			TREE_CHECK(TreeParent(Access::TreeDraft(E), Added) == Seed.Second);
			TreeTool(E, 6);
			TREE_CHECK(TreeParent(Access::TreeDraft(E), Added).empty());
			TreeEditorSelect(E, Seed.First);
			TreeTool(E, 2);
			TREE_CHECK(std::none_of(Access::TreeDraft(E).GetData().Nodes.begin(), Access::TreeDraft(E).GetData().Nodes.end(),
				[&](const auto& N)
				{
					return N.Id == Seed.First || N.Id == Seed.Child;
				}));
			TREE_CHECK(!std::get<TDocumentReference>(Value(Node(Access::TreeDraft(E), Seed.Tree), "SelectedNode")).Id);
			TREE_CHECK(Node(Access::TreeDraft(E), Seed.Second).Events == Node(Saved.GetDocument(), Seed.Second).Events);
			TREE_CHECK(&F.Snapshot().GetDocument() == &Saved.GetDocument());
			TreeButton(E, "TreeOK");
		});
	const auto Accepted = F.Snapshot();
	TREE_CHECK(F.Session().GetUndoCount() == History + 1 && Accepted.GetDocument() != Saved.GetDocument());
	TREE_CHECK(Node(Accepted.GetDocument(), Added).Name == "AcceptedNewNode" &&
		Node(Accepted.GetDocument(), Seed.Second).Events == Node(Saved.GetDocument(), Seed.Second).Events);
	F.Click(K::Undo);
	TREE_CHECK(F.Snapshot().GetDocument() == Saved.GetDocument());
	F.Click(K::Redo);
	TREE_CHECK(F.Snapshot().GetDocument() == Accepted.GetDocument());
	F.Select(Seed.Tree);
	const auto Equal = F.Snapshot();
	const auto Count = F.Session().GetUndoCount();
	TreeEdit(F,
		[](auto& E)
		{
			TreeButton(E, "TreeOK");
		});
	TREE_CHECK(&F.Snapshot().GetDocument() == &Equal.GetDocument() && F.Session().GetUndoCount() == Count);
	for (unsigned Exit = 0; Exit < 3; ++Exit)
	{
		TreeEdit(F,
			[&](auto& E)
			{
				TreeTool(E, 0);
				if (!Exit)
					TreeButton(E, "TreeCancel");
				else if (Exit == 1)
					NativeSendMessage(E.GetHandle(), WM_CLOSE, 0, 0);
				else
				{
					TREE_CHECK(PostMessageW(RequireComponent<TTextEdit>(E, "NodeText").GetHandle(), WM_KEYDOWN, VK_ESCAPE, 0));
					TreeEditorContinuation = true;
				}
			});
		TREE_CHECK(&F.Snapshot().GetDocument() == &Equal.GetDocument() && F.Session().GetUndoCount() == Count);
	}
	TreeEdit(F,
		[&](auto& E)
		{
			TreeTool(E, 0);
			auto Edit = F.Session().BeginEdit("Stale document");
			Edit.Rename(Seed.Tree, "RenamedTree");
			TREE_CHECK(F.Session().Commit(std::move(Edit)));
			TREE_CHECK(!Access::TreeCurrent(E));
		});
	TREE_CHECK(F.Session().GetUndoCount() == Count + 1 && Node(F.Snapshot().GetDocument(), Seed.Tree).Components.size() == 2);
	TREE_CHECK(!F.App.GetLastException() && !S.GetDialogActive());
	std::printf(
		"7N_TREE_EDITOR native_hierarchy_toolbar_images=1 field_refusal=1 source_choose_none=1 subtree_delete_clear=1 stable_ids_events=1 view_only_navigation=1 one_history_entry=1 equal_cancel_close_escape_stale=1\n");
}

void TreeFragmentsWorkflow()
{
	TFixture F;
	auto& S = *F.Shell;
	TTreeDesignerSeed Seed(F);
	auto& Session = F.Session();
	const auto& Catalog = Access::Catalog(S).GetFormCatalog();
	F.Select(Seed.Child);
	const auto Detached = CopyComponents(Session);
	TREE_CHECK(Detached.ExternalReferences.size() == 1 && Detached.ExternalReferences[0].Property == "ParentNode");
	TREE_CHECK(PasteComponents(Session, Detached, {}, 0, 0, Seed.Tree).ClearedReferences.empty());
	Access::Settle(S);
	const auto& Sibling = Session.GetSnapshot().GetDocument();
	TREE_CHECK(TreeParent(Sibling, Session.GetSelection().front()) == TreeParent(Sibling, Seed.Child));
	TREE_CHECK(Session.Undo());
	Access::Settle(S);
	const std::array<std::string_view, 2> Roots{ Seed.First, Seed.Child };
	Session.Select(Roots);
	Access::Settle(S);
	const auto Fragment = CopyComponents(Session);
	TREE_CHECK(Fragment.Nodes.size() == 2 && Fragment.SelectionRoots == std::vector<std::string>{ Seed.First });
	TREE_CHECK(ReadFragment(WriteFragment(Fragment, Catalog), Catalog) == Fragment);
	const auto Before = F.Snapshot();
	const auto Count = Session.GetUndoCount();
	TREE_CHECK(PasteComponents(Session, Fragment, {}, 0, 0, Seed.Tree));
	Access::Settle(S);
	TREE_CHECK(Session.GetUndoCount() == Count + 1 && Session.GetSelection().size() == 1);
	const auto NewRoot = Session.GetSelection().front();
	const auto& D = Session.GetSnapshot().GetDocument();
	TREE_CHECK(NewRoot != Seed.First && Node(D, NewRoot).Name != Node(D, Seed.First).Name && Node(D, Seed.Tree).Components.size() == 5);
	const auto NewChild = std::find_if(D.GetData().Nodes.begin(), D.GetData().Nodes.end(),
		[&](const auto& N)
		{
			return N.Class == "TTreeNode" && TreeParent(D, N.Id) == NewRoot;
		});
	TREE_CHECK(NewChild != D.GetData().Nodes.end() && NewChild->Id != Seed.Child);
	TREE_CHECK(Session.Undo() && F.Snapshot().GetDocument() == Before.GetDocument());
	auto Refused = Session.BeginEdit("Refuse configured incoming selection");
	Refused.Delete(std::array<std::string_view, 1>{ Seed.First });
	TREE_CHECK(Throws<TFormError>(
				   [&]
				   {
					   Session.Commit(std::move(Refused));
				   }) &&
		F.Snapshot().GetDocument() == Before.GetDocument());
	auto Delete = Session.BeginEdit("Explicit subtree delete");
	Delete.SetProperties(Seed.Tree, std::array{ TFormProperty("SelectedNode", TDocumentReference{}) });
	Delete.Delete(std::array<std::string_view, 1>{ Seed.First });
	TREE_CHECK(Session.Commit(std::move(Delete)));
	Access::Settle(S);
	TREE_CHECK(Node(F.Snapshot().GetDocument(), Seed.Tree).Components == std::vector<std::string>{ Seed.Second });
	std::printf(
		"7N_TREE_FRAGMENTS external_parent_refused=1 logical_descendants=1 roots_pruned=1 internal_ids_remapped=1 owner_scoped_names=1 incoming_selection_refused=1 explicit_clear_subtree=1\n");
}

void TreeImageRemapWorkflow()
{
	TFixture F;
	TTreeDesignerSeed Seed(F, true);
	F.Select(Seed.Images);
	const auto Saved = F.Snapshot();
	const auto History = F.Session().GetUndoCount();
	std::function<void(TImageListDialog&, unsigned)> Step;
	Step = [&](TImageListDialog& D, unsigned Phase)
	{
		const auto Next = [&, Phase](auto& Current)
		{
			Step(Current, Phase + 1);
		};
		if (Phase == 0)
		{
			ImageSelect(D, 2, Next);
			return;
		}
		if (Phase == 1)
		{
			ImageTool(D, 5, Next);
			return;
		}
		if (Phase == 2)
		{
			ImageTool(D, 5, Next);
			return;
		}
		TREE_CHECK(ImageDialogAccess::Draft(D).OriginalToFinal == std::vector<std::optional<std::size_t>>({ 1, 2, 0 }));
		ImageButton(ImageDialogAccess::Ok(D));
	};
	ImageEdit(F, "Images",
		[&](auto& D)
		{
			Step(D, 0);
		});
	const auto& Data = F.Snapshot().GetDocument();
	TREE_CHECK(F.Session().GetUndoCount() == History + 1);
	TREE_CHECK(std::get<std::int64_t>(Value(Node(Data, Seed.First), "ImageIndex")) == 0 &&
		std::get<std::int64_t>(Value(Node(Data, Seed.First), "SelectedImageIndex")) == 1);
	TREE_CHECK(std::get<std::int64_t>(Value(Node(Data, Seed.Child), "ImageIndex")) == 2 &&
		std::get<std::int64_t>(Value(Node(Data, Seed.Child), "SelectedImageIndex")) == 0);
	TREE_CHECK(std::get<std::int64_t>(Value(Node(Data, Seed.DormantNode), "ImageIndex")) == INT_MAX &&
		std::get<std::int64_t>(Value(Node(Data, Seed.DormantNode), "SelectedImageIndex")) == INT_MAX);
	F.Click(K::Undo);
	TREE_CHECK(F.Snapshot().GetDocument() == Saved.GetDocument());
	std::printf("7N_TREE_IMAGE_REMAP both_slots_all_branches=1 explicit_source_only=1 dormant_intmax_preserved=1 single_transaction_undo=1\n");
}

void TreeEditorInvalidation()
{
	for (unsigned Kind = 0; Kind < 5; ++Kind)
	{
		TFixture F;
		auto& S = *F.Shell;
		TTreeDesignerSeed Seed(F, true);
		const auto Before = F.Snapshot();
		const auto History = F.Session().GetUndoCount();
		TreeEdit(F,
			[&](auto& E)
			{
				TreeTool(E, 0);
				if (Kind == 0)
				{
					F.Session().Select(std::array<std::string_view, 1>{ Seed.Second });
					TREE_CHECK(!Access::TreeCurrent(E));
				}
				if (Kind == 1)
				{
					const auto Source = Access::Preview(S).GetReference<TImageList>(Seed.Images);
					const auto Old = Source.Get()->GetImages();
					const std::array Entries{ Old.GetAsset(1), Old.GetAsset(0), Old.GetAsset(2) };
					const auto Prepared =
						TImageList::StaticClass().PreparePersistentValues(std::array{ TPropertyAssignment{ "Images", TImageCollection(Entries) } });
					Prepared.Apply(*Source.Get());
					TREE_CHECK(!Access::TreeCurrent(E));
				}
				if (Kind == 2)
				{
					auto Edit = F.Session().BeginEdit("Delete editor target");
					Edit.Delete(std::array<std::string_view, 1>{ Seed.Tree });
					TREE_CHECK(F.Session().Commit(std::move(Edit)));
					TREE_CHECK(!Access::TreeCurrent(E));
				}
				if (Kind == 3)
				{
					Access::TreeRefusalOpened(
						S,
						+[](TForm& D)
						{
							TModalCompletion Complete(D);
							TREE_CHECK(
								!IsWindowVisible(D.GetHandle()) && D.GetWindowOwnerReference().Get()->GetCaption().starts_with(L"Tree Items Editor"));
							NativeSendMessage(RequireComponent<TButton>(D, "RefusalOK").GetHandle(), BM_CLICK, 0, 0);
						});
					{
						TreeButton(E, "TreeCancel");
					}
				}
				if (Kind == 4)
				{
					Detail::TWidgetTestAccess::Fail(Detail::TWidgetFault::ApplyText);
					TreeField(E, "NodeText", L"Stored candidate with failed view");
					TREE_CHECK(!Access::TreeReady(E) && !Access::EditorTree(E).GetHandle() && E.GetDialogActive());
					TREE_CHECK(std::get<std::string>(Value(Node(Access::TreeDraft(E), Access::TreeSelection(E)), "Text")) ==
						"Stored candidate with failed view");
					TREE_CHECK(!F.App.GetLastException());
					TreeTool(E, 7);
					TREE_CHECK(Access::TreeReady(E));
					TreeButton(E, "TreeCancel");
				}
			});
		TREE_CHECK(F.Session().GetUndoCount() == History + (Kind == 2 ? 1 : 0));
		if (Kind != 2)
			TREE_CHECK(&F.Snapshot().GetDocument() == &Before.GetDocument());
		TREE_CHECK(!S.GetDialogActive() && !F.App.GetLastException());
	}
	{
		TFixture F;
		TTreeDesignerSeed Seed(F);
		const auto Before = F.Snapshot();
		TreeEdit(F,
			[](auto& E)
			{
				TreeTool(E, 0);
				PostQuitMessage(713);
				TreeEditorContinuation = true;
			});
		TREE_CHECK(F.Snapshot().GetDocument() == Before.GetDocument() && F.App.Run(*F.Shell) == 713);
	}
	{
		TFixture F;
		TTreeDesignerSeed Seed(F);
		bool Disposed = false;
		TreeEdit(F,
			[&](auto& E)
			{
				TreeTool(E, 0);
				F.Shell.reset();
				Disposed = true;
			});
		TREE_CHECK(Disposed && !F.Shell && !F.App.GetLastException());
	}
}

#undef TREE_CHECK
