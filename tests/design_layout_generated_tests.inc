void LayoutOracle()
{
	const std::array Types{ &TComponent::StaticClass(), &TForm::StaticClass(), &TPanel::StaticClass(), &TButton::StaticClass(),
		&TLabel::StaticClass(), &TTextEdit::StaticClass(), &TComboBox::StaticClass(), &TListBox::StaticClass(), &TCheckBox::StaticClass(),
		&TGroupBox::StaticClass(), &TRadioButton::StaticClass(), &TRadioGroup::StaticClass(), &TActionList::StaticClass(), &TAction::StaticClass(),
		&TMainMenu::StaticClass(), &TContextMenu::StaticClass(), &TMenuItem::StaticClass(), &TImageList::StaticClass(), &TToolBar::StaticClass(),
		&TToolBarButton::StaticClass(), &TStatusBar::StaticClass() };
	const TFormClassCatalog Catalog(Types);
	auto Document = Dcl::ReadForm(DclForm_GeneratedExample::GetSource(), DclForm_GeneratedExample::MakeComponentSet()->GetCatalog());
	auto& Data = Document.GetData();
	const auto RootId = Data.Root;
	const auto Set = [](TFormNode& Node, std::string_view Name, TFormValue Value)
	{
		const auto At = std::find_if(Node.Properties.begin(), Node.Properties.end(),
			[&](const auto& P)
			{
				return P.Name == Name;
			});
		if (At == Node.Properties.end())
			Node.Properties.emplace_back(Name, Value);
		else
			At->Value = Value;
	};
	const std::string PaneId = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
	TFormNode Pane;
	Pane.Id = PaneId;
	Pane.Class = "TPanel";
	Pane.Name = "LayoutPane";
	Pane.HasParent = true;
	Pane.Parent = TDocumentReference(RootId);
	Pane.Properties = { { "Align", std::int64_t{ 5 } }, { "MinWidth", std::int64_t{ 280 } }, { "MinHeight", std::int64_t{ 220 } } };
	std::vector<std::string> Nested;
	for (auto& Node : Data.Nodes)
	{
		if (Node.Id == RootId)
		{
			Set(Node, "Visible", false);
			const auto At = std::find_if(Node.Properties.begin(), Node.Properties.end(),
				[](const auto& P)
				{
					return P.Name == "Geometry";
				});
			auto Geometry = std::get<TFormGeometry>(std::get<TControlGeometry>(At->Value));
			Geometry.ClientSize = { 760, 540 };
			Set(Node, "Geometry", TControlGeometry(Geometry));
			Node.Components.push_back(PaneId);
			continue;
		}
		if (Node.Class == "TButton" || Node.Class == "TTextEdit" || Node.Class == "TComboBox" || Node.Class == "TListBox" || Node.Class == "TLabel")
		{
			Node.Parent = TDocumentReference(PaneId);
			Nested.push_back(Node.Id);
			const int Align = Node.Class == "TButton" ? 3
				: Node.Class == "TTextEdit"           ? 1
				: Node.Class == "TComboBox"           ? 2
				: Node.Class == "TLabel"              ? 4
													  : 5;
			Set(Node, "Align", static_cast<std::int64_t>(Align));
			Set(Node, "LayoutOrder", std::int64_t{ -2 });
			Set(Node, "MinWidth", std::int64_t{ 30 });
			if (Node.Class != "TComboBox")
				Set(Node, "MinHeight", std::int64_t{ 28 });
			const auto At = std::find_if(Node.Properties.begin(), Node.Properties.end(),
				[](const auto& P)
				{
					return P.Name == "Geometry";
				});
			auto Geometry = std::get<TChildGeometry>(std::get<TControlGeometry>(At->Value));
			Geometry.Width = 80;
			if (Geometry.Height)
				Geometry.Height = 34;
			Set(Node, "Geometry", TControlGeometry(Geometry));
		}
	}
	Data.Nodes.push_back(Pane);
	for (auto& Order : Data.ZOrder)
		if (Order.Container == RootId)
		{
			std::erase_if(Order.Children,
				[&](const auto& Id)
				{
					return std::find(Nested.begin(), Nested.end(), Id) != Nested.end();
				});
			Order.Children.push_back(PaneId);
		}
	Data.ZOrder.emplace_back(PaneId).Children = Nested;
	for (auto& Node : Data.Nodes)
		Node.Events.clear(); // Common geometry oracle has no user callback bindings in any mode.
	Document = NormalizeForm(Document, Catalog);
	const auto Canonical = WriteForm(Document, Catalog);
	Document = ReadForm(Canonical, Catalog);
	CHECK(WriteForm(Document, Catalog) == Canonical);

	struct TReceipt
	{
		std::string Id;
		Dcl::TControlGeometry Configured;
		TPixelBounds Assigned;
		SIZE Client;
	};

	std::vector<TReceipt> Baseline;
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	const auto Adapter = DclForm_GeneratedExample::MakeAdapter<GeneratedExample::TMainForm>();
	for (unsigned Kind = 0; Kind < 3; ++Kind)
	{
		TFormLoadOptions Options;
		Options.Components = Dcl::GetBuiltinFormComponents();
		if (Kind == 1)
			Options.RuntimeAdapter = &Adapter;
		if (Kind == 2)
			Options.Mode = TConstructionMode::Design();
		auto Loaded = LoadForm(Ui, Canonical, Options);
		auto Shell = MakeComponent<TForm>(TConstructionContext(Ui));
		Shell->Visible = false;
		auto& Surface = Shell->Create<TDesignSurface>();
		Surface.Parent = Shell.get();
		Surface.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 900, 650 });
		if (Kind == 2)
		{
			Shell->Realize();
			Surface.Attach(Loaded.GetRoot());
			Surface.RefreshView();
		}
		else
			Loaded.GetRoot().Realize();
		unsigned Index = 0;
		for (const auto& Node : Document.GetData().Nodes)
			if (Node.HasParent)
			{
				auto& C = *Loaded.GetReference<TWinControl>(Node.Id).Get();
				RECT Client{}, Outer{};
				CHECK(GetClientRect(C.GetHandle(), &Client) && GetWindowRect(C.GetHandle(), &Outer));
				if (C.GetParent())
				{
					SetLastError(0);
					CHECK(MapWindowPoints(HWND_DESKTOP, C.GetParent()->GetHandle(), reinterpret_cast<POINT*>(&Outer), 2) || !GetLastError());
				}
				const TPixelBounds Native{ Outer.left, Outer.top, Outer.right - Outer.left, Outer.bottom - Outer.top };
				auto Assigned = C.GetNativeBounds().value();
				if (Node.Id == RootId)
				{
					Assigned.Left = 0;
					Assigned.Top = 0;
				} // Native root placement/view origin is not a child assignment.
				TReceipt Current{ Node.Id, C.GetGeometry(), Assigned, { Client.right, Client.bottom } };
				if (C.GetParent())
					CHECK(Native == Assigned);
				if (Kind == 0)
					Baseline.push_back(Current);
				else
				{
					const auto& Prior = Baseline[Index];
					const bool Equal = Prior.Configured == Current.Configured && Prior.Assigned == Current.Assigned &&
						Prior.Client.cx == Current.Client.cx && Prior.Client.cy == Current.Client.cy;
					if (!Equal)
						std::printf(
							"7K_ORACLE_FAILURE kind=%u id=%s actual=%d,%d,%d,%d client=%ld,%ld expected=%d,%d,%d,%d expected_client=%ld,%ld\n", Kind,
							Node.Id.c_str(), Assigned.Left, Assigned.Top, Assigned.Width, Assigned.Height, Client.right, Client.bottom,
							Prior.Assigned.Left, Prior.Assigned.Top, Prior.Assigned.Width, Prior.Assigned.Height, Prior.Client.cx, Prior.Client.cy);
					CHECK(Equal);
					if (!Equal)
						throw TScenarioFailure{};
				}
				++Index;
			}
		if (Kind < 2)
			CHECK(CaptureForm(Loaded).GetDocument() == Document);
		if (Kind == 2)
			Surface.Detach();
		else
			Loaded.GetRoot().ReleaseHandle();
		CHECK(Loaded.GetSource() == Document && !App.GetLastException());
		std::printf("7K_ORACLE kind=%u controls=%u exact_client_and_assigned=1 configured_capture=1 mainmenu=1 nested=1\n", Kind, Index);
	}
}
