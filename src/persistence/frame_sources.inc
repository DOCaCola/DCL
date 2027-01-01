bool TFrameInstance::operator==(const TFrameInstance& Other) const
{
	return File == Other.File && InstanceIds == Other.InstanceIds &&
		(Definition == Other.Definition || (Definition && Other.Definition && *Definition == *Other.Definition));
}

std::optional<TFormNode> InheritedFrameValues(const TFormDocumentData& Data, const TFormNode& Node)
{
	const auto& Owner = Node.InheritedFrom.empty() ? Node : Data.Nodes[FindNode(Data, Node.InheritedFrom, "/frame")];
	if (!Owner.Frame)
		return {};
	const auto& Frame = *Owner.Frame;
	const auto At = std::ranges::find(Frame.InstanceIds, Node.Id);
	if (At == Frame.InstanceIds.end())
		throw std::logic_error("Frame member has no source identity.");
	return FrameMember(Frame, static_cast<std::size_t>(At - Frame.InstanceIds.begin()), {});
}

void ApplyFrameDefinition(TFormDocument& Host, std::string_view Id, std::string_view File, const TFormDocument& Definition, const TFormLimits& Limits)
{
	auto Candidate = Host;
	auto& Data = Candidate.GetData();
	std::erase_if(Data.ZOrder,
		[&](const auto& Order)
		{
			return Order.Container == Id && Order.Children.empty();
		});
	ExpandFrame(Data, Id, File, std::make_shared<const TFormDocument>(Definition), Limits);
	Host = std::move(Candidate);
}

namespace
{
	std::filesystem::path FrameRelativePath(std::string_view File)
	{
		auto Path = FrameFilePath(File);
		if (Path.empty() || Path.has_root_path() || Path.filename().empty())
			throw std::invalid_argument("A frame reference requires a relative file path.");
		return Path.lexically_normal();
	}

	void ReadFrameProperties(TFormNode& Target, const TClassDescriptor& Type, const TRaw& Props, const TFormLimits& Limits)
	{
		Kind(Props, RKind::Object);
		if (!Find(Props, "Caption") && (Find(Props, "SelectedIndex") || Find(Props, "Items")) &&
			std::ranges::any_of(Type.GetEffectiveGroups(),
				[](const auto* G)
				{
					return G->GetName() == "ComboData";
				}))
			std::erase_if(Target.Properties,
				[](const auto& P)
				{
					return P.Name == "Caption";
				});
		for (const auto& P : Props.Children)
		{
			const auto* Descriptor = Type.FindProperty(P->Key);
			if (!Descriptor)
				Fail(E::UnknownProperty, P->Path, "Existing frame property", P->Key, Target.Id);
			if (Descriptor->IsReadOnly() || Descriptor->GetRole() != TPropertyRole::PersistentValue)
				Fail(E::ForbiddenProperty, P->Path, "Writable persistent frame property", P->Key, Target.Id);
			const auto Before = std::ranges::find(Target.Properties, P->Key, &TFormProperty::Name);
			const auto Default = Before == Target.Properties.end() ? *Type.FindDefault(P->Key) : MetadataValue(Before->Value, *Descriptor, P->Path);
			SetFrameMemberValue(Target.Properties, TFormProperty(P->Key, RawProperty(*P, Descriptor, &Default, Limits)));
		}
	}

	void ApplyFrameOverrides(
		TFormDocumentData& Data, const TFrameInstance& Frame, const TRaw& Overrides, const TFormClassCatalog& Catalog, const TFormLimits& Limits)
	{
		Kind(Overrides, RKind::Object);
		for (const auto& Item : Overrides.Children)
		{
			Kind(*Item, RKind::Object);
			Fields(*Item, { "properties", "events" });
			const auto At = std::ranges::find(Frame.OwnerPaths, Item->Key);
			if (At == Frame.OwnerPaths.end() || At == Frame.OwnerPaths.begin())
				Fail(E::InvalidName, Item->Path, "Existing ownership path inside the frame", Item->Key);
			auto& Target = Data.Nodes[FindNode(Data, Frame.InstanceIds[At - Frame.OwnerPaths.begin()], Item->Path)];
			const auto& Type = Catalog.PropertyClass(Data, Target);
			if (const auto* Props = Find(*Item, "properties"))
				ReadFrameProperties(Target, Type, *Props, Limits);
			if (const auto* Events = Find(*Item, "events"))
			{
				Kind(*Events, RKind::Object);
				for (const auto& Event : Events->Children)
				{
					if (!Type.FindEvent(Event->Key))
						Fail(E::UnknownEvent, Event->Path, "Existing frame event", Event->Key, Target.Id);
					if (Event->Kind == RKind::Null)
						std::erase_if(Target.Events,
							[&](const auto& E)
							{
								return E.Name == Event->Key;
							});
					else
					{
						Kind(*Event, RKind::String);
						SetFrameMemberValue(Target.Events, TFormEvent(Event->Key, Event->String));
					}
				}
			}
		}
	}

	void RestoreImplicitOrder(TFormDocumentData& Data, std::span<const std::string> Roots, const TFormClassCatalog& Catalog)
	{
		std::map<std::string_view, const TFormNode*> Nodes;
		std::set<std::string_view> Explicit;
		for (const auto& Node : Data.Nodes)
			Nodes.emplace(Node.Id, &Node);
		for (const auto& Order : Data.ZOrder)
			Explicit.insert(Order.Container);
		std::map<std::string_view, std::vector<std::string>> Implicit;
		const auto Visit = [&](auto&& Self, const TFormNode& Node) -> void
		{
			if (Node.Parent.Id && !Explicit.contains(*Node.Parent.Id))
				Implicit[*Node.Parent.Id].push_back(Node.Id);
			const auto* Type = Catalog.Find(Node.Class);
			if (((Node.Id == Data.Root && Node.Class != "TDataModule") || (Type && Type->GetVisualCapabilities().AcceptsChildren)) &&
				!Explicit.contains(Node.Id))
				Implicit.try_emplace(Node.Id);
			for (const auto& Child : Node.Components)
				Self(Self, *Nodes.at(Child));
		};
		for (const auto& Id : Roots)
			Visit(Visit, *Nodes.at(Id));
		for (auto& [Id, Children] : Implicit)
			Data.ZOrder.emplace_back(Id).Children = std::move(Children);
	}

	class TFrameSourceLoader
	{
	public:
		const TFrameSourceReader& Reader;
		const TFormClassCatalog& Catalog;
		const TFormLimits& Limits;
		TFormDocumentPolicy Policy;
		std::vector<std::filesystem::path> Stack;
		std::map<std::filesystem::path, std::shared_ptr<const TFormDocument>> Loaded;

		std::shared_ptr<const TFormDocument> FrameDefinition(const std::filesystem::path& Full, const TRaw& Site)
		{
			if (std::ranges::any_of(Stack,
					[&](const auto& Ancestor)
					{
						return CompareStringOrdinal(Ancestor.c_str(), -1, Full.c_str(), -1, TRUE) == CSTR_EQUAL;
					}))
				throw std::invalid_argument("Frame cycle at " + FramePathText(Full));
			Bound(Stack.size() + 1, Limits.OwnershipDepth, Site.Path);
			auto& Definition = Loaded[Full];
			if (!Definition)
			{
				if (!Reader)
					throw std::invalid_argument("No frame source is available.");
				Definition = std::make_shared<const TFormDocument>(Read(Reader(Full), Full));
			}
			return Definition;
		}

		void ResolveNames(TRaw& Source, const std::filesystem::path& Host)
		{
			struct TEntry
			{
				std::string Id, Name, Location;
				bool Frame, Inherited;
			};

			std::map<std::string, TEntry> Names;
			std::vector<TRaw*> Nodes;
			const auto Insert = [&](std::string Name, std::string Id, const std::string& Location, bool Frame, bool Inherited)
			{
				Bound(Names.size() + 1, Limits.Components, Location);
				auto [At, Added] = Names.try_emplace(FoldName(Name), TEntry{ Id, Name, Location, Frame, Inherited });
				if (!Added)
					Fail(E::DuplicateName, Location, "Ownership path distinct from " + At->second.Location, Name);
			};
			const auto Index = [&](auto&& Self, TRaw& Node, const std::string& Prefix) -> void
			{
				Kind(Node, RKind::Object);
				const auto& Name = Required(Node, "name");
				Kind(Name, RKind::String);
				if (Name.String.empty())
					Fail(E::InvalidName, Name.Path, "Nonempty component name");
				try
				{
					TComponent::ValidateName(Name.String);
				}
				catch (const std::invalid_argument&)
				{
					Fail(E::InvalidName, Name.Path, "Component identifier", Name.String);
				}
				const bool Root = Nodes.empty();
				Nodes.push_back(&Node);
				Bound(Nodes.size(), Limits.Components, Node.Path);
				char Buffer[32];
				const auto End = std::to_chars(Buffer, Buffer + sizeof(Buffer), Nodes.size(), 16).ptr;
				Node.LocalId.assign(sizeof(Buffer) - (End - Buffer), '0');
				Node.LocalId.append(Buffer, End);
				const auto Qualified = Prefix.empty() ? Name.String : Prefix + "." + Name.String;
				const auto* Frame = Find(Node, "frame");
				Insert(Qualified, Node.LocalId, Name.Path, Frame != nullptr, false);
				if (Frame)
				{
					Kind(*Frame, RKind::String);
					try
					{
						const auto Full = (Host.parent_path() / FrameRelativePath(Frame->String)).lexically_normal();
						const auto Definition = FrameDefinition(Full, *Frame);
						const auto& Data = Definition->GetData();
						const auto Paths = FormOwnershipPaths(Data);
						for (const auto& Member : Data.Nodes)
						{
							if (Member.Id == Data.Root)
								continue;
							const auto Path = Qualified + "." + Paths.at(Member.Id);
							Insert(Path, Detail::FrameMemberId(Node.LocalId, Member.Id), Frame->Path, Member.Frame.has_value(), true);
						}
					}
					catch (const std::bad_alloc&)
					{
						throw;
					}
					catch (const std::exception& Error)
					{
						Fail(E::InvalidValue, FramePathText(Host) + " -> " + Frame->String + Frame->Path, "Readable acyclic frame definition",
							Error.what(), Node.LocalId, std::current_exception());
					}
				}
				const auto& Children = Required(Node, "components");
				Kind(Children, RKind::Array);
				for (const auto& Child : Children.Children)
					Self(Self, *Child, Root ? "" : Qualified);
			};
			Index(Index, Required(Source, "root"), {});
			const auto Resolve = [&](const std::string& Name, const std::string& Location, E Error) -> const TEntry&
			{
				const auto At = Names.find(FoldName(Name));
				if (At != Names.end())
					return At->second;
				auto Path = FramePathText(Host);
				for (const auto* Node : Nodes)
				{
					if (const auto* Frame = Find(*Node, "frame"); Frame && Name.starts_with(Required(*Node, "name").String + "."))
						Path += " -> " + Frame->String;
				}
				Fail(Error, Path + Location + (Path == FramePathText(Host) ? "" : "/" + Name), "Existing ownership path", Name);
			};
			const auto References = [&](auto&& Self, TRaw& Value) -> void
			{
				if (Value.Kind == RKind::Object && Find(Value, "$ref") && Find(Value, "module"))
					return;
				if (Value.Key == "$ref")
				{
					Kind(Value, RKind::String);
					Value.OriginalReference = std::move(Value.String);
					Value.String = Resolve(Value.OriginalReference, Value.Path, E::UnresolvedReference).Id;
				}
				else
					for (const auto& Child : Value.Children)
						Self(Self, *Child);
			};
			for (auto* Node : Nodes)
			{
				if (auto* Parent = Find(*Node, "parent"); Parent && Parent->Kind == RKind::String)
				{
					const auto& Target = Resolve(Parent->String, Parent->Path, E::InvalidParent);
					Parent->String = Target.Inherited ? Target.Name : Target.Id;
				}
				References(References, Required(*Node, "properties"));
				if (auto* Overrides = Find(*Node, "overrides"))
				{
					for (const auto& Entry : Overrides->Children)
						if (auto* P = Find(*Entry, "properties"))
							References(References, *P);
				}
			}
			for (const auto& Order : Required(Source, "zOrder").Children)
			{
				const auto& Container = Resolve(Order->Key, Order->Path, E::ZOrderMismatch);
				Order->Key = Container.Frame || Container.Inherited ? Container.Name : Container.Id;
				for (const auto& Child : Order->Children)
				{
					Kind(*Child, RKind::String);
					const auto& Target = Resolve(Child->String, Child->Path, E::ZOrderMismatch);
					Child->String = Target.Inherited ? Target.Name : Target.Id;
				}
			}
		}

		TFormDocument Read(std::string_view Bytes, const std::filesystem::path& Path)
		{
			Stack.push_back(Path);

			struct TPop
			{
				std::vector<std::filesystem::path>& Stack;

				~TPop()
				{
					Stack.pop_back();
				}
			} Pop{ Stack };

			const auto Raw = ParseJson(Bytes, Limits);
			const auto& Version = Required(*Raw, "version");
			Kind(Version, RKind::Integer);
			if (Version.Integer != TFormDocumentData::CurrentVersion)
				Fail(E::UnsupportedVersion, Version.Path, "Version 10", std::to_string(Version.Integer));
			ResolveNames(*Raw, Path);
			auto Document = Model(*Raw, Catalog, Limits, Policy, Bytes);
			auto& Data = Document.GetData();
			ExpandNodes({ &Required(*Raw, "root") }, Data, Path, false);
			RestoreImplicitOrder(Data, std::span(&Data.Root, 1), Catalog);
			return NormalizeWithContext(Document, Catalog, Limits, nullptr, Policy);
		}

		void ExpandNodes(std::vector<const TRaw*> Nodes, TFormDocumentData& Data, const std::filesystem::path& Path, bool Clipboard)
		{
			const auto OriginalCount = Data.Nodes.size();
			const auto OriginalOrders = Data.ZOrder.size();
			for (std::size_t I = 0; I < Nodes.size(); ++I)
			{
				const auto& Node = *Nodes[I];
				for (const auto& Child : Required(Node, "components").Children)
					Nodes.push_back(Child.get());
				const auto* Frame = Find(Node, "frame");
				const auto* Overrides = Find(Node, "overrides");
				if (!Frame)
				{
					if (Overrides)
						Fail(E::UnknownField, Overrides->Path, "Overrides require a frame reference");
					continue;
				}
				Kind(*Frame, RKind::String);
				const auto& Id = Clipboard ? Required(Node, "id").String : Node.LocalId;
				try
				{
					const auto Encoded = FrameFilePath(Frame->String);
					if (Clipboard && !Encoded.is_absolute())
						throw std::invalid_argument("Clipboard frame requires an absolute source path.");
					const auto File = Clipboard ? Encoded.filename() : FrameRelativePath(Frame->String);
					const auto Full = Clipboard ? Encoded.lexically_normal() : (Path.parent_path() / File).lexically_normal();
					const auto Definition = FrameDefinition(Full, *Frame);
					const auto& Target = Data.Nodes[FindNode(Data, Id, Frame->Path)];
					const auto& Type = Catalog.PropertyClass(Data, Target);
					for (const auto& Property : Target.Properties)
					{
						if (!Type.FindProperty(Property.Name))
							Fail(E::UnknownProperty, Node.Path + "/properties/" + Property.Name, "Existing frame property", Property.Name, Id);
					}
					for (const auto& Event : Target.Events)
					{
						if (!Type.FindEvent(Event.Name))
							Fail(E::UnknownEvent, Node.Path + "/events/" + Event.Name, "Existing frame event", Event.Name, Id);
					}
					ExpandFrame(Data, Id, FramePathText(File), Definition, Limits);
					auto& Instance = *Data.Nodes[FindNode(Data, Id, Frame->Path)].Frame;
					Instance.SourcePath = Full;
					auto& Root = Data.Nodes[FindNode(Data, Id, Frame->Path)];
					ReadFrameProperties(Root, Type, Required(Node, "properties"), Limits);
					if (Overrides)
						ApplyFrameOverrides(Data, Instance, *Overrides, Catalog, Limits);
				}
				catch (const std::bad_alloc&)
				{
					throw;
				}
				catch (const TFormError& Error)
				{
					const auto& D = Error.GetDiagnostic();
					Fail(D.Code, FramePathText(Path) + " -> " + Frame->String + D.Path, D.Expected, D.Actual, Id, std::current_exception());
				}
				catch (const std::exception& Error)
				{
					Fail(E::InvalidValue, FramePathText(Path) + " -> " + Frame->String + Frame->Path, "Readable acyclic frame definition",
						Error.what(), Id, std::current_exception());
				}
			}
			const auto Resolve = [&](const std::string& Name, bool Container) -> const TFormNode&
			{
				const TFrameInstance* Frame = nullptr;
				for (const auto& N : Data.Nodes)
				{
					if (!N.Frame && N.InheritedFrom.empty())
						continue;
					const auto Key = OwnershipPath(Data, N);
					if (N.Frame && (Name == Key || Name.starts_with(Key + ".")))
						Frame = &*N.Frame;
					if (Key != Name)
						continue;
					const auto* Type = Catalog.Find(N.Class);
					if (!Container || (Type && Type->GetVisualCapabilities().AcceptsChildren))
						return N;
					break;
				}
				Fail(E::InvalidParent, FramePathText(Path) + " -> " + (Frame ? Frame->File : std::string{}) + "/parent/" + Name,
					"Existing frame member with compatible parent capability", Name);
			};
			std::set<std::string_view> OrdinaryIds;
			for (std::size_t I = 0; I < OriginalCount; ++I)
				OrdinaryIds.insert(Data.Nodes[I].Id);
			const auto IsId = [&](std::string_view Text)
			{
				return OrdinaryIds.contains(Text);
			};
			for (std::size_t I = 0; I < OriginalCount; ++I)
			{
				auto& Parent = Data.Nodes[I].Parent.Id;
				if (!Parent || IsId(*Parent))
					continue;
				Parent = Resolve(*Parent, true).Id;
				auto& Child = Data.Nodes[I];
				if (Child.Opaque)
					continue;
				const auto& Type = Catalog.PropertyClass(Data, Child);
				for (const auto& P : Required(*Nodes[I], "properties").Children)
				{
					if (std::ranges::find(Child.Properties, P->Key, &TFormProperty::Name) != Child.Properties.end())
						continue;
					Child.Properties.emplace_back(P->Key, RawProperty(*P, Type.FindProperty(P->Key), Type.FindDefault(P->Key), Limits));
				}
			}
			for (std::size_t I = OriginalOrders; I > 0; --I)
			{
				const auto& Extra = Data.ZOrder[I - 1];
				if (IsId(Extra.Container))
					continue;
				const auto& Container = Resolve(Extra.Container, true);
				const auto Order = std::ranges::find(Data.ZOrder, Container.Id, &TFormZOrder::Container);
				if (Order == Data.ZOrder.end())
					Fail(E::ZOrderMismatch, Extra.Container, "Container visual order");
				auto Position = Order->Children.begin();
				for (const auto& Entry : Extra.Children)
				{
					if (IsId(Entry))
						Position = Order->Children.insert(Position, Entry) + 1;
					else
					{
						const auto& Sibling = Resolve(Entry, false);
						const auto At = std::find(Position, Order->Children.end(), Sibling.Id);
						if (At == Order->Children.end())
							Fail(E::ZOrderMismatch, Entry, "Inherited sibling at this position");
						Position = At + 1;
					}
				}
				Data.ZOrder.erase(Data.ZOrder.begin() + I - 1);
			}
		}
	};
}

TFormDocument ReadForm(const TEmbeddedForm& Source, const TFormClassCatalog& Catalog, const TFormLimits& Limits, TFormDocumentPolicy Policy)
{
	return ReadFormSources(Source.Bytes, {}, Source.ReadFrame, Catalog, Limits, Policy);
}

TFormDocument ReadFormSources(std::string_view Utf8, const std::filesystem::path& Host, const TFrameSourceReader& Reader,
	const TFormClassCatalog& Catalog, const TFormLimits& Limits, TFormDocumentPolicy Policy)
{
	TFrameSourceLoader Loader{ Reader, Catalog, Limits, Policy, {}, {} };
	return Loader.Read(Utf8, Host.empty() ? Host : Detail::CanonicalFormPath(Host.lexically_normal()));
}
