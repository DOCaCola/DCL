void WriteFrameDelta(TCanonicalWriter& W, const TFormNode& Node, const TFormNode& Base, const TClassDescriptor& Type, auto& Object)
{
	std::optional<TCanonicalWriter::TContainer> Properties;
	for (const auto& P : Node.Properties)
	{
		if (P.Name == "Caption" && DerivedComboCaption(Node, Type))
			continue;
		if (Node.Frame && Base.Parent.Id == std::nullopt && W.IsDefaultTabOrder(Node, P))
			continue;
		const auto Before = std::ranges::find(Base.Properties, P.Name, &TFormProperty::Name);
		if (Before != Base.Properties.end() && SameWireValue(*Type.FindProperty(P.Name), P.Value, Before->Value))
			continue;
		W.Key(W.Section(Object, Properties, "properties"), P.Name);
		if (Before == Base.Properties.end())
			WriteProperty(W, Type, P);
		else
		{
			const auto Default = MetadataValue(Before->Value, *Type.FindProperty(P.Name), P.Name);
			WriteProperty(W, Type, P, &Default);
		}
	}
	W.EndSection(Properties);
	std::optional<TCanonicalWriter::TContainer> Events;
	std::map<std::string, std::optional<std::string>> Changed;
	for (const auto& E : Base.Events)
	{
		if (std::ranges::find(Node.Events, E.Name, &TFormEvent::Name) == Node.Events.end())
			Changed.emplace(E.Name, std::nullopt);
	}
	for (const auto& E : Node.Events)
	{
		if (std::ranges::find(Base.Events, E) == Base.Events.end())
			Changed[E.Name] = E.Symbol;
	}
	for (const auto& [Name, Symbol] : Changed)
	{
		W.Key(W.Section(Object, Events, "events"), Name);
		if (Symbol)
			W.String(*Symbol);
		else
			W.Null();
	}
	W.EndSection(Events);
}

void WriteFrameNode(TCanonicalWriter& W, const TFormDocumentData& Data, const TFormNode& Node)
{
	const auto& Frame = *Node.Frame;
	auto Object = W.Object();
	if (W.Fragment)
	{
		W.Key(Object, "id");
		W.String(Node.Id);
	}
	W.Key(Object, "class");
	W.String(Node.Class);
	W.Key(Object, "name");
	W.String(Node.Name);
	W.Key(Object, "parent");
	if (Node.Parent.Id)
		W.String(W.Fragment ? StoredParent(Data, *Node.Parent.Id) : W.Target(*Node.Parent.Id));
	else
		W.Null();
	W.Key(Object, "frame");
	W.String(FramePathText(FrameFilePath(Frame.File)));
	WriteFrameDelta(W, Node, FrameMember(Frame, 0, {}), W.Classes.PropertyClass(Data, Node), Object);
	std::optional<TCanonicalWriter::TContainer> Overrides;
	for (std::size_t I = 1; I < Frame.InstanceIds.size(); ++I)
	{
		const auto& Current = Data.Nodes[FindNode(Data, Frame.InstanceIds[I], "/overrides")];
		const auto Base = FrameMember(Frame, I, {});
		if (Current.Properties == Base.Properties && Current.Events == Base.Events)
			continue;
		W.Key(W.Section(Object, Overrides, "overrides"), Frame.OwnerPaths[I]);
		auto Entry = W.Object();
		WriteFrameDelta(W, Current, Base, W.Classes.PropertyClass(Data, Current), Entry);
		W.End(Entry);
	}
	W.EndSection(Overrides);
	W.End(Object);
}
