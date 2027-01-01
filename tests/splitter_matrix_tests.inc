TFormNode& SplitterNode(TFormDocument& D, std::string_view Id)
{
	for (auto& N : D.GetData().Nodes)
		if (N.Id == Id)
			return N;
	throw std::logic_error("Missing Splitter matrix node.");
}

void SplitterValue(TFormNode& N, std::string_view Key, TFormValue Value)
{
	for (auto& P : N.Properties)
		if (P.Name == Key)
		{
			P.Value = Value;
			return;
		}
	N.Properties.emplace_back(Key, Value);
}

void SplitterGraphMatrix()
{
	const auto Catalog = SplitterCatalog();
	const auto Seed = Dcl::ReadForm(DclForm_SplitterOracle::GetSource(), DclForm_SplitterOracle::MakeComponentSet()->GetCatalog());
	const auto ComponentId = [&](std::string_view Name)
	{
		const auto& Nodes = Seed.GetData().Nodes;
		const auto Found = std::ranges::find(Nodes, Name, &TFormNode::Name);
		if (Found == Nodes.end())
			throw std::logic_error("Missing named splitter fixture component.");
		return Found->Id;
	};
	const auto Root = Seed.GetData().Root, Host = ComponentId("Host"), Edge = ComponentId("Edge"), Split = ComponentId("Divider"),
			   Client = ComponentId("Client");
	unsigned Refusals = 0;
	const auto Refuse = [&](auto Change)
	{
		auto D = Seed;
		Change(D);
		CHECK(Throws<TFormError>(
			[&]
			{
				NormalizeForm(D, Catalog);
			}));
		++Refusals;
		CHECK(NormalizeForm(Seed, Catalog) == Seed);
	};
	Refuse(
		[&](auto& D)
		{
			SplitterValue(SplitterNode(D, Split), "Caption", std::string("excluded"));
		});
	for (const auto Align : { 0, 5, 6 })
		Refuse(
			[&](auto& D)
			{
				SplitterValue(SplitterNode(D, Split), "Align", std::int64_t{ Align });
			});
	Refuse(
		[&](auto& D)
		{
			SplitterValue(SplitterNode(D, Split), "EdgePane", TDocumentReference(Split));
		});
	Refuse(
		[&](auto& D)
		{
			SplitterValue(SplitterNode(D, Split), "ClientPane", TDocumentReference(Edge));
		});
	Refuse(
		[&](auto& D)
		{
			SplitterValue(SplitterNode(D, Client), "Align", std::int64_t{ 0 });
		});
	Refuse(
		[&](auto& D)
		{
			SplitterValue(SplitterNode(D, Edge), "LayoutOrder", std::int64_t{ 1 });
		});
	Refuse(
		[&](auto& D)
		{
			for (auto& O : D.GetData().ZOrder)
				if (O.Container == Host)
					O.Children = { Split, Edge, Client };
		});
	Refuse(
		[&](auto& D)
		{
			SplitterNode(D, Edge).Parent = TDocumentReference(Root);
			for (auto& O : D.GetData().ZOrder)
			{
				if (O.Container == Host)
					std::erase(O.Children, std::string(Edge));
				if (O.Container == Root)
					O.Children.emplace_back(Edge);
			}
		});
	Refuse(
		[&](auto& D)
		{
			auto Gap = SplitterNode(D, Edge);
			Gap.Id = "00000000000000000000000000000007";
			Gap.Name = "Gap";
			Gap.Components.clear();
			Gap.Events.clear();
			auto At = std::find_if(Gap.Properties.begin(), Gap.Properties.end(),
				[](const auto& P)
				{
					return P.Name == "Geometry";
				});
			auto Geometry = std::get<TChildGeometry>(std::get<TControlGeometry>(At->Value));
			Geometry.Width = 0;
			At->Value = TControlGeometry(Geometry);
			SplitterValue(Gap, "MinWidth", std::int64_t{ 0 });
			SplitterNode(D, Host).Components.push_back(Gap.Id);
			for (auto& O : D.GetData().ZOrder)
				if (O.Container == Host)
					O.Children = { Edge, Gap.Id, Split, Client };
			auto Order = D.GetData().ZOrder.front();
			Order.Container = Gap.Id;
			Order.Children.clear();
			D.GetData().ZOrder.push_back(Order);
			D.GetData().Nodes.push_back(Gap);
		});
	Refuse(
		[&](auto& D)
		{
			auto& E = SplitterNode(D, Edge);
			E.Class = "TComboBox";
			E.Components.clear();
			E.Properties.clear();
			SplitterValue(E, "Align", std::int64_t{ 1 });
			SplitterValue(SplitterNode(D, Split), "Align", std::int64_t{ 1 });
			std::erase_if(D.GetData().Nodes,
				[](const auto& N)
				{
					return N.Name == "EdgeLabel";
				});
			std::erase_if(D.GetData().ZOrder,
				[&](const auto& O)
				{
					return O.Container == Edge;
				});
		});
	for (unsigned State = 0; State < 3; ++State)
	{
		auto D = Seed;
		if (State != 1)
			SplitterValue(SplitterNode(D, Split), "EdgePane", TDocumentReference{});
		if (State != 2)
			SplitterValue(SplitterNode(D, Split), "ClientPane", TDocumentReference{});
		CHECK(NormalizeForm(D, Catalog) == D);
	}
	TFormFragment Closed;
	Closed.OwnershipRoots = { Split, Client, Edge };
	Closed.SelectionRoots = Closed.OwnershipRoots;
	Closed.VisualRoots = Closed.OwnershipRoots;
	for (const auto& N : Seed.GetData().Nodes)
		if (N.Id == Edge || N.Id == Split || N.Id == Client || N.Name == "EdgeLabel")
		{
			auto Copy = N;
			if (Copy.Name != "EdgeLabel")
			{
				Copy.Parent = {};
				SplitterValue(Copy, "TabOrder", std::int64_t{ -1 });
			}
			Closed.Nodes.push_back(Copy);
		}
	for (const auto& O : Seed.GetData().ZOrder)
		if (O.Container == Edge || O.Container == Client)
			Closed.ZOrder.push_back(O);
	CHECK(NormalizeFragment(Closed, Catalog) == Closed);
	auto Open = Closed;
	std::erase_if(Open.Nodes,
		[&](const auto& N)
		{
			return N.Id != Split;
		});
	Open.ZOrder.clear();
	Open.OwnershipRoots = { Split };
	Open.SelectionRoots = { Split };
	Open.VisualRoots = { Split };
	CHECK(Throws<TFormError>(
		[&]
		{
			NormalizeFragment(Open, Catalog);
		}));
	std::printf(
		"7M_GRAPH_MATRIX refusals=%u equal_order_visual_ties=1 zero_gap_refused=1 exact_height_axis_refused=1 unbound_partial_accepted=1 closed_fragment=1 open_fragment_refused=1 source_preserved=1\n",
		Refusals);
}

class TObservedSplitter final : public TSplitter
{
public:
	explicit TObservedSplitter(TConstructionKey Key)
		: TSplitter(Key)
	{
	}

	unsigned Begins = 0, Applies = 0;
	std::function<void()> Before;

protected:
	void BeginResize() override
	{
		++Begins;
		if (Before)
			Before();
	}

	void ApplyExtent(int Extent) override
	{
		++Applies;
		TSplitter::ApplyExtent(Extent);
	}
};

struct TSplitterFixture
{
	TUiContext Ui;
	TApplication App{ Ui };
	TNativeCallbackScope Callbacks;
	TComponentPtr<TForm> Root, Host;
	TDesignSurface* Surface = nullptr;
	TPanel* Parent = nullptr;
	TPanel* Edge = nullptr;
	TPanel* Client = nullptr;
	TObservedSplitter* Split = nullptr;
	unsigned Moved = 0;

	TSplitterFixture(TConstructionMode Mode, TAlign Align)
	{
		Callbacks.Enter(App);
		Root = MakeComponent<TForm>(TConstructionContext(Ui, Mode));
		Root->Visible = false;
		Root->SetGeometry(Dcl::TFormGeometry{ { 0, 0 }, { 500, 400 } });
		Parent = &Root->Create<TPanel>();
		Parent->Parent = Root.get();
		Parent->SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 400, 260 });
		Edge = &Root->Create<TPanel>();
		Edge->Align = Align;
		Edge->SetGeometry(Dcl::TChildGeometry{ { 17, 19 }, 150, 150 });
		Edge->MinWidth = 80;
		Edge->MinHeight = 80;
		Split = &Root->Create<TObservedSplitter>();
		Split->Align = Align;
		Client = &Root->Create<TPanel>();
		Client->Align = TAlign::Client;
		Client->MinWidth = 70;
		Client->MinHeight = 70;
		Split->SetClientPane(TComponentRef<TControl>(*Client));
		Split->SetEdgePane(TComponentRef<TControl>(*Edge));
		CHECK(!Split->GetIsResizing());
		Edge->Parent = Parent;
		Split->Parent = Parent;
		Client->Parent = Parent;
		if (Mode.GetCreationMode() == TCreationMode::Runtime)
			Split->GetOnMoved().BindRuntime(*Root,
				[&](TComponent&)
				{
					++Moved;
				});
		if (Mode.GetCreationMode() == TCreationMode::Design)
		{
			Host = MakeComponent<TForm>(TConstructionContext(Ui));
			Host->Visible = false;
			Host->SetGeometry(Dcl::TFormGeometry{ { 0, 0 }, { 640, 500 } });
			Surface = &Host->Create<TDesignSurface>();
			Surface->Parent = Host.get();
			Surface->SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 600, 460 });
			Host->Realize();
			Surface->Attach(*Root);
			Surface->RefreshView();
		}
		else
			Root->Realize();
	}

	~TSplitterFixture()
	{
		if (Surface)
			Surface->Detach();
		Root->ReleaseHandle();
	}
};

void SplitterRuntimeDesignMatrix()
{
	for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
		for (const auto Align : { TAlign::Top, TAlign::Bottom, TAlign::Left, TAlign::Right })
		{
			TSplitterFixture F(Mode, Align);
			const bool Vertical = Align == TAlign::Left || Align == TAlign::Right;
			const auto Extent = [&]
			{
				return Vertical ? F.Edge->GetNativeBounds().value().Width : F.Edge->GetNativeBounds().value().Height;
			};
			const auto Configured = [&]
			{
				return Vertical ? std::get<Dcl::TChildGeometry>(F.Edge->GetGeometry()).Width.value()
								: std::get<Dcl::TChildGeometry>(F.Edge->GetGeometry()).Height.value();
			};
			const auto Grow = Align == TAlign::Left ? VK_RIGHT : Align == TAlign::Right ? VK_LEFT : Align == TAlign::Top ? VK_DOWN : VK_UP;
			const auto Before = F.Edge->GetGeometry();
			CHECK(Extent() == 150 && !F.Parent->GetLayoutPending());
			NativeSendMessage(F.Split->GetHandle(), WM_KEYDOWN, Grow, 0);
			if (Mode.GetCreationMode() == TCreationMode::Design)
			{
				CHECK(F.Edge->GetGeometry() == Before && !F.Moved && !F.Split->Begins && !F.Split->Applies && !F.Split->GetIsResizing());
				F.Surface->RefreshView();
				CHECK(F.Edge->GetGeometry() == Before);
			}
			else
			{
				CHECK(Extent() == 151 && Configured() == 151 && F.Moved == 1 && F.Split->Begins == 1 && F.Split->Applies == 1);
				NativeSendMessage(F.Split->GetHandle(), WM_KEYDOWN, VK_HOME, 0);
				CHECK(Extent() == 80 && F.Moved == 2);
				const auto Applies = F.Split->Applies;
				NativeSendMessage(F.Split->GetHandle(), WM_KEYDOWN, VK_HOME, 0);
				CHECK(F.Split->Applies == Applies && F.Moved == 2);
			}
			const auto Retained = F.Edge->GetGeometry();
			const auto Events = F.Moved, Begins = F.Split->Begins;
			F.Parent->SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, Vertical ? 100 : 400, Vertical ? 260 : 100 });
			CHECK(F.Parent->GetLayoutStatus() == TLayoutStatus::Overflow);
			NativeSendMessage(F.Split->GetHandle(), WM_KEYDOWN, Grow, 0);
			CHECK(F.Edge->GetGeometry() == Retained && F.Moved == Events && F.Split->Begins == Begins);
			F.Parent->SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 400, 260 });
			CHECK(F.Parent->GetLayoutStatus() == TLayoutStatus::Ready);
			F.Split->SetEdgePane({});
			NativeSendMessage(F.Split->GetHandle(), WM_KEYDOWN, Grow, 0);
			CHECK(!F.Split->GetEdgePane() && F.Edge->GetGeometry() == Retained && F.Moved == Events);
			F.Split->SetEdgePane(TComponentRef<TControl>(*F.Edge));
			F.Split->SetClientPane({});
			CHECK(F.Split->GetEdgePane() && !F.Split->GetClientPane());
			F.Split->SetPanes({}, {});
			CHECK(!F.Split->GetEdgePane() && !F.Split->GetClientPane());
			CHECK(!F.App.GetLastException());
		}
	std::printf(
		"7M_MODE_DIRECTION_MATRIX modes=2 directions=4 pre_parent_refs=1 hook_event_boundary=1 no_op=1 overflow_recovery=1 explicit_partial_clear=1 hidden=1\n");
}

void SplitterSheetBoundary()
{
	for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
	{
		TUiContext Ui;
		TApplication App(Ui);
		auto Root = MakeComponent<TForm>(TConstructionContext(Ui, Mode));
		Root->Visible = false;
		Root->SetGeometry(Dcl::TFormGeometry{ { 0, 0 }, { 500, 400 } });
		auto& Pages = Root->Create<TPageControl>();
		Pages.Parent = Root.get();
		Pages.Align = TAlign::Client;
		auto& A = Pages.AddPage(L"First");
		auto& B = Pages.AddPage(L"Second");
		auto& E = B.Create<TPanel>();
		E.Parent = &B;
		E.Align = TAlign::Left;
		{
			auto Geometry = std::get<Dcl::TChildGeometry>(E.GetGeometry());
			Geometry.Width = 150;
			E.SetGeometry(Geometry);
		}
		E.MinWidth = 60;
		auto& S = B.Create<TObservedSplitter>();
		S.Parent = &B;
		auto& C = B.Create<TPanel>();
		C.Parent = &B;
		C.Align = TAlign::Client;
		C.MinWidth = 70;
		S.SetPanes(TComponentRef<TControl>(E), TComponentRef<TControl>(C));
		unsigned Moved = 0;
		if (Mode.GetCreationMode() == TCreationMode::Runtime)
			S.GetOnMoved().BindRuntime(*Root,
				[&](TComponent&)
				{
					++Moved;
				});
		TComponentPtr<TForm> Host;
		TDesignSurface* Surface = nullptr;
		if (Mode.GetCreationMode() == TCreationMode::Design)
		{
			Host = MakeComponent<TForm>(TConstructionContext(Ui));
			Host->Visible = false;
			Surface = &Host->Create<TDesignSurface>();
			Surface->Parent = Host.get();
			Surface->SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 600, 460 });
			Host->Realize();
			Surface->Attach(*Root);
			Surface->RefreshView();
		}
		else
			Root->Realize();
		CHECK(Pages.GetActivePage().Get() == &A && !(GetWindowLongPtrW(B.GetHandle(), GWL_STYLE) & WS_VISIBLE));
		NativeSendMessage(S.GetHandle(), WM_KEYDOWN, VK_RIGHT, 0);
		CHECK(std::get<Dcl::TChildGeometry>(E.GetGeometry()).Width.value() == 150 && !Moved && !S.Begins && !S.Applies);
		if (Mode.GetCreationMode() == TCreationMode::Design)
		{
			const std::array Sheet{ TComponentRef<TTabSheet>(B) };
			Detail::PreviewPages(Sheet);
		}
		else
			Pages.SetActivePage(TComponentRef<TTabSheet>(B));
		NativeSendMessage(S.GetHandle(), WM_KEYDOWN, VK_RIGHT, 0);
		CHECK(std::get<Dcl::TChildGeometry>(E.GetGeometry()).Width.value() == (Mode.GetCreationMode() == TCreationMode::Runtime ? 151 : 150));
		CHECK(Moved == (Mode.GetCreationMode() == TCreationMode::Runtime ? 1U : 0U));
		CHECK((GetWindowLongPtrW(B.GetHandle(), GWL_STYLE) & WS_VISIBLE) && !App.GetLastException());
		if (Surface)
			Surface->Detach();
		Root->ReleaseHandle();
	}
	std::printf("7M_SHEET_BOUNDARY inactive_source_refused=1 active_runtime_moves=1 active_design_inert=1 local_sheet_visibility=1\n");
}
