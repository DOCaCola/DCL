void TreeMembershipDeltas()
{
	TFixture F;
	auto& Tree = F.Add<TTreeView>();
	auto& First = Tree.AddNode({}, L"first");
	First.SetNodeOrder(-20);
	auto& Second = Tree.AddNode({}, L"second");
	CHECK(First.GetNodeOrder() == -20 && Second.GetNodeOrder() == 0);
	Second.SetNodeOrder(INT_MAX);
	auto& Third = Tree.AddNode({}, L"third");
	CHECK(Tree.GetRootCount() == 3 && &Tree.GetRoot(0) == &First && &Tree.GetRoot(1) == &Second && &Tree.GetRoot(2) == &Third &&
		First.GetNodeOrder() == 0 && Second.GetNodeOrder() == 1 && Third.GetNodeOrder() == 2);
	auto& A = Tree.AddNode(TComponentRef<TTreeNode>(First), L"A");
	A.SetNodeOrder(-10);
	auto& B = Tree.AddNode(TComponentRef<TTreeNode>(First), L"B");
	CHECK(A.GetNodeOrder() == -10 && B.GetNodeOrder() == 0);
	B.SetNodeOrder(INT_MAX);
	auto& C = Tree.AddNode(TComponentRef<TTreeNode>(First), L"C");
	CHECK(First.GetChildCount() == 3 && &First.GetChild(0) == &A && &First.GetChild(1) == &B && &First.GetChild(2) == &C && A.GetNodeOrder() == 0 &&
		B.GetNodeOrder() == 1 && C.GetNodeOrder() == 2);
	Tree.SetSelectedNode(TComponentRef<TTreeNode>(C));
	const TComponentRef<TTreeNode> Removed(A), Selected(C), Survivor(Second);
	Tree.EraseNode(A);
	CHECK(!Removed && First.GetChildCount() == 2 && &First.GetChild(0) == &B && &First.GetChild(1) == &C &&
		Tree.GetSelectedNode().GetIdentity() == Selected.GetIdentity() && Tree.GetConfiguredSelectedNode().GetIdentity() == Selected.GetIdentity());
	Tree.EraseNode(First);
	CHECK(!Selected && Survivor && Tree.GetRootCount() == 2 && &Tree.GetRoot(0) == &Second && &Tree.GetRoot(1) == &Third && !Tree.GetSelectedNode() &&
		!Tree.GetConfiguredSelectedNode());
	CHECK(!Tree.HandleAllocated() && !F.App.GetLastException() && !F.App.GetLastDeferredFailure());
	std::puts(
		"TREE_MEMBERSHIP_DELTAS negative_order=1 root_exhaustion=1 child_exhaustion=1 sibling_order=1 subtree_retirement=1 surviving_identity=1 selection_cleared=1 hidden=1");
}

struct TTreeMutationSnapshot
{
	struct TNode
	{
		TComponentId Id, Owner, Parent;
		int Order;
		std::wstring Text;
		bool Current, Configured, Member;
		std::optional<std::size_t> Image, SelectedImage;
		bool operator==(const TNode&) const = default;
	};

	std::vector<TNode> Nodes;
	TComponentId Selected, Configured, Images;
	HWND Window, RootWindow;
	bool operator==(const TTreeMutationSnapshot&) const = default;
};

TTreeMutationSnapshot TreeMutationSnapshot(TTreeView& Tree, TForm& Root)
{
	TTreeMutationSnapshot S{ {}, Tree.GetSelectedNode().GetIdentity(), Tree.GetConfiguredSelectedNode().GetIdentity(), Tree.GetImages().GetIdentity(),
		Tree.GetHandle(), Root.GetHandle() };
	for (std::size_t I = 0; I < Tree.GetComponentCount(); ++I)
		if (auto* N = dynamic_cast<TTreeNode*>(&Tree.GetComponent(I)))
			S.Nodes.push_back(
				{ N->GetIdentity(), N->GetOwner()->GetIdentity(), N->GetParentNode().GetIdentity(), N->GetNodeOrder(), std::wstring(N->GetText()),
					N->GetExpanded(), N->GetConfiguredExpanded(), N->GetTreeView().Get() == &Tree, N->GetImageIndex(), N->GetSelectedImageIndex() });
	return S;
}

void ApplyTreeFixtureImages(TImageList& Images, const TImageCollection& Data)
{
	const auto Size = Images.GetSourceSize();
	const auto Display = Images.GetDisplaySize();
	const std::array<TPropertyAssignment, 6> Patch{ { { "SourceWidth", std::int64_t{ Size.Width } }, { "SourceHeight", std::int64_t{ Size.Height } },
		{ "DisplayWidth", std::int64_t{ Display.Width } }, { "DisplayHeight", std::int64_t{ Display.Height } }, { "ColorDepth", std::int64_t{ 32 } },
		{ "Images", Data } } };
	TImageList::StaticClass().PreparePersistentValues(Patch).Apply(Images);
}

struct TTreeMutationFixture
{
	TUiContext Ui;
	TApplication App{ Ui };
	TNativeCallbackScope Callbacks;
	TComponentPtr<TForm> Root, Host;
	TDesignSurface* Surface = nullptr;
	TTreeView* Tree = nullptr;
	TTreeNode* Branch = nullptr;
	TTreeNode* Child = nullptr;
	TTreeNode* Other = nullptr;
	TImageList* Images = nullptr;
	TImageList* Replacement = nullptr;

	explicit TTreeMutationFixture(TConstructionMode Mode, bool EmptyBranch = false)
	{
		Callbacks.Enter(App);
		Root = MakeComponent<TForm>(TConstructionContext(Ui, Mode));
		Root->Visible = false;
		Root->SetGeometry(Dcl::TFormGeometry{ { 0, 0 }, { 500, 400 } });
		Tree = &Root->Create<TTreeView>();
		Tree->Parent = Root.get();
		Tree->Align = TAlign::Client;
		Branch = &Tree->AddNode({}, L"Branch");
		Child = &Tree->AddNode(EmptyBranch ? TComponentRef<TTreeNode>{} : TComponentRef<TTreeNode>(*Branch), L"Child");
		Other = &Tree->AddNode({}, L"Other");
		if (EmptyBranch)
			Branch->SetExpanded(true);
		Images = &Root->Create<TImageList>();
		Replacement = &Root->Create<TImageList>();
		const auto Collection = ImageFixture::Collection();
		const std::array Entries{ Collection.GetAsset(0), Collection.GetAsset(1) };
		for (auto* Source : { Images, Replacement })
			ApplyTreeFixtureImages(*Source, TImageCollection(Entries));
		Tree->SetImages(TComponentRef<TImageList>(*Images));
		Branch->SetImageIndex(0);
		Branch->SetSelectedImageIndex(0);
		Tree->SetSelectedNode(TComponentRef<TTreeNode>(*Child));
		if (Mode.GetCreationMode() == TCreationMode::Design)
		{
			Host = MakeComponent<TForm>(TConstructionContext(Ui));
			Host->Visible = false;
			Surface = &Host->Create<TDesignSurface>();
			Surface->Parent = Host.get();
			Surface->SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 600, 500 });
			Host->Realize();
			Surface->Attach(*Root);
			Surface->RefreshView();
		}
		else
			Root->Realize();
	}

	~TTreeMutationFixture()
	{
		if (Surface)
			Surface->Detach();
		Root->ReleaseHandle();
	}
};

struct TTreeMutationFailureObservation
{
	using A = Detail::TNativeAccessibilityTestAccess;
	inline static TTreeMutationFailureObservation* Current = nullptr;
	A::TObserver Previous;
	HWND Window;
	TCreationMode Mode;
	const char* Family;
	long Index;
	std::array<unsigned, 4> Counts{};

	TTreeMutationFailureObservation(HWND W, TCreationMode M, const char* F, long I)
		: Previous(A::Observe(Observe))
		, Window(W)
		, Mode(M)
		, Family(F)
		, Index(I)
	{
		Current = this;
	}

	~TTreeMutationFailureObservation()
	{
		A::Observe(Previous);
		Current = nullptr;
	}

	static void Observe(const A::TObservation& O) noexcept
	{
		auto& S = *Current;
		if (O.Window == S.Window)
		{
			constexpr std::array Names{ "comparison-failure", "notification-failure", "publication-failure", "setup-failure" };
			for (std::size_t I = 0; I < Names.size(); ++I)
				if (std::string_view(O.Event) == Names[I])
				{
					++S.Counts[I];
					std::printf("TREE_MUTATION_FAILURE_ROUTE mode=%d family=%s index=%ld event=%s hwnd=%p part=%llu presentation=%llu hr=%08lx\n",
						static_cast<int>(S.Mode), S.Family, S.Index, O.Event, O.Window, static_cast<unsigned long long>(O.Part),
						static_cast<unsigned long long>(O.Presentation), static_cast<unsigned long>(O.Code));
				}
		}
		if (S.Previous)
			S.Previous(O);
	}
};

TFormDocument TreeSizedDocument(unsigned Count, bool Chain)
{
	auto D = Dcl::ReadForm(DclForm_TreeOracle::GetSource(), DclForm_TreeOracle::MakeComponentSet()->GetCatalog());
	auto& Data = D.GetData();
	std::erase_if(Data.Nodes,
		[](const auto& N)
		{
			return N.Class == "TTreeNode";
		});
	auto& Tree = Data.Nodes[1];
	Tree.Components.clear();
	Tree.Events.clear();
	std::erase_if(Tree.Properties,
		[](const auto& P)
		{
			return P.Name == "SelectedNode";
		});
	Data.Nodes.reserve(Count + 2);
	Data.Nodes[1].Components.reserve(Count);
	std::string Previous;
	for (unsigned I = 0; I < Count; ++I)
	{
		TFormNode N;
		char Id[33]{};
		std::snprintf(Id, sizeof(Id), "%032llx", static_cast<unsigned long long>(100 + I));
		N.Id = Id;
		N.Class = "TTreeNode";
		N.Name = "Node" + std::to_string(I);
		if (Chain && I)
			N.Properties.emplace_back("ParentNode", TDocumentReference(Previous));
		Previous = N.Id;
		Data.Nodes[1].Components.push_back(N.Id);
		Data.Nodes.push_back(std::move(N));
	}
	return D;
}

struct TTreeLimitGraph
{
	std::vector<std::string> Ids;
	std::vector<std::string_view> Children;
	std::vector<std::array<TComponentGraphReference, 1>> Parents;
	std::array<TComponentGraphReference, 3> TreeRefs{ { { "Images", {} }, { "SelectedNode", {} }, { "ContextMenu", {} } } };
	std::vector<TComponentGraphNode> Nodes;
	std::vector<TComponentGraphIndex> Index;

	explicit TTreeLimitGraph(unsigned Count, bool Chain = false)
	{
		Ids.reserve(Count + 1);
		Children.reserve(Count);
		Parents.resize(Count);
		Nodes.reserve(Count + 1);
		Index.reserve(Count + 1);
		Ids.emplace_back("00000000000000000000000000000002");
		for (unsigned I = 0; I < Count; ++I)
		{
			char Id[33]{};
			std::snprintf(Id, sizeof(Id), "%032llx", static_cast<unsigned long long>(100 + I));
			Ids.emplace_back(Id);
		}
		for (unsigned I = 0; I < Count; ++I)
		{
			Children.emplace_back(Ids[I + 1]);
			Parents[I][0] = { "ParentNode", Chain && I ? std::optional<std::string_view>{ Ids[I] } : std::nullopt };
		}
		TComponentGraphNode Tree;
		Tree.Id = Ids[0];
		Tree.SetClass("TTreeView", &TTreeView::StaticClass());
		Tree.HasParent = true;
		Tree.Children = Children;
		Tree.Values = TTreeView::StaticClass().GetDeclaredDefaults();
		Tree.References = TreeRefs;
		Nodes.push_back(Tree);
		for (unsigned I = 0; I < Count; ++I)
		{
			TComponentGraphNode Node;
			Node.Id = Ids[I + 1];
			Node.SetClass("TTreeNode", &TTreeNode::StaticClass());
			Node.Owner = Ids[0];
			Node.Values = TTreeNode::StaticClass().GetDeclaredDefaults();
			Node.References = Parents[I];
			Nodes.push_back(Node);
		}
		for (std::size_t I = 0; I < Nodes.size(); ++I)
			Index.push_back({ Ids[I], I });
		std::sort(Index.begin(), Index.end(),
			[](const auto& A, const auto& B)
			{
				return A.Id < B.Id;
			});
	}

	void Validate()
	{
		const TComponentGraphView View{ Ids[0], Nodes, Index };
		for (const auto& N : Nodes)
			N.RequireClass("TreeLimitGraph").ValidateGraph(N, View);
	}
};

inline std::function<void()> TreeRetrieved;

void RetireTreeRetrieved()
{
	if (TreeRetrieved)
		TreeRetrieved();
}
