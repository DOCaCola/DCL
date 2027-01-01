std::string FramePathText(const std::filesystem::path& Path)
{
	const auto Utf8 = Path.generic_u8string();
	return std::string(reinterpret_cast<const char*>(Utf8.data()), Utf8.size());
}

std::filesystem::path FrameFilePath(std::string_view File)
{
	const std::u8string_view Text(reinterpret_cast<const char8_t*>(File.data()), File.size());
	return Detail::CanonicalFormPath(std::filesystem::path(Text));
}

std::string MappedId(const TFrameInstance& Frame, std::string_view Id)
{
	return Frame.InstanceIds.at(FindNode(Frame.Definition->GetData(), Id, "/frame"));
}

TFormNode FrameMember(const TFrameInstance& Frame, std::size_t Index, const TFormLimits& Limits)
{
	const auto& Source = Frame.Definition->GetData();
	TFormNode Node(Source.Nodes.at(Index));
	Node.Id = Frame.InstanceIds.at(Index);
	if (Node.Parent.Id)
		Node.Parent.Id = MappedId(Frame, *Node.Parent.Id);
	for (auto& Id : Node.Components)
		Id = MappedId(Frame, Id);
	for (auto& Property : Node.Properties)
	{
		if (auto* Panels = std::get_if<TFormStatusBarPanelCollection>(&Property.Value))
			Panels->RemapControls(
				[&](const auto& Id)
				{
					return MappedId(Frame, Id);
				});
		auto* Ref = std::get_if<TDocumentReference>(&Property.Value);
		if (Ref && Ref->Id)
			Ref->Id = MappedId(Frame, *Ref->Id);
	}
	for (auto& Event : Node.Events)
		Event.ReceiverId = MappedId(Frame, Event.ReceiverId.empty() ? Source.Root : Event.ReceiverId);
	if (Node.Frame)
	{
		for (auto& Id : Node.Frame->InstanceIds)
			Id = MappedId(Frame, Id);
	}
	if (Node.Opaque)
	{
		std::vector<std::pair<std::string, std::string>> Map;
		for (std::size_t I = 0; I < Source.Nodes.size(); ++I)
			Map.emplace_back(Source.Nodes[I].Id, Frame.InstanceIds[I]);
		Detail::TOpaqueFormAccess::RemapReferences(Node, Map, Limits);
	}
	return Node;
}

template<class V>
void SetFrameMemberValue(std::vector<V>& Values, const V& Entry)
{
	auto Previous = std::ranges::find(Values, Entry.Name, &V::Name);
	if (Previous == Values.end())
		Values.push_back(Entry);
	else
		*Previous = Entry;
}

void ExpandFrame(
	TFormDocumentData& Host, std::string_view Id, std::string_view File, std::shared_ptr<const TFormDocument> Definition, const TFormLimits& Limits)
{
	const auto& Source = Definition->GetData();
	const auto Position = FindNode(Host, Id, "/frame");
	auto& Instance = Host.Nodes[Position];
	if (Source.Nodes.empty() || Source.Nodes.front().Id != Source.Root || Source.Nodes.front().Class != "TFrame" ||
		Instance.Class != Source.Nodes.front().Class || Instance.Id == Host.Root)
		throw std::invalid_argument("Frame instance requires a TFrame definition.");
	if (Instance.Frame || !Instance.Components.empty())
		throw std::invalid_argument("Frame instance has explicit children or an existing definition.");
	Bound(Host.Nodes.size() + Source.Nodes.size() - 1, Limits.Components, "/frame");
	TFrameInstance Frame;
	Frame.File = FramePathText(FrameFilePath(File));
	Frame.Definition = std::move(Definition);
	Frame.OwnerPaths.resize(Source.Nodes.size());
	for (std::size_t I = 0; I < Source.Nodes.size(); ++I)
	{
		const auto& Node = Source.Nodes[I];
		Frame.InstanceIds.push_back(I ? Detail::FrameMemberId(Id, Node.Id) : std::string(Id));
		for (const auto& Child : Node.Components)
		{
			const auto J = FindNode(Source, Child, "/components");
			Frame.OwnerPaths[J] = (I ? Frame.OwnerPaths[I] + "." : "") + Source.Nodes[J].Name;
		}
	}
	const auto Base = FrameMember(Frame, 0, Limits);
	auto Properties = Base.Properties;
	for (const auto& P : Instance.Properties)
		SetFrameMemberValue(Properties, P);
	Instance.Properties.swap(Properties);
	auto Events = Base.Events;
	for (const auto& E : Instance.Events)
	{
		if (!E.Symbol.empty())
			SetFrameMemberValue(Events, E);
		else
			std::erase_if(Events,
				[&](const auto& Existing)
				{
					return Existing.Name == E.Name;
				});
	}
	Instance.Events.swap(Events);
	Instance.Components = Base.Components;
	Instance.Frame = Frame;
	for (std::size_t I = 1; I < Source.Nodes.size(); ++I)
	{
		auto Member = FrameMember(Frame, I, Limits);
		Member.InheritedFrom = Frame.InstanceIds.front();
		Host.Nodes.push_back(Member);
	}
	for (const auto& Original : Source.ZOrder)
	{
		auto& Order = Host.ZOrder.emplace_back(MappedId(Frame, Original.Container));
		for (const auto& Child : Original.Children)
			Order.Children.emplace_back(MappedId(Frame, Child));
	}
}

void InvalidFrameOrder(std::string_view File, std::string_view Id)
{
	Fail(E::ZOrderMismatch, std::string(File) + "/zOrder", "Inherited frame visual order", Id);
}

// Normalized documents store owners before their children.
std::map<std::string_view, std::string> FormOwnershipPaths(const TFormDocumentData& Data)
{
	std::map<std::string_view, std::string_view> Owners;
	for (const auto& Node : Data.Nodes)
		for (const auto& Id : Node.Components)
			Owners.emplace(Id, Node.Id);
	std::map<std::string_view, std::string> Paths;
	for (const auto& Node : Data.Nodes)
	{
		const auto Owner = Owners.find(Node.Id);
		Paths.emplace(Node.Id, Owner == Owners.end() || Owner->second == Data.Root ? Node.Name : Paths.at(Owner->second) + "." + Node.Name);
	}
	return Paths;
}

std::string OwnershipPath(const TFormDocumentData& Data, const TFormNode& Node)
{
	auto Path = Node.Name;
	for (auto* Member = &Node;;)
	{
		const auto Owner = std::ranges::find_if(Data.Nodes,
			[&](const auto& N)
			{
				return std::ranges::find(N.Components, Member->Id) != N.Components.end();
			});
		if (Owner == Data.Nodes.end() || Owner->Id == Data.Root)
			return Path;
		Path = Owner->Name + "." + Path;
		Member = &*Owner;
	}
}

std::string StoredParent(const TFormDocumentData& Data, const std::string& Id)
{
	const auto& Target = Data.Nodes[FindNode(Data, Id, "/parent")];
	return Target.Frame || !Target.InheritedFrom.empty() ? OwnershipPath(Data, Target) : Id;
}

void ValidateFrameStructure(const TFormDocumentData& Data)
{
	for (const auto& Node : Data.Nodes)
	{
		if (!Node.Frame || !Node.InheritedFrom.empty())
			continue;
		const auto& Frame = *Node.Frame;
		if (!Frame.Definition || Frame.File.empty())
			Fail(E::InvalidValue, "/frame", "Resolved frame definition and relative file path", Node.Name, Node.Id);
		const auto& Source = Frame.Definition->GetData();
		if (Source.Nodes.empty() || Frame.InstanceIds.size() != Source.Nodes.size() || Frame.OwnerPaths.size() != Source.Nodes.size() ||
			Frame.InstanceIds.front() != Node.Id)
			Fail(E::InvalidOwnership, Frame.File, "One instance identity per definition member", Node.Name, Node.Id);
		for (std::size_t I = 0; I < Source.Nodes.size(); ++I)
		{
			const auto& Base = Source.Nodes[I];
			const auto& Target = Data.Nodes[FindNode(Data, Frame.InstanceIds.at(I), Frame.File)];
			const auto Invalid = [&]
			{
				Fail(E::InvalidOwnership, Frame.File + "/" + Frame.OwnerPaths.at(I), "Structure inherited from the frame definition", Target.Name,
					Target.Id);
			};
			if (Base.Class != Target.Class || Base.Components.size() != Target.Components.size())
				Invalid();
			if (I &&
				(Target.Name != Base.Name || Target.InheritedFrom != Node.Id ||
					(Base.Parent.Id && Target.Parent.Id != MappedId(Frame, *Base.Parent.Id))))
				Invalid();
			for (std::size_t J = 0; J < Base.Components.size(); ++J)
				if (Target.Components[J] != MappedId(Frame, Base.Components[J]))
					Invalid();
		}
		for (const auto& Base : Source.ZOrder)
		{
			const auto Id = MappedId(Frame, Base.Container);
			const auto Order = std::ranges::find(Data.ZOrder, Id, &TFormZOrder::Container);
			if (Order == Data.ZOrder.end())
				InvalidFrameOrder(Frame.File, Id);
			std::vector<std::string> Inherited;
			for (const auto& Child : Order->Children)
			{
				if (std::ranges::find(Frame.InstanceIds, Child) != Frame.InstanceIds.end())
					Inherited.push_back(Child);
			}
			if (!std::ranges::equal(Base.Children, Inherited,
					[&](const auto& Local, const auto& Child)
					{
						return MappedId(Frame, Local) == Child;
					}))
				InvalidFrameOrder(Frame.File, Id);
		}
	}
}
