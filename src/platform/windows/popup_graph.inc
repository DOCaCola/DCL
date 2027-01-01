namespace Detail
{
	const TComponentGraphNode* MenuGraphForm(const TComponentGraphNode& N, const TComponentGraphView& G)
	{
		const auto* Node = &N;
		while (Node->Owner)
			Node = &G.Find(*Node->Owner);
		return Node->RequireClass("PopupGraph").IsA(TForm::StaticIdentity()) ? Node : nullptr;
	}

	const TComponentGraphNode* PopupDocument(const TComponentGraphNode& Node, const TComponentGraphView& Graph)
	{
		for (auto* Owner = &Node; Owner; Owner = Owner->Owner ? &Graph.Find(*Owner->Owner) : nullptr)
		{
			const auto& Class = Owner->RequireClass("PopupGraph");
			if (Class.IsA(TForm::StaticIdentity()) || Class.IsA(TFrame::StaticIdentity()))
				return Owner;
		}
		return nullptr;
	}

	const TComponentGraphNode* PopupVisualRoot(const TComponentGraphNode* Node, const TComponentGraphView& Graph)
	{
		while (Node && Node->Parent)
			Node = &Graph.Find(*Node->Parent);
		return Node;
	}

	bool FrameActionInGraph(const TComponentGraphNode& Action, const TComponentGraphNode& Root, const TComponentGraphView& Graph)
	{
		const auto* Document = PopupDocument(Action, Graph);
		return Document && Document->RequireClass("PopupGraph").IsA(TFrame::StaticIdentity()) && PopupVisualRoot(Document, Graph) == &Root;
	}

	void ValidatePopupConsumerGraph(
		const TComponentGraphNode& N, const TComponentGraphView& G, std::string_view Field, const TComponentGraphNode* VisualNode)
	{
		if (!N.RequireClass("PopupGraph").FindProperty(Field))
			return;
		const auto Target = N.GetReference(Field, "PopupGraph");
		if (!Target || !G.Root)
			return;
		const auto& Popup = G.Find(*Target);
		const auto& Root = G.Find(*G.Root);
		const auto* Document = PopupDocument(Popup, G);
		if (!Document || !PopupDocument(N, G) || !PopupDocument(Root, G))
			throw TComponentGraphError(TComponentGraphErrorKind::Reference, N.Id, Field, "Popup consumers require a form or frame document.");
		if (VisualNode && VisualNode->Parent && PopupVisualRoot(VisualNode, G) != &Root)
			throw TComponentGraphError(
				TComponentGraphErrorKind::Reference, N.Id, Field, "Parented popup consumers require their document's visual root.");
		const auto FormList =
			Root.RequireClass("PopupGraph").IsA(TForm::StaticIdentity()) ? Root.GetReference("ActionList", "PopupGraph") : std::nullopt;
		const auto Visit = [&](auto&& Self, const TComponentGraphNode& Owner) -> void
		{
			for (const auto Id : Owner.Children)
			{
				const auto& Item = G.Find(Id);
				if (Item.IsClassAvailable())
				{
					if (const auto Action = Item.GetReference("Action", "PopupGraph"))
					{
						const auto& Target = G.Find(*Action);
						const auto* ActionDocument = PopupDocument(Target, G);
						if (Target.Owner != FormList && ActionDocument != Document && !FrameActionInGraph(Target, Root, G))
							throw TComponentGraphError(TComponentGraphErrorKind::Reference, Item.Id, "Action",
								"Popup action is outside the menu document and the consuming form's action scope.");
					}
				}
				else
					G.Defer(Item, "PopupActions");
				Self(Self, Item);
			}
		};
		Visit(Visit, Popup);
	}

	void ValidateControlGraph(const TComponentGraphNode& N, const TComponentGraphView& G)
	{
		for (const auto [MinName, MaxName] : { std::pair{ "MinWidth", "MaxWidth" }, std::pair{ "MinHeight", "MaxHeight" } })
		{
			const auto Min = std::ranges::find(N.Values, MinName, &TPropertyAssignment::Name);
			const auto Max = std::ranges::find(N.Values, MaxName, &TPropertyAssignment::Name);
			if (Min != N.Values.end() && Max != N.Values.end())
			{
				const auto Limit = std::get<std::int64_t>(Max->Value);
				if (Limit && std::get<std::int64_t>(Min->Value) > Limit)
					throw TComponentGraphError(TComponentGraphErrorKind::Property, N.Id, MaxName, "Maximum size must admit the minimum.");
			}
		}
		ValidatePopupConsumerGraph(N, G, "ContextMenu", &N);
		for (const auto Field : { "DropDownMenu", "LeftButtonDropDownMenu", "RightButtonDropDownMenu" })
			ValidatePopupConsumerGraph(N, G, Field, &N);
	}
}
