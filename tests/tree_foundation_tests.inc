struct TTreeProjectionFailure
{
	UINT Message = TVM_INSERTITEMW;
	bool Armed = true, Allocation = false;

	static LRESULT CALLBACK Procedure(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& Failure = *reinterpret_cast<TTreeProjectionFailure*>(Data);
		if (Message == Failure.Message && Failure.Armed)
		{
			Failure.Armed = false;
			if (Failure.Allocation)
				return 0;
		}
		if (Message == WM_NCDESTROY)
			RemoveWindowSubclass(Window, Procedure, Id);
		return DefSubclassProc(Window, Message, W, L);
	}

	void Install(TTreeView& Tree)
	{
		CHECK(SetWindowSubclass(Tree.GetHandle(), Procedure, 0xDC7E, reinterpret_cast<DWORD_PTR>(this)));
	}
};

void TreeImageIndent()
{
	TFixture F;
	auto& Icons = F.Form->Create<TImageList>();
	Icons.AddPng(ImageFixture::Bytes(PngFixtures::Rgba));
	auto& Tree = F.Add<TTreeView>();
	Tree.AddNode({}, L"First");
	F.Realize();
	const auto Indent = [&]
	{
		return TreeView_GetIndent(Tree.GetHandle());
	};
	const auto Plain = Indent();
	Tree.SetImages(TComponentRef<TImageList>(Icons));
	const auto Small = Indent();
	Icons.SetDisplaySize({ 40, 40 });
	const auto Large = Indent();
	Icons.SetDisplaySize({ 16, 16 });
	std::printf("TREE_INDENT plain=%d small=%d large=%d restored=%d\n", Plain, Small, Large, Indent());
	CHECK(Large > Small && Indent() == Small);
	Tree.SetImages({});
	CHECK(Indent() == Plain);
}

void TreeDispatchCompletion()
{
	TFixture F;
	auto& Tree = F.Add<TTreeView>();
	Tree.ControlId = 0x492;
	auto& Root = Tree.AddNode({}, L"Root");
	auto& Child = Tree.AddNode(TComponentRef<TTreeNode>(Root), L"Child");
	auto& Other = Tree.AddNode({}, L"Other");
	unsigned Selections = 0, Expansions = 0;
	Tree.GetOnSelectionChange().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Selections;
		});
	Root.GetOnExpandedChange().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Expansions;
		});
	F.Realize();
	const auto Handle = [&](WPARAM Kind, HTREEITEM From = nullptr)
	{
		return reinterpret_cast<HTREEITEM>(NativeSendMessage(Tree.GetHandle(), TVM_GETNEXTITEM, Kind, reinterpret_cast<LPARAM>(From)));
	};
	auto NativeRoot = Handle(TVGN_ROOT), NativeChild = Handle(TVGN_CHILD, NativeRoot), NativeOther = Handle(TVGN_NEXT, NativeRoot);
	const auto Expand = [&](WPARAM Action)
	{
		return NativeSendMessage(Tree.GetHandle(), TVM_EXPAND, Action, reinterpret_cast<LPARAM>(NativeRoot));
	};
	CHECK(Expand(TVE_EXPAND) && Root.GetExpanded() && Expansions == 1);
	// Expanded-once native nodes omit subsequent expansion notifications.
	CHECK(Expand(TVE_COLLAPSE) && !Root.GetExpanded() && Expansions == 2);
	CHECK(Expand(TVE_EXPAND) && Root.GetExpanded() && Expansions == 3);
	CHECK(Expand(TVE_EXPAND) && Expansions == 3);
	CHECK(!NativeSendMessage(Tree.GetHandle(), TVM_EXPAND, TVE_EXPAND, reinterpret_cast<LPARAM>(NativeChild)) && Expansions == 3);
	CHECK(!Root.GetConfiguredExpanded() && !Tree.GetConfiguredSelectedNode());
	NativeSendMessage(Tree.GetHandle(), TVM_SELECTITEM, TVGN_CARET, reinterpret_cast<LPARAM>(NativeChild));
	CHECK(Tree.GetSelectedNode().Get() == &Child && Selections == 1);
	NativeSendMessage(Tree.GetHandle(), TVM_SELECTITEM, TVGN_CARET, reinterpret_cast<LPARAM>(NativeChild));
	CHECK(Selections == 1);
	Tree.BeginUpdate();
	CHECK(Expand(TVE_COLLAPSE) && !Root.GetExpanded() && Expansions == 4);
	Tree.EndUpdate();
	CHECK(Tree.GetSelectedNode().Get() == &Root && Selections == 2);
	CHECK(!Root.GetConfiguredExpanded() && !Tree.GetConfiguredSelectedNode());
	Root.SetExpanded(true);
	Tree.SetSelectedNode(TComponentRef<TTreeNode>(Other));
	CHECK(Expansions == 4 && Selections == 2 && Root.GetConfiguredExpanded());
	bool Nested = false;
	Tree.GetOnSelectionChange().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Selections;
			if (!std::exchange(Nested, true))
				NativeSendMessage(Tree.GetHandle(), TVM_SELECTITEM, TVGN_CARET, reinterpret_cast<LPARAM>(NativeOther));
		});
	NativeSendMessage(Tree.GetHandle(), TVM_SELECTITEM, TVGN_CARET, reinterpret_cast<LPARAM>(NativeChild));
	CHECK(Nested && Selections == 4 && Tree.GetSelectedNode().Get() == &Other);
	Tree.GetOnSelectionChange().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Selections;
			Tree.RecreateHandle();
		});
	NativeSendMessage(Tree.GetHandle(), TVM_SELECTITEM, TVGN_CARET, reinterpret_cast<LPARAM>(NativeChild));
	CHECK(Selections == 5 && Tree.GetSelectedNode().Get() == &Child && Tree.HandleAllocated());
	Tree.GetOnSelectionChange().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Selections;
		});
	NativeRoot = Handle(TVGN_ROOT);
	TTreeProjectionFailure Failure{ TVM_GETITEMW };
	Failure.Install(Tree);
	bool Exact = false;
	try
	{
		Detail::TCallbackFailureScope Caller(Detail::TProjectionContext::Throwing);
		Detail::CallbackSendMessage(Tree.GetHandle(), TVM_EXPAND, TVE_COLLAPSE, reinterpret_cast<LPARAM>(NativeRoot));
	}
	catch (const std::runtime_error& E)
	{
		Exact = std::string_view(E.what()) == "Native tree navigation readback failed.";
		std::printf("TREE_NAVIGATION_FAILURE exception=[%s]\n", E.what());
	}
	std::printf("TREE_NAVIGATION_FAILURE exact=%d fault_armed=%d handle=%d expanded=%d selected=%llu expected_selected=%llu\n", Exact, Failure.Armed,
		Tree.HandleAllocated(), Root.GetExpanded(), static_cast<unsigned long long>(Tree.GetSelectedNode().GetIdentity()),
		static_cast<unsigned long long>(Child.GetIdentity()));
	CHECK(Exact && !Failure.Armed && !Tree.HandleAllocated() && Root.GetExpanded() && Tree.GetSelectedNode().Get() == &Child);
	CHECK(Selections == 5 && Expansions == 4 && !F.App.GetLastException());
	Tree.Realize();
	Tree.GetOnSelectionChange().Clear();
	Root.GetOnExpandedChange().Clear();
	Root.SetExpanded(false);
	Tree.SetSelectedNode(TComponentRef<TTreeNode>(Other));
	NativeRoot = Handle(TVGN_ROOT);
	Root.GetOnExpandedChange().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			F.Form->Erase(Tree);
		});
	const TComponentRef<TTreeView> Alive(Tree);
	NativeSendMessage(Tree.GetHandle(), TVM_EXPAND, TVE_EXPAND, reinterpret_cast<LPARAM>(NativeRoot));
	CHECK(!Alive && !F.App.GetLastException());
	std::puts(
		"7T_TREE_DISPATCH silent_expansion=1 native_noop=1 current_only=1 nested=1 batch=1 reentrant_rebuild=1 disposal=1 readback_retirement=1");
}

class TTreeOracleForm final : public TForm
{
public:
	explicit TTreeOracleForm(TConstructionKey Key)
		: TForm(Key)
	{
	}

	DclForm_TreeOracle::Fields FormFields;
	unsigned Selections = 0, Activations = 0, Expansions = 0;

	void Handle_TreeChanged(TComponent& Sender)
	{
		++Selections;
		CHECK(dynamic_cast<TTreeView*>(&Sender));
	}

	void Handle_Activated(TComponent& Sender)
	{
		++Activations;
		CHECK(dynamic_cast<TTreeView&>(Sender).GetActivatedNode());
	}

	void Handle_Expanded(TComponent& Sender)
	{
		++Expansions;
		auto* Node = dynamic_cast<TTreeNode*>(&Sender);
		CHECK(Node);
		CHECK(Node && !Node->GetExpanded() && !Node->GetConfiguredExpanded());
	}
};

TFormClassCatalog TreeCatalog()
{
	TClassRegistry Registry;
	RegisterWindowsClasses(Registry);
	std::vector<const TClassDescriptor*> Types;
	for (std::size_t I = 0; I < Registry.GetClassCount(); ++I)
		if (Registry.GetClass(I).CanConstruct())
			Types.push_back(&Registry.GetClass(I));
	return TFormClassCatalog(Types);
}

void TreeOptions()
{
	TFixture F;
	F.Form->Name = "TreeOptionsForm";
	auto& Tree = F.Add<TTreeView>();
	Tree.Name = "WaitChain";
	auto& Root = Tree.AddNode({}, L"Process");
	Root.Name = "Process";
	auto& Child = Tree.AddNode(TComponentRef<TTreeNode>(Root), L"Thread");
	Child.Name = "Thread";
	Child.CheckState = TNodeCheckState::None;
	Tree.CheckBoxes = true;
	F.Realize();
	const HWND Window = Tree.GetHandle();
	constexpr DWORD Branches = TVS_HASLINES | TVS_LINESATROOT | TVS_HASBUTTONS;
	CHECK((GetWindowLongPtrW(Window, GWL_STYLE) & (Branches | TVS_CHECKBOXES)) == (Branches | TVS_CHECKBOXES));
	Tree.ShowButtons = false;
	Tree.ShowLines = false;
	Tree.ShowRoot = false;
	CHECK(Tree.GetHandle() == Window && !(GetWindowLongPtrW(Window, GWL_STYLE) & Branches));
	Tree.SetSelectedNode(TComponentRef<TTreeNode>(Root));
	bool Veto = true;
	int Changing = 0, Changed = 0;
	Tree.GetOnCheckStateChanging().BindRuntime(*F.Form,
		[&](TComponent&, const TTreeCheckChange& C, bool& Allow)
		{
			CHECK(C.Node.Get() == &Root && C.NewState == TNodeCheckState::Checked);
			++Changing;
			Allow = !Veto;
		});
	Tree.GetOnCheckStateChanged().BindRuntime(*F.Form,
		[&](TComponent&, const TTreeCheckChange& C)
		{
			CHECK(C.Node.Get() == &Root && Root.CheckState == C.NewState);
			++Changed;
		});
	NativeSendMessage(Window, WM_KEYDOWN, VK_SPACE, 1);
	CHECK(Changing == 1 && Changed == 0 && !Root.Checked);
	Veto = false;
	NativeSendMessage(Window, WM_KEYDOWN, VK_SPACE, 1);
	CHECK(Changing == 2 && Changed == 1 && Root.Checked);
	Tree.CheckStyles = TTreeCheckStyles::Dimmed | TTreeCheckStyles::Exclusion;
	const DWORD Extended = TVS_EX_DIMMEDCHECKBOXES | TVS_EX_EXCLUSIONCHECKBOXES | TVS_EX_DOUBLEBUFFER;
	CHECK((TreeView_GetExtendedStyle(Tree.GetHandle()) & Extended) == Extended);
	Root.CheckState = TNodeCheckState::Dimmed;
	const auto RootItem = TreeView_GetRoot(Tree.GetHandle());
	CHECK((TreeView_GetItemState(Tree.GetHandle(), RootItem, TVIS_STATEIMAGEMASK) & TVIS_STATEIMAGEMASK) == INDEXTOSTATEIMAGEMASK(3));
	CHECK(Changing == 2 && Changed == 1);
	const auto ChildItem = TreeView_GetChild(Tree.GetHandle(), RootItem);
	CHECK(ChildItem && !(TreeView_GetItemState(Tree.GetHandle(), ChildItem, TVIS_STATEIMAGEMASK) & TVIS_STATEIMAGEMASK));
	Child.MakeVisible();
	CHECK((TreeView_GetItemState(Tree.GetHandle(), RootItem, TVIS_EXPANDED) & TVIS_EXPANDED) != 0);
	NMTVCUSTOMDRAW Draw{};
	Draw.nmcd.hdr = { Tree.GetHandle(), Tree.GetControlId(), NM_CUSTOMDRAW };
	const auto Paint = [&](DWORD Stage)
	{
		Draw.nmcd.dwDrawStage = Stage;
		return NativeSendMessage(F.Form->GetHandle(), WM_NOTIFY, Draw.nmcd.hdr.idFrom, reinterpret_cast<LPARAM>(&Draw));
	};
	CHECK(Paint(CDDS_PREPAINT) == CDRF_DODEFAULT);
	Root.TextColor = TRgbColor{ 12, 34, 56 };
	HIGHCONTRASTW Contrast{ sizeof(HIGHCONTRASTW) };
	CHECK(SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(Contrast), &Contrast, 0));
	if (!(Contrast.dwFlags & HCF_HIGHCONTRASTON))
	{
		CHECK(Paint(CDDS_PREPAINT) == CDRF_NOTIFYITEMDRAW);
		Draw.nmcd.dwItemSpec = reinterpret_cast<DWORD_PTR>(RootItem);
		Draw.nmcd.lItemlParam = static_cast<LPARAM>(Root.GetIdentity());
		Paint(CDDS_ITEMPREPAINT);
		CHECK(Draw.clrText == RGB(12, 34, 56));
	}
	Tree.GetOnCheckStateChanging().Clear();
	Tree.GetOnCheckStateChanged().Clear();
	const auto Catalog = TreeCatalog();
	const auto Document = CaptureForm(*F.Form).GetDocument();
	auto Loaded = LoadForm(F.Lease.Ui(), ReadForm(WriteForm(Document, Catalog), Catalog));
	const auto& Copy = dynamic_cast<TTreeView&>(Loaded.GetRoot().GetComponent(0));
	CHECK(!Copy.ShowRoot && !Copy.ShowButtons && !Copy.ShowLines && Copy.CheckBoxes && Copy.CheckStyles == Tree.CheckStyles);
	CHECK(Copy.GetRoot(0).CheckState == Root.CheckState && Copy.GetRoot(0).TextColor == Root.TextColor);
}

void TreeLabelEditing()
{
	TFixture F;
	auto& Tree = F.Add<TTreeView>();
	auto& Root = Tree.AddNode({}, L"Original");
	F.Realize();
	Tree.GetOnEdited().BindRuntime(*F.Form,
		[&](TComponent&, TTreeLabelEdit& Edit)
		{
			CHECK(Edit.Node.Get() == &Root && Edit.Text == L"draft");
			Edit.Text = L"accepted";
		});
	Tree.SetSelectedNode(TComponentRef<TTreeNode>(Root));
	NativeSendMessage(Tree.GetHandle(), WM_KEYDOWN, VK_F2, 0);
	const auto Editor = TreeView_GetEditControl(Tree.GetHandle());
	CHECK(Editor);
	NativeSendMessage(Editor, EM_SETSEL, 0, -1);
	NativeSendMessage(Editor, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"draft"));
	// A hidden tree sends a cancellation when its edit window closes.
	// Deliver the end-edit notification with the text entered in that window.
	wchar_t Draft[32]{};
	CHECK(GetWindowTextW(Editor, Draft, static_cast<int>(std::size(Draft))) == 5);
	NMTVDISPINFOW Commit{};
	Commit.hdr = { Tree.GetHandle(), Tree.GetControlId(), TVN_ENDLABELEDITW };
	Commit.item.hItem = TreeView_GetSelection(Tree.GetHandle());
	Commit.item.mask = TVIF_TEXT;
	Commit.item.pszText = Draft;
	NativeSendMessage(F.Form->GetHandle(), WM_NOTIFY, Commit.hdr.idFrom, reinterpret_cast<LPARAM>(&Commit));
	Tree.EndLabelEdit(true);
	CHECK(Root.GetText() == L"accepted");
	CHECK(Tree.BeginLabelEdit(Root));
	Tree.EndLabelEdit(true);
	Tree.GetOnEditing().BindRuntime(*F.Form,
		[](TComponent&, TTreeLabelEdit& Edit)
		{
			Edit.Allow = false;
		});
	CHECK(!Tree.BeginLabelEdit(Root) && Root.GetText() == L"accepted");
	Tree.ReadOnly = true;
	CHECK(!(GetWindowLongPtrW(Tree.GetHandle(), GWL_STYLE) & TVS_EDITLABELS));
}
