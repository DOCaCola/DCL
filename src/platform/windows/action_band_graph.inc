namespace Detail
{
	void ValidateActionManager(const TComponentGraphNode& N, const TComponentGraphView& G)
	{
		const auto List = N.GetReference("ActionList", "ActionBars");
		if (!List)
			return;
		if (G.Find(*List).RequireClass("ActionBars").IsA(TActionManager::StaticIdentity()))
			throw TComponentGraphError(TComponentGraphErrorKind::Reference, N.Id, "ActionList", "Choose an external action list.");
		for (auto Id : N.Children)
			if (G.Find(Id).RequireClass("ActionBars").IsA(TAction::StaticIdentity()))
				throw TComponentGraphError(
					TComponentGraphErrorKind::Ownership, N.Id, "ActionList", "Manager-owned actions require an empty external list reference.");
	}

	void ValidateActionClient(const TComponentGraphNode& N, const TComponentGraphView& G)
	{
		if (auto Control = N.GetReference("Control", "RibbonEditor"))
		{
			const auto& Editor = G.Find(*Control);
			const auto& Type = Editor.RequireClass("RibbonEditor");
			if ((!Type.IsA(TRibbonComboBox::StaticIdentity()) && !Type.IsA(TRibbonSpinEdit::StaticIdentity())) || !Editor.Parent ||
				G.Find(*Editor.Parent).GetReference("ActionBar", "RibbonEditor") != N.Owner)
				throw TComponentGraphError(
					TComponentGraphErrorKind::Reference, N.Id, "Control", "The editor must belong to the group displaying this action bar.");
			for (const auto& Other : G.Nodes)
				if (Other.Id != N.Id && Other.IsClassAvailable() && Other.RequireClass("RibbonEditor").IsA(TActionClientItem::StaticIdentity()) &&
					Other.GetReference("Control", "RibbonEditor") == Control)
					throw TComponentGraphError(
						TComponentGraphErrorKind::Reference, N.Id, "Control", "The editor is already assigned to an action client.");
		}
		auto A = N.GetReference("Action", "ActionClients");
		auto* P = &N;
		while (P->Owner && !P->RequireClass("ActionClients").IsA(TActionManager::StaticIdentity()))
			P = &G.Find(*P->Owner);
		if (!P->RequireClass("ActionClients").IsA(TActionManager::StaticIdentity()))
			return;
		const auto Index = std::get<std::int64_t>(N.GetValue("ImageIndex", "ActionClients"));
		const auto Images = P->GetReference("Images", "ActionClients");
		if (Index < -1 || Index > INT_MAX ||
			(Images && Index >= 0 &&
				static_cast<std::size_t>(Index) >= std::get<TImageCollection>(G.Find(*Images).GetValue("Images", "ActionClients")).GetCount()))
			throw TComponentGraphError(TComponentGraphErrorKind::Property, N.Id, "ImageIndex", "Action client image index exceeds the image list.");
		if (A && G.Find(*A).Owner != P->GetReference("ActionList", "ActionClients").value_or(P->Id))
			throw TComponentGraphError(
				TComponentGraphErrorKind::Reference, N.Id, "Action", "Client action must belong to its manager's effective action list.");
	}

	void ValidateMainActionBar(const TComponentGraphNode& N, const TComponentGraphView& G)
	{
		const auto RootOf = [&](const TComponentGraphNode& C)
		{
			auto* P = &C;
			while (P->Parent)
				P = &G.Find(*P->Parent);
			return P;
		};
		auto* F = RootOf(N);
		if (!F->RequireClass("ActionMainMenu").IsA(TForm::StaticIdentity()) || !std::get<bool>(N.GetValue("Visible", "ActionMainMenu")))
			return;
		if (F->GetReference("MainMenu", "ActionMainMenu"))
			throw TComponentGraphError(
				TComponentGraphErrorKind::Reference, F->Id, "MainMenu", "A visible ribbon or action main menu bar conflicts with MainMenu.");
		for (auto& Other : G.Nodes)
			if (Other.Id != N.Id && Other.IsClassAvailable() &&
				(Other.RequireClass("ActionMainMenu").IsA(TActionMainMenuBar::StaticIdentity()) ||
					Other.RequireClass("ActionMainMenu").IsA(TRibbon::StaticIdentity())) &&
				RootOf(Other) == F && std::get<bool>(Other.GetValue("Visible", "ActionMainMenu")))
				throw TComponentGraphError(TComponentGraphErrorKind::Property, N.Id, "Visible", "Only one active main menu bar is allowed per form.");
	}

	void ValidateDocumentMenuBar(const TComponentGraphNode& Bar, const TComponentGraphView& Graph)
	{
		ValidateMainActionBar(Bar, Graph);
		const auto* Host = &Bar;
		while (Host->Parent)
			Host = &Graph.Find(*Host->Parent);
		if (!Host->RequireClass("MDIMenus").IsA(TForm::StaticIdentity()))
			return;
		const auto Style = [](const TComponentGraphNode& Form)
		{
			return static_cast<TFormStyle>(std::get<std::int64_t>(Form.GetValue("FormStyle", "MDIMenus")));
		};
		const auto CheckChild = [&](const TComponentGraphNode& Document)
		{
			for (auto Owner = Document.Owner; Owner;)
			{
				const auto& Frame = Graph.Find(*Owner);
				if (Frame.RequireClass("MDIMenus").IsA(TForm::StaticIdentity()) && Style(Frame) == TFormStyle::MDIForm)
				{
					if ((Host == &Document && Frame.GetReference("MainMenu", "MDIMenus")) ||
						(Host == &Frame && Document.GetReference("MainMenu", "MDIMenus")))
						throw TComponentGraphError(TComponentGraphErrorKind::Reference, Document.Id, "MainMenu",
							"An MDI document and its frame must use the same kind of main menu.");
					return;
				}
				Owner = Frame.Owner;
			}
		};
		if (Style(*Host) == TFormStyle::MDIChild)
			CheckChild(*Host);
		else if (Style(*Host) == TFormStyle::MDIForm && std::get<bool>(Bar.GetValue("Visible", "MDIMenus")))
		{
			for (const auto& Document : Graph.Nodes)
				if (Document.IsClassAvailable() && Document.RequireClass("MDIMenus").IsA(TForm::StaticIdentity()) &&
					Style(Document) == TFormStyle::MDIChild)
					Graph.CheckRule(
						[&]
						{
							CheckChild(Document);
						});
		}
	}
} // namespace Detail
