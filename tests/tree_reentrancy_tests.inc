struct TTreeReentrantActor
{
	HWND Window = nullptr, Tree = nullptr;
	UINT Message = 0, Notification = 0;
	UINT ExpansionAction = 0;
	unsigned Calls = 0;
	std::function<void()> Work;
	std::exception_ptr Error;

	static LRESULT CALLBACK Procedure(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& S = *reinterpret_cast<TTreeReentrantActor*>(Data);
		if (M == WM_NCDESTROY)
		{
			RemoveWindowSubclass(W, Procedure, Id);
			S.Window = nullptr;
			return DefSubclassProc(W, M, A, B);
		}
		const auto* Header = M == WM_NOTIFY ? reinterpret_cast<NMHDR*>(B) : nullptr;
		if (!S.Calls &&
			((S.Message && M == S.Message) ||
				(Header && Header->hwndFrom == S.Tree && Header->code == S.Notification &&
					(!S.ExpansionAction || reinterpret_cast<NMTREEVIEWW*>(B)->action == S.ExpansionAction))))
		{
			++S.Calls;
			if (S.Message)
			{
				const auto Result = DefSubclassProc(W, M, A, B);
				try
				{
					S.Work();
				}
				catch (...)
				{
					S.Error = std::current_exception();
				}
				return Result;
			}
			try
			{
				S.Work();
			}
			catch (...)
			{
				S.Error = std::current_exception();
			}
		}
		return DefSubclassProc(W, M, A, B);
	}

	void Install(TTreeView& Value, bool Parent)
	{
		Tree = Value.GetHandle();
		Window = Parent ? GetParent(Tree) : Tree;
		CHECK(SetWindowSubclass(Window, Procedure, 0x7E31, reinterpret_cast<DWORD_PTR>(this)));
	}

	~TTreeReentrantActor()
	{
		if (Window)
			CHECK(RemoveWindowSubclass(Window, Procedure, 0x7E31));
	}
};

void ReplaceTreeFixturePng(TImageList& Images, std::span<const std::byte> Png)
{
	if (Images.GetMode() == TCreationMode::Runtime)
	{
		Images.ReplacePng(0, Png);
		return;
	}
	const auto Previous = Images.GetImages();
	CHECK(Previous.GetCount() == 2);
	const std::array Entries{ TImageAsset(ImageFixture::Entry(Png)), Previous.GetAsset(1) };
	ApplyTreeFixtureImages(Images, TImageCollection(Entries));
}

struct TTreeAdoptionRefused
{
};

class TTreeAppendRefusal final : public TTreeView
{
public:
	explicit TTreeAppendRefusal(TConstructionKey Key)
		: TTreeView(Key)
	{
	}

	bool Refuse = false;

protected:
	void ValidatePreparedOwnedComponentAdoption(const TComponent& Component) const override
	{
		TTreeView::ValidatePreparedOwnedComponentAdoption(Component);
		if (Refuse)
			throw TTreeAdoptionRefused{};
	}
};

void TreeInitialPosition()
{
	TFixture F;
	auto& Tree = F.Add<TTreeView>();
	F.Form->Name = "Folders";
	Tree.Name = "Files";
	Tree.SetGeometry(TChildGeometry{ { 0, 0 }, 280, 108 });
	for (int I = 0; I < 6; ++I)
	{
		auto& Root = Tree.AddNode({}, L"Folder");
		Root.Name = "Folder" + std::to_string(I);
		for (int J = 0; J < 8; ++J)
			Tree.AddNode(TComponentRef<TTreeNode>(Root), L"File").Name = "File" + std::to_string(8 * I + J);
		Root.SetExpanded(true);
	}
	auto Loaded = LoadForm(F.Lease.Ui(), CaptureForm(*F.Form).GetDocument());
	Loaded.GetRoot().Realize();
	auto& Copy = *GetFormComponent<TTreeView>(Loaded.GetRoot(), "Files").Get();
	const auto Window = Copy.GetHandle();
	CHECK(TreeView_GetCount(Window) == 54 && Copy.GetRoot(5).GetExpanded());
	CHECK(!Copy.GetSelectedNode() && !TreeView_GetSelection(Window));
	CHECK(TreeView_GetRoot(Window) && TreeView_GetFirstVisible(Window) == TreeView_GetRoot(Window));
}

void TreeLazyExpansion()
{
	TFixture F;
	auto& Tree = F.Add<TTreeView>();
	auto& Root = Tree.AddNode({}, L"On demand");
	const TComponentRef<TTreeNode> Branch(Root);
	Root.HasChildren = true;
	auto& Other = Tree.AddNode({}, L"Removed on expansion");
	const TComponentRef<TTreeNode> Removed(Other);
	Tree.SetSelectedNode(Branch);
	unsigned Requests = 0, Changes = 0;
	Tree.GetOnExpanding().BindRuntime(*F.Form,
		[&](TComponent& Sender, TTreeExpansion& E)
		{
			CHECK(&Sender == &Tree && E.Allow && E.Node && !E.Node.Get()->GetExpanded());
			if (E.Node.Get() == Removed.Get())
			{
				Tree.EraseNode(*E.Node.Get());
				return;
			}
			CHECK(E.Node.Get() == &Root);
			++Requests;
			if (Requests == 1 || Requests == 3)
				E.Allow = false;
			else if (!Root.GetChildCount())
				Tree.AddNode(Branch, L"Loaded");
		});
	Root.GetOnExpandedChange().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Changes;
		});
	F.Realize();
	const auto Window = Tree.GetHandle();
	const auto Handle = TreeView_GetRoot(Window);
	const auto Right = [&]
	{
		NativeSendMessage(Window, WM_KEYDOWN, VK_RIGHT, 0);
	};
	CHECK(Root.HasChildren && !Root.GetChildCount() && !Other.HasChildren);
	Right();
	CHECK(Requests == 1 && Changes == 0 && !Root.GetExpanded() && !Root.GetChildCount());
	Right();
	CHECK(Requests == 2 && Changes == 1 && Root.GetExpanded() && Root.GetChildCount() == 1);
	CHECK(TreeView_GetItemState(Window, Handle, TVIS_EXPANDEDONCE) & TVIS_EXPANDEDONCE);
	NativeSendMessage(Window, WM_KEYDOWN, VK_LEFT, 0);
	CHECK(!Root.GetExpanded() && Changes == 2 && Requests == 2);
	const auto Expand = [&]
	{
		NativeSendMessage(Window, TVM_EXPAND, TVE_EXPAND, reinterpret_cast<LPARAM>(Handle));
	};
	Expand();
	CHECK(Requests == 3 && !Root.GetExpanded() && Changes == 2);
	Expand();
	CHECK(Requests == 4 && Changes == 3 && Root.GetExpanded() && Root.GetChildCount() == 1);
	CHECK(!Root.GetConfiguredExpanded() && !std::get<bool>(TTreeNode::StaticClass().FindProperty("Expanded")->Get(Root)));
	Root.HasChildren = false;
	CHECK(Root.HasChildren && !std::get<bool>(TTreeNode::StaticClass().FindProperty("HasChildren")->Get(Root)));
	Other.HasChildren = true;
	Tree.SetSelectedNode(Removed);
	Right();
	CHECK(!Removed && Tree.GetRootCount() == 1 && TreeView_GetCount(Window) == 2 && !F.App.GetLastException());
}

void TreeAppendReservationReentrancy()
{
	for (const bool Children : { false, true })
	{
		TFixture F;
		auto& Tree = F.Add<TTreeAppendRefusal>();
		auto& Root = Tree.AddNode({}, L"Root");
		const auto Parent = Children ? TComponentRef<TTreeNode>(Root) : TComponentRef<TTreeNode>{};
		auto& Moved = Children ? Tree.AddNode(Parent, L"A") : Root;
		Tree.AddNode(Parent, L"B");
		F.Realize();
		const auto Count = Tree.GetComponentCount();
		bool Refused = false;
		TTreeReentrantActor Actor;
		Actor.Message = TVM_INSERTITEMW;
		Actor.Work = [&]
		{
			Tree.Refuse = true;
			try
			{
				Tree.AddNode(Parent, L"Unpublished");
			}
			catch (const TTreeAdoptionRefused&)
			{
				Refused = true;
			}
			Tree.Refuse = false;
		};
		Actor.Install(Tree, false);
		Tree.MoveNode(Moved, Parent, 1);
		if (Actor.Error)
			std::rethrow_exception(Actor.Error);
		CHECK(Actor.Calls == 1 && Refused && Tree.GetComponentCount() == Count &&
			NativeSendMessage(Tree.GetHandle(), TVM_GETCOUNT, 0, 0) == static_cast<LRESULT>(Count) && !F.App.GetLastException() &&
			!F.App.GetLastDeferredFailure());
		CHECK(Children ? Root.GetChildCount() == 2 : Tree.GetRootCount() == 2);
		std::printf(
			"TREE_APPEND_RESERVATION_REENTRANCY children=%d refused_after_prepare=1 native_projection_current=1 membership_unchanged=1\n", Children);
	}
}
