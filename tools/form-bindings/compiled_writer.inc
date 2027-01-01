// Both the write and the post-binding check refer to the same constant.
std::string Expr(const TExplicitAccessibleText& V)
{
	return Record("Dcl::TExplicitAccessibleText", V.Text);
}

std::string Expr(const TAccessibleText& V)
{
	return "Dcl::TAccessibleText{ " + Alternative(V) + " }";
}

std::string Expr(TCivilAutomatic)
{
	return "Dcl::TCivilAutomatic{}";
}

std::string Expr(TCivilSameAsStart)
{
	return "Dcl::TCivilSameAsStart{}";
}

std::string Expr(const TCivilDate& V)
{
	return Record("Dcl::TCivilDate", V.GetYear(), V.GetMonth(), V.GetDay());
}

std::string Expr(const TCivilDateTime& V)
{
	return Record("Dcl::TCivilDateTime", V.GetDate(), V.GetHour(), V.GetMinute(), V.GetSecond(), V.GetMillisecond());
}

std::string Expr(const TCivilPropertyValue& V)
{
	return "Dcl::TCivilPropertyValue{" + Alternative(V) + "}";
}

std::string Expr(const std::vector<std::wstring>& V)
{
	return Sequence(V, "std::vector<std::wstring>");
}

std::string Expr(const TListViewColumn& V)
{
	return Record("Dcl::TListViewColumn", V.Text, V.Width, V.Alignment, V.SortIndicator);
}

std::string Expr(const TListViewItem& V)
{
	return Record("Dcl::TListViewItem", V.Key, V.Text, V.GroupKey, V.ImageIndex, V.SubItems, V.ToolTip, V.Annotation, V.Enabled);
}

std::string Expr(const TListViewGroup& V)
{
	return Record("Dcl::TListViewGroup", V.Key, V.Text, V.Collapsible, V.Collapsed);
}

std::string Expr(const TFileDialogFilter& V)
{
	return Record("Dcl::TFileDialogFilter", V.Caption, V.Pattern);
}

std::string Expr(const TStatusBarPanel& V)
{
	return Record("Dcl::TStatusBarPanel", V.Text, V.Width, V.Kind, V.Bevel);
}

std::string Expr(const TListColumnCollection& V)
{
	return "Dcl::TListColumnCollection{ " + Sequence(V.GetValues(), "std::vector<Dcl::TListViewColumn>") + " }";
}

std::string Expr(const TListItemCollection& V)
{
	return "Dcl::TListItemCollection{ " + Sequence(V.GetValues(), "std::vector<Dcl::TListViewItem>") + " }";
}

std::string Expr(const TListGroupCollection& V)
{
	return "Dcl::TListGroupCollection{ " + Sequence(V.GetValues(), "std::vector<Dcl::TListViewGroup>") + " }";
}

std::string Expr(const TFileDialogFilterCollection& V)
{
	return "Dcl::TFileDialogFilterCollection{ " + Sequence(V.GetValues(), "std::vector<Dcl::TFileDialogFilter>") + " }";
}

std::string Expr(const TStatusBarPanelCollection& V)
{
	return "Dcl::TStatusBarPanelCollection{ " + Sequence(V.GetValues(), "std::vector<Dcl::TStatusBarPanel>") + " }";
}

std::string CompiledValue(const TFormProperty& P, const TPropertyDescriptor& Descriptor)
{
	const auto Value = Detail::ConvertFormValue(P.Value, Descriptor);
	return std::visit(
		[&](const auto& Item) -> std::string
		{
			using T = std::decay_t<decltype(Item)>;
			if constexpr (std::same_as<T, TComponentRef<TComponent>>)
				throw Error("compiled form", P.Name, "Component references require a reference record");
			else if constexpr (std::same_as<T, std::string>)
				return "std::string{" + Expr(Item) + "}";
			else if constexpr (std::same_as<T, std::wstring>)
				return "std::wstring{" + Expr(Item) + "}";
			else if constexpr (std::same_as<T, std::int64_t> || std::same_as<T, TOptionalTrendReferenceLine>)
				return this->Value(P.Value);
			else
				return Expr(Item);
		},
		Value);
}

std::string Compiled(const TFormDocument& Doc, const TFormComponentSet& Set)
{
	const auto& Data = Doc.GetData();
	std::map<std::string, int> Index, Owner, Z;
	for (int I = 0; I < static_cast<int>(Data.Nodes.size()); ++I)
	{
		Index.emplace(Data.Nodes[I].Id, I);
		for (const auto& Child : Data.Nodes[I].Components)
			Owner.emplace(Child, I);
	}
	for (const auto& Order : Data.ZOrder)
		for (int I = 0; I < static_cast<int>(Order.Children.size()); ++I)
			Z.emplace(Order.Children[I], I);
	std::string Nodes, Props, Refs, Events, Create, Values, Scalars, Links, Attachments;
	std::string Frames, Inspection, Readers, Names, External;
	std::vector<std::pair<const TClassDescriptor*, std::vector<int>>> InspectTypes;
	bool Inspecting = false, Docking = false;
	std::map<std::string, int> DesignRoots;
	std::map<std::string, TLogicalSize> DesignSizes;
	const auto CollectFrames = [&](auto&& Self, const TFormDocumentData& Host, const std::filesystem::path& Directory, const auto& Map) -> void
	{
		for (const auto& [Key, File] : Host.Modules)
			Names += Expr(Key) + ", ";
		for (const auto& Node : Host.Nodes)
		{
			if (!Node.Frame || !Node.InheritedFrom.empty())
				continue;
			const auto& Frame = *Node.Frame;
			const auto Path =
				(Directory / std::filesystem::path(std::u8string_view(reinterpret_cast<const char8_t*>(Frame.File.data()), Frame.File.size())))
					.lexically_normal();
			const auto Slot = std::to_string(Index.at(Map.at(Node.Id)));
			std::map<std::string, std::string> Instance;
			Declarations_ += "\t\tinline constexpr Dcl::TFormLocalId FrameIds_" + Slot + "[]\n\t\t{\n";
			for (std::size_t I = 0; I < Frame.InstanceIds.size(); ++I)
			{
				const auto& Local = Frame.Definition->GetData().Nodes[I].Id;
				const auto& Target = Map.at(Frame.InstanceIds[I]);
				Instance.emplace(Local, Target);
				if (I != 0)
					DesignRoots[Target] = Index.at(Map.at(Node.Id));
				const auto& Properties = Frame.Definition->GetData().Nodes[I].Properties;
				const auto Geometry = std::ranges::find(Properties, "Geometry", &TFormProperty::Name);
				if (Geometry != Properties.end())
				{
					const auto* G = std::get_if<TChildGeometry>(&std::get<TControlGeometry>(Geometry->Value));
					if (G && G->Width && G->Height)
						DesignSizes[Target] = { *G->Width, *G->Height };
				}
				Declarations_ += "\t\t\t{" + Expr(Local) + ", " + Expr(Target) + "},\n";
			}
			Declarations_ += "\t\t};\n";
			Frames += "\t\t\t{" + Slot + ", " + Expr(Path.native()) + ", FrameIds_" + Slot + "},\n";
			Self(Self, Frame.Definition->GetData(), Path.parent_path(), Instance);
		}
	};
	std::map<std::string, std::string> Identity;
	for (const auto& N : Data.Nodes)
		Identity.emplace(N.Id, N.Id);
	CollectFrames(CollectFrames, Data, {}, Identity);
	if (!Frames.empty() || !Names.empty())
	{
		// Capture needs the inherited definitions to distinguish an override from its base value.
		TFormDocument Origins;
		Origins.GetData().Modules = Data.Modules;
		for (const auto& N : Data.Nodes)
			if (N.Frame || !N.InheritedFrom.empty())
			{
				auto& Seed = Origins.GetData().Nodes.emplace_back();
				Seed.Id = N.Id;
				Seed.Frame = N.Frame;
				Seed.InheritedFrom = N.InheritedFrom;
			}
		Document(Origins);
		Declarations_ +=
			"\t\tclass TFrameOrigins final : public Dcl::TCompiledFrameOrigins\n\t\t{\n\t\tpublic:\n\t\t\tDcl::TFormDocument CaptureOrigins() const override\n\t\t\t{\n\t\t\t\treturn CaptureBase_0();\n\t\t\t}\n\t\t};\n\t\tinline constexpr TFrameOrigins Origins{};\n";
	}
	int NextValue = 0;
	std::size_t RetainedCount = 0, ModuleLink = 0;
	std::string ModuleTypes;
	for (const auto& N : Data.Nodes)
	{
		const auto I = Index.at(N.Id);
		const auto Pos = std::to_string(I), Var = "Node" + Pos;
		const auto& Binding = *Set.FindClass(N.Class);
		const auto& Type = Set.GetCatalog().PropertyClass(Data, N);
		auto Match = std::ranges::find_if(InspectTypes,
			[&](const auto& Entry)
			{
				return Entry.first == &Type;
			});
		if (Match == InspectTypes.end())
			InspectTypes.emplace_back(&Type, std::vector<int>{ I });
		else
			Match->second.push_back(I);
		Inspecting |= Type.GetIdentity().GetTraits().InspectsProperties;
		Docking |= !Detail::DockRequirement(N, Type).empty();
		auto Parent = N.Parent.Id ? Index.at(*N.Parent.Id) : -1;
		auto Tab = Detail::HasTabOrder(Set.GetCatalog(), N) ? Detail::TabOrderField(N) : -1;
		const auto DesignSize = DesignSizes.contains(N.Id) ? DesignSizes.at(N.Id) : TLogicalSize{ -1, -1 };
		const int DesignRoot = DesignRoots.contains(N.Id) ? DesignRoots.at(N.Id) : -1;
		Nodes += "\t\t\t\t{" + Expr(N.Id) + ", " + Expr(N.Name) + ", " + std::to_string(I ? Owner.at(N.Id) : -1) + ", " + std::to_string(Parent) +
			", " + std::to_string(Parent < 0 ? -1 : Z.at(N.Id)) + ", " + std::to_string(Tab) + ", " + std::to_string(DesignRoot) + ", " +
			std::to_string(DesignSize.Width) + ", " + std::to_string(DesignSize.Height) + "},\n";
		Create += "\t\t\t\t[[maybe_unused]] auto& " + Var + " = C." + (I && !N.Frame ? "Create" : "CreateRoot") + "<" + Binding.CppType +
			(Binding.DefaultFactory ? "" : ", " + Binding.FactorySymbol) + ">();\n";
		std::map<std::string, std::string> Writes;
		for (const auto& P : N.Properties)
		{
			if (P.Name == "TabOrder")
				continue;
			const auto* D = Type.FindProperty(P.Name);
			if (auto* R = std::get_if<TDocumentReference>(&P.Value))
			{
				if (!R->Module.empty())
				{
					const auto Slot = std::to_string(ModuleLink++);
					const auto Alias = "ModuleTarget" + Slot;
					const auto* Required = D->GetReferenceType();
					const auto* Mapped = Required ? Set.FindClass(Required->GetName()) : nullptr;
					const auto TargetType = Mapped ? Mapped->CppType : "std::remove_pointer_t<decltype(" + ReadOperation(*D, Var) + ".Get())>";
					ModuleTypes += "\t\t\t\tusing " + Alias + " = " + TargetType + ";\n";
					External +=
						"{" + Pos + ", " + Expr(P.Name) + ", " + Expr(R->Module) + ", " + Expr(R->Path) + ", &" + Alias + "::StaticIdentity()},\n";
					auto& Phase = D->GetReferenceLoadPhase() == TReferenceLoadPhase::Attachments ? Attachments : Links;
					Phase += "\t\t\t\tC.BindModule(" + Slot + ", [](Dcl::TComponent& Item, Dcl::TComponent& Value)\n\t\t\t\t{\n" +
						"\t\t\t\t\tauto& Source = Dcl::Detail::TComponentAccess::Require<" + Binding.CppType + ">(Item);\n" +
						"\t\t\t\t\tauto& Target = Dcl::Detail::TComponentAccess::Require<" + Alias + ">(Value);\n" + "\t\t\t\t\t" +
						ReferenceOperation(*D, "Source", "Target", {}) + ";\n\t\t\t\t});\n";
					continue;
				}
				if (!R->Id)
					continue;
				const auto Target = std::to_string(Index.at(*R->Id));
				Refs += "\t\t\t\t{" + Pos + ", " + Expr(P.Name) + ", " + Target + "},\n";
				auto& Phase = D->GetReferenceLoadPhase() == TReferenceLoadPhase::Attachments ? Attachments : Links;
				Phase += "\t\t\t\t" + ReferenceOperation(*D, Var, "Node" + Target, "Node" + std::to_string(Parent)) + ";\n";
				continue;
			}
			if (P.Value == Detail::ConvertPropertyValue(*Type.FindDefault(P.Name)))
			{
				// Adoption assigns a sibling position even when the authored logical order is zero.
				if (Detail::IsLogicalOrder(*D))
				{
					const auto Order = CompiledValue(P, *D);
					Scalars +=
						"\t\t\t\tif (" + Var + ".Get" + P.Name + "() != " + Order + ")\n\t\t\t\t\t" + Var + ".Set" + P.Name + "(" + Order + ");\n";
				}
				continue;
			}
			const auto Slot = std::to_string(NextValue++);
			const auto RetainedSlot = std::to_string(RetainedCount);
			const auto Field = "Properties[" + Slot + "]";
			const auto V = Detail::ConvertFormValue(P.Value, *D);
			std::string Kind, Literal, Read;
			std::size_t Length = 0;
			if (std::holds_alternative<std::int64_t>(V))
			{
				Kind = "Integer";
				Literal = ".Number = " + Value(P.Value);
				Read = Field + ".Number";
			}
			else if (const auto* Flag = std::get_if<bool>(&V))
			{
				Kind = "Boolean";
				Literal = ".Number = " + Expr(*Flag);
				Read = "(" + Field + ".Number != 0)";
			}
			else if (const auto* Text = std::get_if<std::wstring>(&V); Text && Text->size() <= 1024)
			{
				Kind = "Wide";
				Length = Text->size();
				Literal = ".Wide = " + this->Literal(std::wstring_view(*Text));
				Read = "std::wstring(" + Field + ".Wide, " + Field + ".Length)";
			}
			else if (const auto* Narrow = std::get_if<std::string>(&V); Narrow && Narrow->size() <= 1024)
			{
				Kind = "Narrow";
				Length = Narrow->size();
				Literal = ".Narrow = " + this->Literal(std::string_view(*Narrow));
				Read = "std::string(" + Field + ".Narrow, " + Field + ".Length)";
			}
			else
			{
				Kind = "Constructed";
				Literal = ".Number = " + RetainedSlot;
				Read = "Value" + Slot;
				Values += "\t\t\t\tconst auto& " + Read + " = C.Keep(" + RetainedSlot + ", " + CompiledValue(P, *D) + ");\n";
				++RetainedCount;
			}
			Props += "\t\t\t{" + Pos + ", " + Expr(P.Name) + ", Dcl::TCompiledLiteralKind::" + Kind + ", {" + Literal + "}, " +
				std::to_string(Length) + "},\n";
			if (const auto* Panels = std::get_if<TFormStatusBarPanelCollection>(&P.Value); Panels &&
				std::ranges::any_of(Panels->GetValues(),
					[](const auto& Panel)
					{
						return Panel.Control.has_value();
					}))
			{
				Attachments += "\t\t\t\t{\n\t\t\t\t\tauto Parts = std::vector<Dcl::TStatusBarPanel>(" + Read + ".GetValues().begin(), " + Read +
					".GetValues().end());\n";
				for (std::size_t Part = 0; Part < Panels->GetCount(); ++Part)
					if (const auto& Ref = Panels->GetPanel(Part).Control)
						Attachments += "\t\t\t\t\tParts[" + std::to_string(Part) + "].Control = Dcl::TComponentRef<Dcl::TWinControl>(Node" +
							std::to_string(Index.at(*Ref)) + ");\n";
				Attachments += "\t\t\t\t\tDcl::TCompiledFormWrites::Panels(" + Var + ", C.Keep(" + RetainedSlot +
					", Dcl::TStatusBarPanelCollection(Parts)));\n\t\t\t\t}\n";
			}
			Writes.emplace(P.Name, Read);
		}
		std::string After;
		for (auto* Group : Type.GetEffectiveGroups())
		{
			const auto Members = Group->GetMembers();
			if (!std::ranges::any_of(Members,
					[&](const auto& M)
					{
						return Writes.contains(M);
					}))
				continue;
			auto& Phase = Group->GetLoadPhase() == TPropertyGroupLoadPhase::BeforeOwnership ? Create
				: Group->GetLoadPhase() == TPropertyGroupLoadPhase::AfterScalars            ? After
																							: Scalars;
			Phase += "\t\t\t\t" + GroupOperation(*Group) + "(" + Var;
			for (const auto& M : Members)
			{
				auto It = Writes.find(M);
				if (It != Writes.end())
				{
					Phase += ", " + It->second;
					Writes.erase(It);
				}
				else
				{
					const auto& P = *std::ranges::find(N.Properties, M, &TFormProperty::Name);
					Phase += ", " + CompiledValue(P, *Type.FindProperty(M));
				}
			}
			Phase += ");\n";
		}
		if (I)
			Create += "\t\t\t\tC.Adopt(" + Pos + ");\n";
		for (const auto& [Name, V] : Writes)
		{
			const auto Operation = ScalarOperation(*Type.FindProperty(Name), Var, V);
			Scalars += "\t\t\t\t" + Operation + ";\n";
		}
		Scalars += After;
		for (const auto& E : N.Events)
			Events += "\t\t\t\t{" + Pos + ", " + Expr(E.Name) + ", " + Expr(E.Symbol) + ", " +
				std::to_string(E.ReceiverId.empty() ? 0 : Index.at(E.ReceiverId)) + "},\n";
	}
	if (!Names.empty() || !External.empty())
	{
		Links = ModuleTypes + "\t\t\t\tC.UseModules({" + Names + "}, {" + External + "});\n" + Links;
	}
	for (const auto& [Type, Indices] : InspectTypes)
	{
		const auto& Node = Data.Nodes[Indices.front()];
		const auto& Class = *Set.FindClass(Node.Class);
		const std::string TypeName = Class.CppType;
		const std::string Reader = "Inspect" + std::to_string(Indices.front());
		const std::string Prefix = "\t\t\t\t";
		// Keep inherited checks in separate functions. The linker can share identical
		// runs across concrete types and forms without referencing any other class.
		std::size_t Part = 0;
		auto Emit = [&](std::string& Phase, const std::string& Checks)
		{
			if (Checks.empty())
				return;
			const auto Helper = Reader + "Part" + std::to_string(++Part);
			Readers += "\t\t\t__declspec(noinline) static void " + Helper + "(Dcl::TCompiledFormInspection& V, " + TypeName + "& Item)\n\t\t\t{\n" +
				Checks + "\t\t\t}\n\n";
			Phase += Prefix + Helper + "(V, Item);\n";
		};
		std::string EventChecks;
		for (auto* C = Type; C; C = C->GetBase())
		{
			std::string EventsForClass;
			for (const auto& E : C->GetDeclaredEvents())
				EventsForClass += Prefix + "V.Event(" + Literal(E.GetName()) + ", Item." +
					(E.GetCompiledRead().empty() ? "Get" + std::string(E.GetName()) : std::string(E.GetCompiledRead())) + "());\n";

			if (C == Type)
				EventChecks += EventsForClass;
			else
				Emit(EventChecks, EventsForClass);
		}
		std::string References, Properties, Run;
		const TClassDescriptor* RunOwner = nullptr;
		auto Flush = [&]
		{
			if (RunOwner == Type)
				Properties += Run;
			else
				Emit(Properties, Run);
			Run.clear();
		};
		for (auto* P : Type->GetEffectiveProperties())
		{
			if (P->GetRole() != TPropertyRole::PersistentValue)
				continue;
			const std::string Name(P->GetName());
			std::string Read = ReadOperation(*P, "Item");
			if (P->GetKind() == TValueKind::ComponentReference)
			{
				References += Prefix + "V.Reference(" + Expr(Name) + ", " + Read + ".GetIdentity());\n";
				continue;
			}
			const auto& Default = *Type->FindDefault(Name);
			auto* Declared = Type;
			while (Declared->GetBase() && Declared->GetBase()->FindDefault(Name) == &Default)
				Declared = Declared->GetBase();
			if (RunOwner != Declared)
			{
				Flush();
				RunOwner = Declared;
			}
			std::string Operation = "Property", Expected;
			if (P->GetKind() == TValueKind::Integer || P->GetKind() == TValueKind::Boolean)
			{
				Operation = "Number";
				Read = "Dcl::TCompiledFormInspection::Integer(" + Read + ")";
				Expected = P->GetKind() == TValueKind::Integer ? Expr(std::get<std::int64_t>(Default)) : Expr(std::get<bool>(Default));
			}
			else if (P->GetKind() == TValueKind::String || P->GetKind() == TValueKind::Utf16String)
			{
				Operation = "Text";
				Expected = P->GetKind() == TValueKind::String ? Expr(std::get<std::string>(Default)) : Expr(std::get<std::wstring>(Default));
			}
			else
				Expected = CompiledValue({ Name, Detail::ConvertPropertyValue(Default) }, *P);
			Run += Prefix + "V." + Operation + "(" + Expr(Name) + ", " + Read + ", " + Expected + ");\n";
		}
		Flush();
		if (EventChecks.empty() && References.empty() && Properties.empty())
			continue;
		for (auto NodeIndex : Indices)
			Inspection += "\t\t\t\t\tcase " + std::to_string(NodeIndex) + ":\n";
		Inspection += "\t\t\t\t\t\treturn " + Reader + "(V, Dcl::Detail::TComponentAccess::Require<" + TypeName + ">(Object));\n";
		Readers += "\t\t\tstatic void " + Reader + "(Dcl::TCompiledFormInspection& V, " + TypeName + "& Item)\n\t\t\t{\n";
		Readers += EventChecks;
		if (!References.empty())
			Readers += Prefix + "if (V.GetPhase() == Dcl::TCompiledFormInspection::TPhase::Bind)\n" + Prefix + "\treturn;\n" + References;
		if (!Properties.empty())
			Readers += Prefix + "if (V.GetPhase() != Dcl::TCompiledFormInspection::TPhase::Verify)\n" + Prefix + "\treturn;\n" + Properties;
		Readers += "\t\t\t}\n\n";
	}
	const auto Table = [](std::string Name, std::string Type, const std::string& Rows)
	{
		return Rows.empty() ? "\t\tinline constexpr std::span<const Dcl::TCompiledForm" + Type + "> " + Name + "{};\n"
							: "\t\tinline constexpr Dcl::TCompiledForm" + Type + " " + Name + "[]\n\t\t\t{\n" + Rows + "\t\t\t};\n";
	};
	return "\tnamespace Detail\n\t{\n" + Declarations_ + Table("Nodes", "Node", Nodes) + Table("Properties", "Property", Props) +
		Table("References", "Reference", Refs) + Table("Events", "Event", Events) + Table("Frames", "Frame", Frames) +
		"\t\tinline constexpr Dcl::TCompiledFormDefinition Definition{ Nodes, Properties, References, Events, Frames, " +
		(Frames.empty() && Names.empty() ? "nullptr" : "&Origins") +
		" };\n"
		"#ifdef NDEBUG\n#pragma optimize(\"s\", on)\n#endif\n"
		"\t\tclass TBuilder final : public Dcl::TCompiledFormBuilder\n\t\t{\n" +
		Readers +
		"\t\tpublic:\n\t\t\tvoid Inspect(Dcl::TCompiledFormInspection& V, int Node, Dcl::TComponent& Object) const override\n\t\t\t{\n\t\t\t\tswitch (Node)\n\t\t\t\t{\n" +
		Inspection + "\t\t\t\t}\n\t\t\t}\n\n\t\t\tvoid Build(Dcl::TCompiledFormConstruction& C) const override\n\t\t\t{\n" + Values + Create +
		Scalars + Links + "\t\t\t\tC.AttachParents();\n" + Attachments +
		"\t\t\t}\n\t\t};\n\t}\n\tinline Dcl::TLoadedForm Load(Dcl::TUiContext& Ui, const Dcl::TCompiledFormLoadOptions& Options = {})\n\t{\n\t\treturn Detail::TBuilder{}.Load(Ui, Detail::Definition, Options" +
		((Inspecting || Docking) ? ", MakeComponentSet()" : "") +
		");\n\t}\n"
		"#ifdef NDEBUG\n#pragma optimize(\"\", on)\n#endif\n";
}
