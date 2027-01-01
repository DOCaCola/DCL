class TDesignerPropertyGrid final : public TPropertyGrid
{
public:
	TDesignerPropertyGrid(TConstructionKey Key, TDesignerShell& Shell)
		: TPropertyGrid(Key)
		, Shell_(Shell)
	{
	}

protected:
	TPropertyDialogResult EditDialog(const TPropertyDialogRequest& Request) override
	{
		return Detail::FrameworkCallback(
			[&]
			{
				return EditDialogCore(Request);
			});
	}

	TPropertyAcceptResult AcceptValue(const TPropertyGridEdit& Edit) override
	{
		return Detail::FrameworkCallback(
			[&]() -> TPropertyAcceptResult
			{
				if (auto* Shell = Shell_.Get())
					return Shell->AcceptProperty(*this, Edit);
				return { false, L"The inspector target is no longer available." };
			});
	}

private:
	TPropertyDialogResult EditDialogCore(const TPropertyDialogRequest&);
	TComponentRef<TDesignerShell> Shell_;
};

namespace
{
	TListDataEditValue ListEditValue(const TFormNode&);
	void ApplyListEditValue(TDocumentEdit&, std::string_view, const TListDataEditValue&);

	TFormValue InspectorValue(const TFormDocument& Document, const TFormNode& Item, const TClassDescriptor& Type, std::string_view PropertyKey)
	{
		if (PropertyKey == "Name")
			return TFormValue(std::in_place_type<std::string>, Item.Name.data(), Item.Name.size());
		if (PropertyKey == "Parent")
			return Item.Parent;
		if (PropertyKey == "Owner")
		{
			for (const auto& Candidate : Document.GetData().Nodes)
				if (std::find(Candidate.Components.begin(), Candidate.Components.end(), Item.Id) != Candidate.Components.end())
					return TDocumentReference(Candidate.Id);
			return TDocumentReference{};
		}
		return Value(Item, Type, PropertyKey);
	}

	TImageListDialogOptions ImageProfileContext(const TFormDocument&, std::string_view, const TDesignerComponentCatalog&);
#include "image_inspector.inc"

	std::wstring InspectorText(const TFormValue& Data, const TFormDocument& Document, const TDesignerComponentCatalog& Catalog)
	{
		if (const auto* Text = std::get_if<std::string>(&Data))
			return Wide(*Text);
		if (const auto* Integer = std::get_if<std::int64_t>(&Data))
			return std::to_wstring(*Integer);
		if (const auto* Bool = std::get_if<bool>(&Data))
			return *Bool ? L"true" : L"false";
		if (const auto* V = std::get_if<TIndexSet>(&Data))
			return Dcl::MetadataValueText(Dcl::TMetadataValue{ *V });
		if (const auto* Items = std::get_if<TComboExItems>(&Data))
			return std::to_wstring(Items->GetCount()) + L" items";
		if (const auto* List = std::get_if<TFormStringList>(&Data))
			return std::to_wstring(List->GetCount()) + L" items";
		if (const auto* Images = std::get_if<TImageCollection>(&Data))
			return std::to_wstring(Images->GetCount()) + L" images";
		if (const auto* Panels = std::get_if<TFormStatusBarPanelCollection>(&Data))
			return std::to_wstring(Panels->GetCount()) + L" panels";
		if (const auto* V = std::get_if<TFormListColumnCollection>(&Data))
			return std::to_wstring(V->GetCount()) + L" columns";
		if (const auto* V = std::get_if<TFormListItemCollection>(&Data))
			return std::to_wstring(V->GetCount()) + L" items";
		if (const auto* V = std::get_if<TFormListGroupCollection>(&Data))
			return std::to_wstring(V->GetCount()) + L" groups";
		if (const auto* V = std::get_if<TFormFileDialogFilterCollection>(&Data))
			return std::to_wstring(V->GetCount()) + L" filters";
		if (const auto* V = std::get_if<TControlGeometry>(&Data))
			return Dcl::MetadataValueText(Dcl::TMetadataValue{ *V });
		if (const auto* V = std::get_if<TFontValue>(&Data))
			return Dcl::MetadataValueText(Dcl::TMetadataValue{ *V });
		if (const auto* V = std::get_if<TColorValue>(&Data))
			return Dcl::MetadataValueText(Dcl::TMetadataValue{ *V });
		if (const auto* V = std::get_if<TPenValue>(&Data))
			return Dcl::MetadataValueText(Dcl::TMetadataValue{ *V });
		if (const auto* V = std::get_if<TBrushValue>(&Data))
			return Dcl::MetadataValueText(Dcl::TMetadataValue{ *V });
		if (const auto* V = std::get_if<TTrendSeries>(&Data))
			return Dcl::MetadataValueText(Dcl::TMetadataValue{ *V });
		if (const auto* V = std::get_if<TOptionalTrendReferenceLine>(&Data))
			return Dcl::MetadataValueText(Dcl::TMetadataValue{ *V });
		if (const auto* V = std::get_if<TTrendScale>(&Data))
			return Dcl::MetadataValueText(Dcl::TMetadataValue{ *V });
		if (const auto* V = std::get_if<TGestureDefinitions>(&Data))
			return Dcl::MetadataValueText(Dcl::TMetadataValue{ *V });
		if (const auto* V = std::get_if<TDataGridColumns>(&Data))
			return Dcl::MetadataValueText(Dcl::TMetadataValue{ *V });
		if (const auto* V = std::get_if<THeaderSections>(&Data))
			return Dcl::MetadataValueText(Dcl::TMetadataValue{ *V });
		if (const auto* V = std::get_if<TValueItemProps>(&Data))
			return Dcl::MetadataValueText(Dcl::TMetadataValue{ *V });
		if (const auto* V = std::get_if<TGridTracks>(&Data))
			return Dcl::MetadataValueText(Dcl::TMetadataValue{ *V });
		if (const auto* V = std::get_if<TInsets>(&Data))
			return Dcl::MetadataValueText(Dcl::TMetadataValue{ *V });
		if (const auto* V = std::get_if<TControlScrollBarValue>(&Data))
			return Dcl::MetadataValueText(Dcl::TMetadataValue{ *V });
		if (const auto* V = std::get_if<TFormAccessibleText>(&Data))
		{
			const TAccessibleText Text = std::holds_alternative<TAutomaticAccessibleText>(*V)
				? TAccessibleText{ TAutomaticAccessibleText{} }
				: TAccessibleText{ TExplicitAccessibleText{ Wide(std::get<TFormExplicitAccessibleText>(*V).Text) } };
			return Dcl::MetadataValueText(Dcl::TMetadataValue{ Text });
		}
		if (const auto* V = std::get_if<TAccessibleRole>(&Data))
			return Dcl::MetadataValueText(Dcl::TMetadataValue{ *V });
		const auto& Ref = std::get<TDocumentReference>(Data);
		if (!Ref.Module.empty())
			return Wide(Ref.Module + "." + Ref.Path);
		if (!Ref.Id)
			return L"(none)";
		const auto& Target = Node(Document, *Ref.Id);
		const auto Count = std::count_if(Document.GetData().Nodes.begin(), Document.GetData().Nodes.end(),
			[&](const auto& Item)
			{
				return Item.Name == Target.Name;
			});
		auto Label = Wide(Target.Name) + L" : " + Catalog.NodeDisplayName(Target);
		if (Target.Name.empty() || Count != 1)
			Label += L" [" + Wide(Target.Id) + L"]";
		return Label;
	}

	std::vector<TMetadataChoice> ReferenceChoices(const TFormDocument& Document, const TDesignerComponentCatalog& Catalog,
		const TPropertyDescriptor& Property, std::span<const std::string> Targets, TFormDocumentPolicy Policy)
	{
		const auto Valid = [&](const TDocumentReference& Ref)
		{
			auto Candidate = Document;
			for (const auto& Id : Targets)
			{
				auto& N = *std::find_if(Candidate.GetData().Nodes.begin(), Candidate.GetData().Nodes.end(),
					[&](const auto& Row)
					{
						return Row.Id == Id;
					});
				auto P = std::find_if(N.Properties.begin(), N.Properties.end(),
					[&](const auto& V)
					{
						return V.Name == Property.GetName();
					});

				if (P == N.Properties.end())
					N.Properties.emplace_back(Property.GetName(), Ref);
				else
					P->Value = Ref;
			}
			try
			{
				(void)NormalizeForm(Candidate, Catalog.GetFormCatalog(), {}, Policy);
				return true;
			}
			catch (const TFormError&)
			{
				return false;
			}
		};
		std::vector<TMetadataChoice> Choices(0);
		if (Valid({}))
			Choices.emplace_back((Property.GetName() == "ActivePage" || Property.GetName() == "ActiveCard") ? L"(auto)" : L"(none)", L"");
		// Hidden or disabled children are valid stored references. Don't offer them
		// for initial focus while their visual path is unavailable.
		const auto FocusAvailable = [&](const TFormNode& Item)
		{
			for (auto* Current = &Item; Current->Parent.Id; Current = &Node(Document, *Current->Parent.Id))
			{
				for (const auto& P : Current->Properties)
					if ((P.Name == "Visible" || P.Name == "Enabled") && std::get_if<bool>(&P.Value) && !std::get<bool>(P.Value))
						return false;
			}
			return true;
		};
		const auto Compatible = [&](const TFormNode& Item)
		{
			if (Item.Opaque)
				return false;
			const auto* Type = Catalog.RequireNodeEntry(Item, "read component presentation").Type;
			return !Property.GetReferenceType() || Type->IsA(*Property.GetReferenceType());
		};
		const auto Add = [&](auto&& Self, const std::string& Id) -> void
		{
			const auto& Item = Node(Document, Id);
			if (Compatible(Item) && (Property.GetName() != "ActiveControl" || FocusAvailable(Item)) && Valid(TDocumentReference(Item.Id)))
			{
				const auto Count = std::count_if(Document.GetData().Nodes.begin(), Document.GetData().Nodes.end(),
					[&](const auto& Other)
					{
						return Compatible(Other) && Other.Name == Item.Name;
					});
				auto Label = (Item.Name.empty() || Count > 1 ? OwnerPath(Document, Id) : Wide(Item.Name)) + L" : " + Catalog.NodeDisplayName(Item);
				const auto Ambiguous = std::count_if(Document.GetData().Nodes.begin(), Document.GetData().Nodes.end(),
					[&](const auto& Other)
					{
						return Compatible(Other) && OwnerPath(Document, Other.Id) == OwnerPath(Document, Id) &&
							Catalog.NodeDisplayName(Other) == Catalog.NodeDisplayName(Item);
					});
				if (Ambiguous > 1)
					Label += L" [" + Wide(Id) + L"]";
				Choices.emplace_back(Label, Wide(Id));
			}
			for (const auto& Child : Item.Components)
				Self(Self, Child);
		};
		Add(Add, Document.GetData().Root);
		for (const auto& [Name, Relative] : Document.GetData().Modules)
		{
			const auto& Sources = Document.GetData().ModuleSources;
			const auto It = Sources.find(Name);
			if (It == Sources.end() || !It->second.Definition)
				continue;
			const auto& Module = *It->second.Definition;
			const auto Visit = [&](auto&& Self, const TFormNode& Owner, const std::string& Prefix) -> void
			{
				for (const auto& Id : Owner.Components)
				{
					const auto& Item = Node(Module, Id);
					if (Item.Name.empty() || Item.Opaque)
						continue;
					const auto Path = Prefix + Item.Name;
					if (Compatible(Item) && Valid(TDocumentReference(Name, Path)))
					{
						const auto Label = Wide(Name + "." + Path);
						Choices.emplace_back(Label, Label);
					}
					Self(Self, Item, Path + ".");
				}
			};
			Visit(Visit, Module.GetData().Nodes.front(), {});
		}
		if (!Targets.empty())
		{
			const auto& First = Node(Document, Targets.front());
			const auto Current = std::get<TDocumentReference>(
				InspectorValue(Document, First, Catalog.GetFormCatalog().PropertyClass(Document.GetData(), First), Property.GetName()));
			if (Current.Id && Node(Document, *Current.Id).Opaque &&
				std::all_of(Targets.begin(), Targets.end(),
					[&](const auto& Id)
					{
						const auto& N = Node(Document, Id);
						return std::get<TDocumentReference>(InspectorValue(
								   Document, N, Catalog.GetFormCatalog().PropertyClass(Document.GetData(), N), Property.GetName())) == Current;
					}))
				Choices.emplace_back(InspectorText(Current, Document, Catalog) + L" [current; compatibility unresolved]", Wide(*Current.Id));
		}
		return Choices;
	}

	std::wstring InspectorDisplayText(std::wstring_view Original)
	{
		std::wstring Display;
		Display.reserve(Original.size());
		for (std::size_t I = 0; I < Original.size(); ++I)
		{
			const auto C = Original[I];
			if (C == L'\r' || C == L'\n')
			{
				Display += L" ⏎ ";
				if (C == L'\r' && I + 1 < Original.size() && Original[I + 1] == L'\n')
					++I;
			}
			else
				Display += C;
		}
		return Display;
	}

	bool CompatibleProperty(const TPropertyDescriptor& First, const TPropertyDescriptor& Other)
	{
		if (First.GetKind() != Other.GetKind() || First.GetRole() != Other.GetRole() || First.GetReferenceType() != Other.GetReferenceType())
			return false;
		if (First.GetName() == "Align")
			return true;
		if (First.GetChoices().size() != Other.GetChoices().size())
			return false;
		for (std::size_t I = 0; I < First.GetChoices().size(); ++I)
		{
			const auto& A = First.GetChoices()[I];
			const auto& B = Other.GetChoices()[I];
			if (A.Label != B.Label || Detail::ConvertPropertyValue(A.Value) != Detail::ConvertPropertyValue(B.Value))
				return false;
		}
		return true;
	}

	std::string_view PropertyName(const TPropertyGridEdit& Edit)
	{
		return std::string_view(Edit.Key).substr(Edit.Key.starts_with("event:") ? 6 : 9);
	}

	class TDocumentPresentationSource final : public TMetadataPresentationSource
	{
	public:
		TDocumentPresentationSource(const TFormDocument& Document, const TDesignerComponentCatalog& Catalog, std::string_view Id,
			std::string_view ChoiceProperty = {}, std::span<const TMetadataChoice> Choices = {})
			: Document_(Document)
			, Catalog_(Catalog)
			, Id_(Id)
			, ChoiceProperty_(ChoiceProperty)
			, QueryChoices_(Choices)
		{
		}

		const TClassDescriptor& GetType() const override
		{
			return Catalog_.GetFormCatalog().PropertyClass(Document_.GetData(), Node(Document_, Id_));
		}

		TMetadataValue Read(std::string_view Name) const override
		{
			return Detail::FrameworkCallback(
				[&]() -> TMetadataValue
				{
					const auto& Type = GetType();
					const auto* P = Type.FindProperty(Name);
					if (!P)
						throw std::invalid_argument("Presentation provider requested an undeclared property: " + std::string(Name));
					const auto V = InspectorValue(Document_, Node(Document_, Id_), Type, Name);
					if (const auto* Ref = std::get_if<TDocumentReference>(&V))
					{
						TMetadataReferenceValue R;
						R.Label = InspectorText(V, Document_, Catalog_);
						R.Token = Ref->Id ? Wide(*Ref->Id) : Ref->Module.empty() ? L"" : R.Label;
						if (Name == ChoiceProperty_)
							R.Choices.assign(QueryChoices_.begin(), QueryChoices_.end());
						return R;
					}
					return MetadataValue(Detail::ConvertFormValue(V, *P));
				});
		}

		std::unique_ptr<TMetadataPresentationSource> Follow(const TMetadataContextStep& Step) const override
		{
			return Detail::FrameworkCallback(
				[&]() -> std::unique_ptr<TMetadataPresentationSource>
				{
					const auto Value = Detail::ApplicationCallback(
						[&]
						{
							return Read(Step.Kind == TMetadataContextStepKind::Owner ? "Owner" : Step.Property);
						});
					const auto& Ref = std::get<TMetadataReferenceValue>(Value);
					if (Ref.Token.empty())
						return {};
					const auto Target = ReferenceTarget(Document_, ReferenceFromToken(Utf8(Ref.Token)));
					if (!Target.Document || Node(*Target.Document, Target.Id).Opaque)
						return {};
					return std::make_unique<TDocumentPresentationSource>(*Target.Document, Catalog_, Target.Id);
				});
		}

	private:
		const TFormDocument& Document_;
		const TDesignerComponentCatalog& Catalog_;
		std::string Id_;
		std::string_view ChoiceProperty_;
		std::span<const TMetadataChoice> QueryChoices_;
	};

	std::vector<TMetadataChoice> ResolveInspectorChoices(const TFormDocument& Document, const TDesignerComponentCatalog& Catalog,
		const TMetadataRows& Metadata, std::span<const std::string> Targets, TFormDocumentPolicy Policy, std::string_view Key)
	{
		const auto* Plan = Metadata.Find(Key);
		if (!Plan || !Plan->GetProperty() || Plan->GetProperty()->GetKind() != TValueKind::ComponentReference)
			throw std::logic_error("The inspector reference property is unavailable.");
		const auto Choices = ReferenceChoices(Document, Catalog, *Plan->GetProperty(), Targets, Policy);
		std::vector<TMetadataObjectSnapshot> Objects;
		for (const auto& Id : Targets)
			Objects.push_back(CaptureMetadataRows(
				TDocumentPresentationSource(Document, Catalog, Id, Plan->GetProperty()->GetName(), Choices), TMetadataRowPolicy::Document));
		const TMetadataRows Rows(Objects, TMetadataRowOptions{ TMetadataRowPolicy::Document, false });
		const auto* Resolved = Rows.Find(Key);
		if (!Resolved || !Resolved->GetProperty() || Resolved->GetProperty()->GetKind() != TValueKind::ComponentReference)
			throw std::logic_error("The inspector reference property is no longer available.");
		if (Resolved->GetRow().ReadOnly)
			return {};
		auto Result = Resolved->GetRow().Choices;
		return Result;
	}

	TImageListDialogOptions ImageProfileContext(const TFormDocument& Document, std::string_view Id, const TDesignerComponentCatalog& Catalog)
	{
		const TDocumentPresentationSource Source(Document, Catalog, Id);
		const auto* Property = Source.GetType().FindProperty("Images");
		const auto* Provider = Property ? Property->GetMetadataProvider() : nullptr;
		if (!Provider)
			throw std::logic_error("The image source has no declared editor context.");
		auto Context = Provider->Prepare(Source, *Property);
		if (!Context.ImageOptions)
			throw std::logic_error("The image source did not provide an image profile.");
		return std::move(*Context.ImageOptions);
	}

	TFontEditorDialogOptions FontEditorContext(
		const TFormDocument& Document, std::string_view Id, std::string_view Key, const TDesignerComponentCatalog& Catalog)
	{
		const TDocumentPresentationSource Source(Document, Catalog, Id);
		const auto* Property = Source.GetType().FindProperty(Key);
		const auto* Provider = Property ? Property->GetMetadataProvider() : nullptr;
		if (!Provider)
			throw std::logic_error("The font source has no declared editor context.");
		auto Context = Provider->Prepare(Source, *Property);
		if (!Context.FontOptions)
			throw std::logic_error("The font source did not provide a preview context.");
		return std::move(*Context.FontOptions);
	}

	TColorEditorDialogOptions ColorEditorContext(
		const TFormDocument& Document, std::string_view Id, std::string_view Key, const TDesignerComponentCatalog& Catalog)
	{
		const TDocumentPresentationSource Source(Document, Catalog, Id);
		const auto* Property = Source.GetType().FindProperty(Key);
		const auto* Provider = Property ? Property->GetMetadataProvider() : nullptr;
		if (!Provider)
			throw std::logic_error("The color source has no declared editor context.");
		auto Context = Provider->Prepare(Source, *Property);
		if (!Context.ColorOptions)
			throw std::logic_error("The color source did not provide a preview context.");
		return std::move(*Context.ColorOptions);
	}
}

void TDesignerShell::BuildModelInspectorRows(TPresentation& Presentation) const
{
	if (Presentation.Targets.empty())
		return;
	const auto& Document = Presentation.Snapshot.GetDocument();
	const auto& First = Node(Document, Presentation.Targets.front());
	if (std::any_of(Presentation.Targets.begin(), Presentation.Targets.end(),
			[&](const auto& Id)
			{
				return Node(Document, Id).Opaque.has_value();
			}))
	{
		const auto Add = [&](std::string_view Key, std::wstring_view Name, std::wstring_view Value, bool ReadOnly = true)
		{
			TPropertyGridRow Row;
			Row.Key = Key;
			Row.Name = Name;
			Row.Value = Value;
			Row.ReadOnly = ReadOnly;
			Presentation.Properties.push_back(Row);
		};
		if (Presentation.Targets.size() != 1)
		{
			Add("opaque:selection", L"Selection", std::to_wstring(Presentation.Targets.size()) + L" components");
			Add("opaque:availability", L"Availability", L"Selection contains unavailable classes.");
			return;
		}
		Add("property:Name", L"Name", Wide(First.Name), false);
		Add("opaque:class", L"Class", DisplayWide(First.Class));
		Add("opaque:id", L"ID", Wide(First.Id));
		Add("opaque:availability", L"Availability", L"Class unavailable; preserved data is read-only.");
		std::size_t Index = 0;
		for (const auto& P : First.Opaque->GetProperties())
		{
			TPropertyGridRow Row;
			Row.Key = "opaque:property:" + std::to_string(Index++);
			Row.Name = DisplayWide(P.GetName());
			Row.Value = InspectorDisplayText(DisplayWide(P.GetJson()));
			Row.ReadOnly = true;
			Row.Description = L"Read-only preserved JSON (" + std::to_wstring(P.GetJson().size()) + L" UTF-8 bytes).";
			Presentation.Properties.push_back(Row);
		}
		Index = 0;
		for (const auto& E : First.Opaque->GetEvents())
		{
			TPropertyGridRow Row;
			Row.Key = "opaque:event:" + std::to_string(Index++);
			Row.Name = DisplayWide(E.GetName());
			Row.Value = DisplayWide(E.GetJson());
			Row.ReadOnly = true;
			Row.Description = L"Read-only preserved event encoding.";
			Presentation.Events.push_back(Row);
		}
		return;
	}
	const auto& Type = Detail::RequireEditingClass(Catalog_, First, "read component metadata");
	std::vector<TMetadataObjectSnapshot> Metadata;
	for (const auto& Id : Presentation.Targets)
		Metadata.push_back(CaptureMetadataRows(TDocumentPresentationSource(Document, ComponentCatalog_, Id), TMetadataRowPolicy::Document));
	Presentation.Metadata = std::make_shared<const TMetadataRows>(
		Metadata, TMetadataRowOptions{ TMetadataRowPolicy::Document, false, TMetadataRowOptions::TReferenceChoices::OnDemand });
	const auto Base = Presentation.Targets.size() == 1 ? InheritedFrameValues(Document.GetData(), First) : std::nullopt;
	if (Type.IsA(TControl::StaticIdentity()))
	{
		TPropertyGridRow TouchGroup;
		TouchGroup.Key = "group:Touch";
		TouchGroup.Name = L"Touch";
		TouchGroup.Description = L"Stroke gestures, interactive gestures and tablet settings.";
		TouchGroup.Category = PropertyCategoryName(TPropertyCategory::Behavior);
		TouchGroup.Editor = TPropertyEditorKind::Parent;
		TouchGroup.ReadOnly = true;
		TouchGroup.Expanded = false;
		Presentation.Properties.push_back(std::move(TouchGroup));
	}
	for (const auto& Plan : Presentation.Metadata->GetRows())
	{
		auto Row = Plan.GetRow();
		const auto& Property = *Plan.GetProperty();
		const auto PropertyKey = Property.GetName();
		if (PropertyKey == "TabOrder" && Type.IsA(TWinControl::StaticIdentity()))
		{
			if (!First.Parent.Id)
				continue;
			const auto& Nodes = Document.GetData().Nodes;
			const auto Natural = std::count_if(Nodes.begin(), std::ranges::find(Nodes, First.Id, &TFormNode::Id),
				[&](const auto& N)
				{
					return N.Parent == First.Parent && Detail::HasTabOrder(Catalog_, N);
				});
			Row.NonDefault = !Row.Mixed && Detail::TabOrderField(First) != Natural;
		}
		if (Row.Parent.empty() && Type.IsA(TControl::StaticIdentity()) &&
			(PropertyKey == "GestureManager" || PropertyKey == "InteractiveGestures" || PropertyKey == "InteractiveGestureOptions" ||
				PropertyKey == "TabletOptions" || PropertyKey == "ParentTabletOptions"))
			Row.Parent = "group:Touch";
		if (!First.InheritedFrom.empty() && (PropertyKey == "Name" || PropertyKey == "Parent"))
			Row.ReadOnly = true;
		if (Base)
		{
			const auto Before = std::ranges::find(Base->Properties, PropertyKey, &TFormProperty::Name);
			const auto Current = std::ranges::find(First.Properties, PropertyKey, &TFormProperty::Name);
			if (Before != Base->Properties.end() && Current != First.Properties.end() && Before->Value != Current->Value)
				Row.Name += L" *";
		}
		if (First.Class == "TTreeNode" && PropertyKey != "TextColor" && PropertyKey != "CheckState" && PropertyKey != "Checked")
		{
			Row.ReadOnly = true;
			Row.Description += L" Edit node content and hierarchy in the separate Tree Items Editor.";
		}
		if (PropertyKey == "ContextMenu" && Type.IsA(TControl::StaticIdentity()))
			for (const auto& Id : Presentation.Targets)
			{
				const auto Popup = EffectiveControlPopup(Document, Catalog_, Node(Document, Id));
				std::wstring Effective = L"native default";
				if (Popup.Unavailable)
					Effective = L"unresolved at " + Wide(Popup.Unavailable->Name);
				else if (Popup.Provider)
					Effective = Wide(Node(Document, Popup.Menu).Name) + L" from " + Wide(Popup.Provider->Name);
				Row.Description += L"\n" + Wide(Node(Document, Id).Name) + L": effective menu " + Effective + L".";
			}
		if (PropertyKey == "Action")
			for (const auto& Id : Presentation.Targets)
			{
				const auto& N = Node(Document, Id);
				if (N.Class == "TMenuItem" &&
					std::get<std::int64_t>(Value(N, Detail::RequireEditingClass(Catalog_, N, "read component metadata"), "Kind")) !=
						static_cast<std::int64_t>(TMenuItemKind::Command))
					Row.ReadOnly = true;
				else if (N.Class == "TToolBarButton" &&
					std::get<std::int64_t>(Value(N, Detail::RequireEditingClass(Catalog_, N, "read component metadata"), "Style")) ==
						static_cast<std::int64_t>(TToolBarButtonStyle::Separator))
					Row.ReadOnly = true;
			}
		if (PropertyKey == "DropDownMenu")
			for (const auto& Id : Presentation.Targets)
			{
				const auto& N = Node(Document, Id);
				if (N.Class == "TToolBarButton" &&
					std::get<std::int64_t>(Value(N, Detail::RequireEditingClass(Catalog_, N, "read component metadata"), "Style")) !=
						static_cast<std::int64_t>(TToolBarButtonStyle::DropDown))
					Row.ReadOnly = true;
			}
		Presentation.Properties.push_back(std::move(Row));
	}
	if (Presentation.Targets.size() == 1 && (First.Class == "TNotebook" || First.Class == "TTabbedNotebook"))
	{
		const auto& Orders = Document.GetData().ZOrder;
		const auto Pages = std::ranges::find(Orders, First.Id, &TFormZOrder::Container);
		const auto Active = std::get<TDocumentReference>(Value(First, Type, "ActivePage")).Id;
		int Index = -1;
		if (Pages != Orders.end() && !Pages->Children.empty())
		{
			const auto At = Active ? std::ranges::find(Pages->Children, *Active) : Pages->Children.begin();
			Index = static_cast<int>(At - Pages->Children.begin());
		}
		TPropertyGridRow Row;
		Row.Key = "property:PageIndex";
		Row.Name = L"PageIndex";
		Row.Category = PropertyCategoryName(TPropertyCategory::Behavior);
		Row.Value = std::to_wstring(Index);
		Row.Description = L"Ordered index of the initial page. An empty notebook has index -1.";
		Presentation.Properties.push_back(std::move(Row));
	}
	if (Presentation.Targets.size() == 1 && !ButtonCollectionKey(First).empty())
	{
		const auto Key = ButtonCollectionKey(First);
		TPropertyGridRow Row;
		Row.Name = Wide(Key);
		Row.Key = "property:" + Key;
		Row.Editor = TPropertyEditorKind::Dialog;
		Row.Description = L"Edit the button collection in its own window.";
		const auto Entries = ReadButtonCollection(Document, First, Row.ReadOnly);
		Row.Value = std::to_wstring(First.Components.size()) + L" entries";
		if (!Row.ReadOnly)
			Row.DialogValue = Entries;
		Presentation.Properties.push_back(std::move(Row));
	}
	if (Presentation.Targets.size() == 1 && Type.IsA(TCoolBar::StaticIdentity()))
	{
		TPropertyGridRow Row;
		Row.Name = L"Bands";
		Row.Key = "property:Bands";
		Row.Category = PropertyCategoryName(TPropertyCategory::Layout);
		Row.Editor = TPropertyEditorKind::Dialog;
		Row.Description = L"Add, arrange and edit the bands and their child controls.";
		Row.ReadOnly = std::ranges::any_of(First.Components,
			[&](const auto& Id)
			{
				return Node(Document, Id).Opaque.has_value();
			});
		const auto Bands = BandIds(Catalog_, Document, First);
		if (!Row.ReadOnly)
			Row.DialogValue = ReadBands(Document, Bands);
		Row.Value = std::to_wstring(Bands.size()) + L" bands";
		Presentation.Properties.push_back(std::move(Row));
	}
	if (Presentation.Targets.size() == 1 && Type.IsA(TGridPanel::StaticIdentity()))
	{
		std::vector<TGridChildEdit> Children;
		for (const auto& Order : Document.GetData().ZOrder)
			if (Order.Container == First.Id)
			{
				for (const auto& Id : Order.Children)
				{
					const auto& Child = Node(Document, Id);
					if (!Child.Opaque)
						Children.push_back({ Id, Wide(Child.Name), Detail::DocumentCell(Child) });
				}
			}
		TPropertyGridRow Row;
		Row.Key = "property:ControlCollection";
		Row.Name = L"ControlCollection";
		Row.Category = PropertyCategoryName(TPropertyCategory::Layout);
		Row.Description = L"Edit cells and spans of the grid's children.";
		Row.Value = std::to_wstring(Children.size()) + L" controls";
		Row.Editor = TPropertyEditorKind::Dialog;
		Row.DialogValue = TGridChildEdits(Children);
		Presentation.Properties.push_back(std::move(Row));
	}
	std::vector<const TClassDescriptor*> Chain(0);
	for (auto* C = &Type; C; C = C->GetBase())
		Chain.push_back(C);
	for (auto C = Chain.rbegin(); C != Chain.rend(); ++C)
		for (const auto& Event : (*C)->GetDeclaredEvents())
		{
			TPropertyGridRow Row;
			Row.Key = "event:" + std::string(Event.GetName());
			Row.Name = Wide(Event.GetName());
			Row.Description = Event.GetDescription();
			Row.Category = PropertyCategoryName(Event.GetCategory());
			std::string Symbol = "";
			for (const auto& E : First.Events)
				if (E.Name == Event.GetName())
					Symbol = E.Symbol;
			bool Common = true;
			for (const auto& Id : Presentation.Targets)
			{
				const auto& Item = Node(Document, Id);
				const auto* E = Detail::RequireEditingClass(Catalog_, Item, "read component metadata").FindEvent(Event.GetName());
				if (!E || E->GetSignature() != Event.GetSignature())
				{
					Common = false;
					break;
				}
				std::string Current = "";
				for (const auto& Value : Item.Events)
					if (Value.Name == Event.GetName())
						Current = Value.Symbol;
				if (Current != Symbol)
					Row.Mixed = true;
			}
			if (!Common)
				continue;
			if (Event.GetName() == "OnClick")
				for (const auto& Id : Presentation.Targets)
				{
					const auto& N = Node(Document, Id);
					if (N.Class == "TMenuItem" &&
						std::get<std::int64_t>(Value(N, Detail::RequireEditingClass(Catalog_, N, "read component metadata"), "Kind")) !=
							static_cast<std::int64_t>(TMenuItemKind::Command))
						Row.ReadOnly = true;
					else if (N.Class == "TToolBarButton" &&
						std::get<std::int64_t>(Value(N, Detail::RequireEditingClass(Catalog_, N, "read component metadata"), "Style")) ==
							static_cast<std::int64_t>(TToolBarButtonStyle::Separator))
						Row.ReadOnly = true;
				}
			Row.Value = Wide(Symbol);
			if (!Presentable(Row.Value))
			{
				Row.ReadOnly = true;
				Row.Value = InspectorDisplayText(Row.Value);
			}
			if (Base)
			{
				const auto Before = std::ranges::find(Base->Events, Event.GetName(), &TFormEvent::Name);
				const auto Current = std::ranges::find(First.Events, Event.GetName(), &TFormEvent::Name);
				if ((Before == Base->Events.end()) != (Current == First.Events.end()) ||
					(Before != Base->Events.end() && Current != First.Events.end() && *Before != *Current))
					Row.Name += L" *";
			}
			Presentation.Events.push_back(Row);
		}
}

void TDesignerShell::DecoratePreviewPresentation(TPresentation& Presentation) const
{
	if (Presentation.Targets.empty())
		return;
	const auto& Document = Presentation.Snapshot.GetDocument();
	if (std::any_of(Presentation.Targets.begin(), Presentation.Targets.end(),
			[&](const auto& Id)
			{
				return Node(Document, Id).Opaque.has_value();
			}))
		return;
	const auto& First = Node(Document, Presentation.Targets.front());
	if (Preview_ && PreviewOriginal_ && PreviewOriginal_.GetDocument() == Document && Presentation.Targets.size() == 1 && HasActualPreview(First.Id))
	{
		const auto& CurrentType = Detail::RequireEditingClass(Catalog_, First, "describe layout");
		if (CurrentType.IsA(TStatusBar::StaticIdentity()))
		{
			const auto Panels = Preview_.GetReference<TStatusBar>(First.Id).Get()->GetPanels();
			for (auto& Row : Presentation.Properties)
				if (std::holds_alternative<TStatusBarPanelCollection>(Row.DialogValue))
				{
					Row.DialogValue = Panels;
					Row.NonDefault = Panels != TStatusBarPanelCollection{};
				}
		}
		const bool ManagedGeometry = !Detail::HasConfiguredGeometry(CurrentType) && CurrentType.GetLayoutCapabilities().HasMinima();
		std::optional<TPixelBounds> Assigned;
		if (ManagedGeometry)
			Assigned = Preview_.GetReference<TControl>(First.Id).Get()->GetNativeBounds();
		if (Assigned)
		{
			TPropertyGridRow Managed;
			Managed.Key = "geometry:managed";
			Managed.Name = L"Bounds";
			Managed.Category = PropertyCategoryName(TPropertyCategory::Layout);
			Managed.ReadOnly = true;
			Managed.Value = std::to_wstring(Assigned->Left) + L", " + std::to_wstring(Assigned->Top) + L"  " + std::to_wstring(Assigned->Width) +
				L" \u00d7 " + std::to_wstring(Assigned->Height);
			Managed.Description = L"Position and size assigned by the parent control.";
			Presentation.Properties.push_back(std::move(Managed));
		}
	}
	if (Preview_ && PreviewOriginal_ && PreviewOriginal_.GetDocument() == Document && Presentation.Targets.size() == 1)
	{
		const auto& Entry = PreviewEntry(PreviewEntries_, First.Id);
		if (Entry.Kind == TPreviewKind::Blocked || !Entry.OmittedReferences.empty())
		{
			TPropertyGridRow Row;
			Row.Key = "preview:status";
			Row.Name = L"Preview";
			Row.ReadOnly = true;
			Row.Value = Entry.Kind == TPreviewKind::Blocked ? L"Blocked" : L"Limited";
			Row.Description = DisplayWide(Entry.Reason);
			if (!Entry.OmittedReferences.empty())
			{
				Row.Description += L" Unresolved reference assignments omitted in preview:";
				for (const auto& Key : Entry.OmittedReferences)
					Row.Description += L" " + DisplayWide(Key);
			}
			Presentation.Properties.push_back(Row);
			const bool MissingImages = (First.Class == "TListView" || First.Class == "TTreeView") && !HasAvailableImageSources(First.Id);
			if (Entry.Kind == TPreviewKind::Blocked || MissingImages)
				for (auto& Property : Presentation.Properties)
					if (Property.Editor == TPropertyEditorKind::Dialog)
					{
						Property.ReadOnly = true;
						if (MissingImages)
							Property.Description +=
								L" Collection editors require available image sources; clear or replace the unresolved image assignment first.";
					}
		}
	}
}

bool TDesignerShell::HasPendingProperty() const
{
	return (PropertiesGrid_ && PropertiesGrid_->HasPendingEdit()) || (EventsGrid_ && EventsGrid_->HasPendingEdit());
}

std::string TDesignerShell::FileDialogTarget() const
{
	if (!Session_ || Session_->GetSelection().size() != 1)
		return {};
	const auto& N = Node(Session_->GetSnapshot().GetDocument(), Session_->GetSelection().front());
	return N.Class == "TFileOpenDialog" || N.Class == "TFileSaveDialog" ? N.Id : std::string{};
}

void TDesignerShell::OpenFileFilters()
{
	if (FileDialogTarget().empty())
		return;
	FocusProperties();
	if (PropertiesGrid_->SelectRow("property:Filters"))
		PropertiesGrid_->BeginEdit();
}

bool TDesignerShell::AcceptPendingProperty()
{
	const auto Self = Self_;
	if (PropertiesGrid_ && !PropertiesGrid_->AcceptEdit())
		return false;
	if (!Self)
		return false;
	return !EventsGrid_ || EventsGrid_->AcceptEdit();
}

void TDesignerShell::SetDescription(std::wstring_view Text)
{
	std::wstring Native;
	Native.reserve(Text.size());
	for (std::size_t I = 0; I < Text.size(); ++I)
	{
		if (Text[I] == L'\n' && (I == 0 || Text[I - 1] != L'\r'))
			Native += L'\r';
		Native += Text[I];
	}
	Description_->SetText(Native);
}

TPropertyDialogResult TDesignerPropertyGrid::EditDialogCore(const TPropertyDialogRequest& Request)
{
	auto* Shell = Shell_.Get();
	if (!Shell || !Shell->Session_)
		return { TModalResult::Aborted, {} };
	const auto Snapshot = Shell->Session_->GetSnapshot();
	const auto Targets = Shell->InspectorTargets_;
	const auto Serial = Shell->SessionSerial_;
	const auto Key = Request.Key.substr(9);
	if (Targets.size() == 1 && Node(Snapshot.GetDocument(), Targets.front()).Class == "TListView" &&
		(Key == "Columns" || Key == "Items" || Key == "Groups" || Key == "IconSpacing"))
	{
		const auto Kind = Key == "Columns" ? TListDataEditorKind::Columns
			: Key == "Items"               ? TListDataEditorKind::Items
			: Key == "Groups"              ? TListDataEditorKind::Groups
										   : TListDataEditorKind::Spacing;
		return Shell->OpenListEditor(Kind, Request.Current,
			[Accept = Request.TryAccept](const TListDataEditValue& V)
			{
				return Accept(TPropertyDialogValue(V));
			});
	}
	std::vector<std::pair<TComponentRef<TImageList>, std::uint64_t>> ImagePins;
	if (Key == "Images" && Targets.size() == 1)
	{
		const auto Pin = [&](std::string_view Id)
		{
			if (!Shell->HasActualPreview(Id))
				throw std::invalid_argument("Image editing requires an available image source: " + std::string(Id));
			const auto Ref = Shell->Preview_.GetReference<TImageList>(Id);
			if (std::none_of(ImagePins.begin(), ImagePins.end(),
					[&](const auto& P)
					{
						return P.first.GetIdentity() == Ref.GetIdentity();
					}))
				ImagePins.emplace_back(Ref, Detail::ImageRevision(*Ref.Get()));
		};
		Pin(Targets.front());
		for (const auto& N : Snapshot.GetDocument().GetData().Nodes)
			if (N.Class == "TListView" && UsesImageSource(N, Targets.front(), Shell->ComponentCatalog_))
				for (const auto Field : ImageSourceKeys(N))
				{
					const auto Ref = std::get<TDocumentReference>(Value(N, TListView::StaticClass(), Field));
					if (Ref.Id)
						Pin(*Ref.Id);
				}
	}
	auto Pinned = Request;
	if (std::holds_alternative<TCivilPropertyValue>(FindRow(Request.Key)->DialogValue))
	{
		const auto* Plan = Shell->Display_.Metadata ? Shell->Display_.Metadata->Find(Request.Key) : nullptr;
		if (!Plan || !Plan->GetContext().CivilLimits)
			throw std::logic_error("The inspector date range is unavailable.");
		Pinned.CivilLimits = Plan->GetContext().CivilLimits;
	}
	if (std::holds_alternative<TImageListEditValue>(FindRow(Request.Key)->DialogValue))
	{
		const auto* Plan = Shell->Display_.Metadata ? Shell->Display_.Metadata->Find(Request.Key) : nullptr;
		if (!Plan || !Plan->GetContext().ImageOptions)
			throw std::logic_error("The inspector image context is unavailable.");
		Pinned.ImageOptions = Plan->GetContext().ImageOptions;
	}
	if (Request.FontOptions)
	{
		const auto* Plan = Shell->Display_.Metadata ? Shell->Display_.Metadata->Find(Request.Key) : nullptr;
		if (!Plan || !Plan->GetContext().FontOptions)
			throw std::logic_error("The inspector font context is unavailable.");
		Pinned.FontOptions = Plan->GetContext().FontOptions;
	}
	if (Request.ColorOptions)
	{
		const auto* Plan = Shell->Display_.Metadata ? Shell->Display_.Metadata->Find(Request.Key) : nullptr;
		if (!Plan || !Plan->GetContext().ColorOptions)
			throw std::logic_error("The inspector color context is unavailable.");
		Pinned.ColorOptions = Plan->GetContext().ColorOptions;
	}
	const auto PropertyName = Wide(Key);
	if (Targets.size() == 1)
		Pinned.Title = Wide(Node(Snapshot.GetDocument(), Targets.front()).Name) + L"." + PropertyName;
	else
		Pinned.Title = PropertyName + L" (" + std::to_wstring(Targets.size()) + L" components)";
	Pinned.Current = [Root = Shell_, Snapshot, Targets, Serial, Key, RowKey = Request.Key, ImagePins, Current = Request.Current]
	{
		auto* Live = Root.Get();
		if (!Live || !Live->Session_ || Live->SessionSerial_ != Serial || !Current())
			return false;
		for (const auto& Pin : ImagePins)
			if (!Pin.first || Detail::ImageRevision(*Pin.first.Get()) != Pin.second)
				return false;
		const auto Selection = Live->Session_->GetSelection();
		if (!std::equal(Targets.begin(), Targets.end(), Selection.begin(), Selection.end()))
			return false;
		const auto* Row = Live->PropertiesGrid_->FindRow(RowKey);
		if (!Row || Row->Editor != TPropertyEditorKind::Dialog || Row->ReadOnly)
			return false;
		const auto Now = Live->Session_->GetSnapshot();
		if (Key == "Panels" || Key == "ControlCollection" || Key == "Bands" ||
			Key == ButtonCollectionKey(Node(Snapshot.GetDocument(), Targets.front())))
			return &Now.GetDocument() == &Snapshot.GetDocument();
		for (const auto& Id : Targets)
		{
			const auto& Old = Node(Snapshot.GetDocument(), Id);
			const auto Found = std::find_if(Now.GetDocument().GetData().Nodes.begin(), Now.GetDocument().GetData().Nodes.end(),
				[&](const auto& N)
				{
					return N.Id == Id;
				});
			if (Found == Now.GetDocument().GetData().Nodes.end())
				return false;
			const auto& New = *Found;
			if (Old.Class != New.Class)
				return false;
			const auto& Type = Live->Catalog_.PropertyClass(Snapshot.GetDocument().GetData(), Old);
			const auto* Property = Type.FindProperty(Key);
			if (!Property || Property->IsReadOnly() || Property->GetRole() != TPropertyRole::PersistentValue)
				return false;
			if (Property->GetKind() == TValueKind::Font &&
				FontEditorContext(Snapshot.GetDocument(), Id, Key, Live->ComponentCatalog_).InheritedFont !=
					FontEditorContext(Now.GetDocument(), Id, Key, Live->ComponentCatalog_).InheritedFont)
				return false;
			if (Property->GetKind() == TValueKind::Color || Property->GetKind() == TValueKind::Pen || Property->GetKind() == TValueKind::Brush)
			{
				const auto Before = ColorEditorContext(Snapshot.GetDocument(), Id, Key, Live->ComponentCatalog_);
				const auto After = ColorEditorContext(Now.GetDocument(), Id, Key, Live->ComponentCatalog_);
				if (Before.ParentColor != After.ParentColor || Before.SemanticDefault != After.SemanticDefault)
					return false;
			}
			std::vector<std::string_view> Members{ Key };
			for (const auto* Group : Type.GetEffectiveGroups())
				if (std::find(Group->GetMembers().begin(), Group->GetMembers().end(), Key) != Group->GetMembers().end())
					Members.assign(Group->GetMembers().begin(), Group->GetMembers().end());
			if (Key == "Images" && !ImageReferencesEqual(Snapshot.GetDocument(), Now.GetDocument(), Id, Live->ComponentCatalog_))
				return false;
			if (Key == "ImageIndex")
			{
				const auto Source = ImageSlotSource(Snapshot.GetDocument(), Id, Live->ComponentCatalog_);
				const auto CurrentSource = ImageSlotSource(Now.GetDocument(), Id, Live->ComponentCatalog_);
				if (!Source.Document || !CurrentSource.Document || Source.Id != CurrentSource.Id ||
					Source.Document->GetData().Nodes.front().Name != CurrentSource.Document->GetData().Nodes.front().Name ||
					!ImageProfileEqual(*Source.Document, *CurrentSource.Document, Source.Id, Live->ComponentCatalog_))
					return false;
			}
			for (const auto Member : Members)
				if (InspectorValue(Snapshot.GetDocument(), Old, Type, Member) != InspectorValue(Now.GetDocument(), New, Type, Member))
					return false;
		}
		return true;
	};
	Pinned.TryAccept = [Current = Pinned.Current, Accept = Request.TryAccept](const TPropertyDialogValue& Value)
	{
		if (!Current())
			return TPropertyAcceptResult{ false, L"The inspector target or correlated value changed." };
		return Accept(Value);
	};
	if (Targets.size() == 1)
	{
		const auto& Inspected = Node(Snapshot.GetDocument(), Targets.front());
		if (Pinned.PanelsOptions && Shell->HasActualPreview(Inspected.Id))
		{
			auto& Bar = *Shell->Preview_.GetReference<TStatusBar>(Inspected.Id).Get();
			Pinned.PanelsOptions->Value = Bar.GetPanels();
			for (const auto& N : Snapshot.GetDocument().GetData().Nodes)
				if (N.Parent.Id == Inspected.Id && Shell->HasActualPreview(N.Id))
					Pinned.PanelsOptions->Controls.emplace_back(Wide(N.Name), Shell->Preview_.GetReference<TWinControl>(N.Id));
		}
		if (Key == "Images" && Inspected.Class == "TImageList")
			Pinned.ImageOptions = ImageDialogOptions(Snapshot.GetDocument(), Inspected.Id, Shell->ComponentCatalog_);
		if (Key == "ImageIndex" &&
			(Inspected.Class == "TTabSheet" || Inspected.Class == "TMenuItem" || Inspected.Class == "TAction" ||
				Inspected.Class == "TToolBarButton" || Inspected.Class == "TActionClientItem"))
		{
			const auto Source = ImageSlotSource(Snapshot.GetDocument(), Inspected.Id, Shell->ComponentCatalog_);
			if (Source.Document)
			{
				Pinned.ImageOptions = ImageDialogOptions(*Source.Document, Source.Id, Shell->ComponentCatalog_);
				Pinned.ImageOptions->Title = L"Choose Image - " + Pinned.Title;
				Pinned.ImageOptions->Mode = TImageListDialogMode::Choose;
				Pinned.ImageOptions->SelectedIndex = std::get<std::int64_t>(*Request.DialogValue);
			}
		}
	}
	TDesignerShell::TModalCommandScope Modal(*Shell);
	if (Targets.size() == 1 && Key == ButtonCollectionKey(Node(Snapshot.GetDocument(), Targets.front())))
	{
		auto Dialog = MakeComponent<TButtonCollectionEditor>(TConstructionContext(GetContext()), Pinned, Snapshot.GetDocument(), Targets.front());
		return Dialog->Execute(*Shell);
	}
	if (Key == "Bands" && Targets.size() == 1)
	{
		auto Dialog = MakeComponent<TBandsEditor>(TConstructionContext(GetContext()), Pinned, Snapshot.GetDocument(), Targets.front());
		return Dialog->Execute(*Shell);
	}
	const auto* Plan = Shell->Display_.Metadata ? Shell->Display_.Metadata->Find(Request.Key) : nullptr;
	return EditPropertyDialog(Pinned, Plan ? Plan->GetProperty() : nullptr);
}

void TDesignerShell::DescribeProperty()
{
	DescriptionDirty_ = true;
	const auto Describe = [&]
	{
		if (!Description_ || !EventsGrid_)
			return;
		const auto& Grid = ActiveInspectorGrid();
		// The bold label names the selected row; the text below explains it.
		std::wstring Name = L"";
		std::vector<std::wstring> Lines;
		if (const auto* Row = Grid.GetSelectedRow())
		{
			Name = Row->Name;
			if (!Grid.GetError().empty())
			{
				auto Error = Grid.GetError();
				const auto Prefix = Row->Name + L": ";
				if (Error.starts_with(Prefix))
					Error.remove_prefix(Prefix.size());
				Lines.emplace_back(Error);
			}
			if (Row->ReadOnly)
				Lines.push_back(L"Read-only.\nValue: " + DisplayWide(Utf8(Row->Value)));
			if (Row->Mixed)
				Lines.push_back(L"Values differ across the selected components.");
			if (!Row->Description.empty())
				Lines.push_back(Row->Description);
		}
		else
			Lines.emplace_back(Grid.GetCaption());
		std::wstring Description = L"";
		for (const auto& Line : Lines)
		{
			if (!Description.empty())
				Description += L"\n";
			Description += Line;
		}
		StatusDirty_ = true;
		if (DescriptionLabel_->GetCaption() != Name)
			DescriptionLabel_->Caption = Name;
		SetDescription(Description);
	};
	Describe();
	DescriptionDirty_ = false;
	if (!Busy_ && !CompletingCommands_ && !CommandCompletionDepth_)
		RenderStatus();
}

TPropertyGrid& TDesignerShell::ActiveInspectorGrid() const
{
	return EventsShown_ ? *EventsGrid_ : *PropertiesGrid_;
}

void TDesignerShell::SyncInspectorToolbar()
{
	const bool Categorized = PropertiesGrid_->GetPropertySort() == TPropertySort::Categorized;
	// A check group keeps one checked item, so the old one is cleared first.
	const auto Check = [](TToolBarButton& On, TToolBarButton& Off)
	{
		Off.SetLocalChecked(false);
		On.SetLocalChecked(true);
	};
	Check(Categorized ? *InspectorTools_[0] : *InspectorTools_[1], Categorized ? *InspectorTools_[1] : *InspectorTools_[0]);
	Check(EventsShown_ ? *InspectorTools_[3] : *InspectorTools_[2], EventsShown_ ? *InspectorTools_[2] : *InspectorTools_[3]);
}

void TDesignerShell::ShowInspectorPage(bool Events)
{
	if (Events == EventsShown_)
	{
		SyncInspectorToolbar();
		return;
	}
	if (!AcceptPendingProperty())
	{
		SyncInspectorToolbar();
		return;
	}
	EventsShown_ = Events;
	// The grids share the inspector frame, so swapping them realigns only that frame.
	// The frame permits one visible client grid, so the previous grid is hidden first.
	auto& Previous = Events ? *PropertiesGrid_ : *EventsGrid_;
	auto& Next = Events ? *EventsGrid_ : *PropertiesGrid_;
	Previous.Visible = false;
	Next.Visible = true;
	SyncInspectorToolbar();
	DescribeProperty();
}

void TDesignerShell::SetInspectorSort(TPropertySort Sort)
{
	if (!AcceptPendingProperty())
	{
		SyncInspectorToolbar();
		return;
	}
	PropertiesGrid_->SetPropertySort(Sort);
	EventsGrid_->SetPropertySort(Sort);
	SyncInspectorToolbar();
	DescribeProperty();
}

void TDesignerShell::UpdateInspector(const TPresentation& Presentation, const TShellEffectPlan* Effects)
{
	bool Discarded = false;
	std::wstring Reason = L"";
	for (auto* Grid : { PropertiesGrid_, EventsGrid_ })
		if (Grid->HasPendingEdit() && !InspectorCommit_)
		{
			bool Changed = Presentation.Targets != InspectorTargets_ || !InspectorSnapshot_;
			const auto Key = std::string(Grid->GetSelectedKey());
			const bool Events = Key.starts_with("event:");
			const auto PropertyKey = std::string_view(Key).substr(Events ? 6 : 9);
			const auto& Rows = Events ? Presentation.Events : Presentation.Properties;
			if (std::none_of(Rows.begin(), Rows.end(),
					[&](const auto& R)
					{
						return R.Key == Key;
					}))
				Changed = true;
			if (!Changed && !Events)
			{
				const auto* Old = Grid->FindRow(Key);
				const auto New = std::find_if(Rows.begin(), Rows.end(),
					[&](const auto& R)
					{
						return R.Key == Key;
					});
				if (Old && Old->Editor == TPropertyEditorKind::Reference)
				{
					if (New->Editor != TPropertyEditorKind::Reference || New->ReadOnly || New->ChoiceToken != Old->ChoiceToken ||
						!Presentation.Metadata)
						Changed = true;
					else
					{
						const auto Choices = ResolveInspectorChoices(Presentation.Snapshot.GetDocument(), ComponentCatalog_, *Presentation.Metadata,
							Presentation.Targets, Presentation.Policy, Key);
						if (!std::ranges::equal(Detail::TPropertyGridChoicesAccess::EditingChoices(*Grid), Choices))
							Changed = true;
					}
				}
			}
			if (!Changed)
				for (const auto& Id : Presentation.Targets)
				{
					const auto& Previous = Node(InspectorSnapshot_.GetDocument(), Id);
					const auto& Current = Node(Presentation.Snapshot.GetDocument(), Id);
					if (!Events && (PropertyKey == "ControlCollection" || PropertyKey == "Bands" || PropertyKey == ButtonCollectionKey(Current)))
					{
						Changed = &InspectorSnapshot_.GetDocument() != &Presentation.Snapshot.GetDocument();
						continue;
					}
					if (!Events && PropertyKey == "Name")
					{
						if (Previous.Name != Current.Name)
							Changed = true;
						continue;
					}
					if (Events)
					{
						std::string_view A, B;
						for (const auto& E : Previous.Events)
							if (E.Name == PropertyKey)
								A = E.Symbol;
						for (const auto& E : Current.Events)
							if (E.Name == PropertyKey)
								B = E.Symbol;
						if (A != B)
							Changed = true;
					}
					else
					{
						const auto& Type = Catalog_.PropertyClass(InspectorSnapshot_.GetDocument().GetData(), Previous);
						std::vector<std::string_view> Members{ PropertyKey };
						for (const auto* Group : Type.GetEffectiveGroups())
							if (std::find(Group->GetMembers().begin(), Group->GetMembers().end(), PropertyKey) != Group->GetMembers().end())
								Members.assign(Group->GetMembers().begin(), Group->GetMembers().end());
						for (const auto Member : Members)
							if (InspectorValue(InspectorSnapshot_.GetDocument(), Previous, Type, Member) !=
								InspectorValue(Presentation.Snapshot.GetDocument(), Current,
									Catalog_.PropertyClass(Presentation.Snapshot.GetDocument().GetData(), Current), Member))
								Changed = true;
					}
				}
			if (Changed)
			{
				Grid->CancelEdit();
				Discarded = true;
				Reason = L"Pending property edit discarded because its targets, property or model value changed.";
			}
		}
	if (Presentation.Targets != InspectorTargets_)
	{
		PropertiesGrid_->Clear();
		EventsGrid_->Clear();
	}
	PropertiesGrid_->Enabled = !Presentation.Targets.empty();
	EventsGrid_->Enabled = !Presentation.Targets.empty();
	Detail::TPropertyGridChoicesAccess::SetSource(
		*PropertiesGrid_, *this,
		+[](TComponent& Receiver, std::string_view Key)
		{
			auto& Shell = static_cast<TDesignerShell&>(Receiver);
			const auto* Session = Shell.Session_.get();
			const auto Snapshot = Session->GetSnapshot();
			const auto Targets = Shell.InspectorTargets_;
			if (!Shell.InspectorSnapshot_ || !Shell.Display_.Snapshot || &Shell.Display_.Snapshot.GetDocument() != &Snapshot.GetDocument() ||
				&Shell.InspectorSnapshot_.GetDocument() != &Snapshot.GetDocument() || !std::ranges::equal(Session->GetSelection(), Targets))
				throw std::logic_error("The inspector reference source changed.");
			if (!Shell.Display_.Metadata)
				throw std::logic_error("The inspector metadata is unavailable.");
			auto Result = ResolveInspectorChoices(
				Snapshot.GetDocument(), Shell.ComponentCatalog_, *Shell.Display_.Metadata, Targets, Session->GetDocumentPolicy(), Key);
			if (Shell.Session_.get() != Session || &Session->GetSnapshot().GetDocument() != &Snapshot.GetDocument() ||
				!std::ranges::equal(Session->GetSelection(), Targets))
				throw std::logic_error("The inspector reference source changed during enumeration.");
			return Result;
		});
	if (!Effects || Effects->Properties)
	{
		PropertiesGrid_->SetRows(Presentation.Properties);
	}
	if (!Effects || Effects->Events)
	{
		EventsGrid_->SetRows(Presentation.Events);
	}
	PropertiesGrid_->SetCaption(Presentation.Targets.empty() ? L"No selection" : L"");
	const bool OpaqueSelection = std::any_of(Presentation.Targets.begin(), Presentation.Targets.end(),
		[&](const auto& Id)
		{
			return Node(Presentation.Snapshot.GetDocument(), Id).Opaque.has_value();
		});
	EventsGrid_->SetCaption(Presentation.Targets.empty() ? L"No selection"
			: Presentation.Events.empty()                ? (OpaqueSelection ? L"No persisted events." : L"No events declared by the selected class.")
														 : L"");
	InspectorSnapshot_ = Presentation.Snapshot;
	InspectorTargets_ = Presentation.Targets;
	DescribeProperty();
	if (Discarded)
	{
		SetDescription(Reason);
		Status(Reason, TStatusKind::Error);
	}
}

TPropertyAcceptResult TDesignerShell::AcceptProperty(TPropertyGrid&, const TPropertyGridEdit& Request)
{
	Detail::TApplicationFailureScope ApplicationFailure;
	if (!Session_ || Display_.Targets.empty())
		return { false, L"No component is selected." };
	const auto Targets = Display_.Targets;
	const auto* Session = Session_.get();
	const bool Events = Request.Key.starts_with("event:");
	const auto* MetadataPlan = !Events && Display_.Metadata ? Display_.Metadata->Find(Request.Key) : nullptr;
	const auto PropertyKey = MetadataPlan && MetadataPlan->GetProperty() ? MetadataPlan->GetProperty()->GetName() : PropertyName(Request);
	const auto Snapshot = Session_->GetSnapshot();
	const auto Selected = Session_->GetSelection();
	if (!std::equal(Targets.begin(), Targets.end(), Selected.begin(), Selected.end()))
		return { false, L"The inspector selection changed." };
	try
	{
		auto Edit = Session_->BeginEdit((Events ? "Set event " : "Set ") + std::string(PropertyKey));
		for (std::size_t TargetIndex = 0; TargetIndex < Targets.size(); ++TargetIndex)
		{
			const auto& Id = Targets[TargetIndex];
			const auto& Item = Node(Snapshot.GetDocument(), Id);
			if (!Events && PropertyKey == "Name")
			{
				if (Targets.size() != 1)
					throw std::invalid_argument("Name is unavailable for multiple selection.");
				Edit.Rename(Id, Utf8(Request.Text));
				continue;
			}
			if (!Events && PropertyKey == "PageIndex" && (Item.Class == "TNotebook" || Item.Class == "TTabbedNotebook"))
			{
				const auto Text = Utf8(Request.Text);
				int Index;
				const auto [End, Error] = std::from_chars(Text.data(), Text.data() + Text.size(), Index);
				const auto& Orders = Snapshot.GetDocument().GetData().ZOrder;
				const auto Pages = std::ranges::find(Orders, Id, &TFormZOrder::Container);
				if (Error != std::errc{} || End != Text.data() + Text.size() || Index < -1 ||
					(Index >= 0 && (Pages == Orders.end() || static_cast<std::size_t>(Index) >= Pages->Children.size())))
					throw std::invalid_argument("PageIndex must identify an existing page, or -1 for automatic selection.");
				const auto Active = Index < 0 ? TDocumentReference{} : TDocumentReference(Pages->Children[Index]);
				Edit.SetProperties(Id, std::array{ TFormProperty("ActivePage", Active) });
				continue;
			}
			if (!Events && Request.DialogValue && PropertyKey == ButtonCollectionKey(Item))
			{
				ApplyButtonCollection(Edit, Item, std::get<TButtonEntryEdits>(*Request.DialogValue));
				continue;
			}
			if (PropertyKey == "Bands" && Request.DialogValue)
			{
				ApplyBands(Catalog_, Edit, Id, std::get<TCoolBandEdits>(*Request.DialogValue));
				continue;
			}
			if (PropertyKey == "ControlCollection" && Request.DialogValue)
			{
				const auto& Children = std::get<TGridChildEdits>(*Request.DialogValue);
				for (const auto& Child : Children.GetValues())
				{
					if (Node(Snapshot.GetDocument(), Child.Id).Parent.Id != Id)
						throw std::invalid_argument("Grid membership changed.");
					const auto Cell = Child.Cell;
					Edit.SetProperties(Child.Id,
						std::array{ TFormProperty("Column", std::int64_t{ Cell.Column }), TFormProperty("Row", std::int64_t{ Cell.Row }),
							TFormProperty("ColumnSpan", std::int64_t{ Cell.ColumnSpan }), TFormProperty("RowSpan", std::int64_t{ Cell.RowSpan }) });
				}
				continue;
			}
			const auto& Type = Catalog_.PropertyClass(Snapshot.GetDocument().GetData(), Item);
			if (Events)
			{
				if (!Type.FindEvent(PropertyKey))
					throw std::invalid_argument("The selected class does not declare this event.");
				if (Request.Text.empty())
					Edit.ClearEvent(Id, PropertyKey);
				else
					Edit.SetEventSymbol(Id, PropertyKey, Utf8(Request.Text));
			}
			else
			{
				if (Request.DialogValue)
				{
					if (!Display_.Metadata)
						throw std::logic_error("The inspector metadata plan is unavailable.");
					const auto* Plan = Display_.Metadata->Find(Request.Key);
					if (!Plan)
						throw std::invalid_argument("The dialog property is unavailable.");
					const auto Candidate = Display_.Metadata->ConvertDialog(Request.Key, *Request.DialogValue, TargetIndex);
					if (!Candidate.Error.empty())
						throw std::invalid_argument(Utf8(Candidate.Error));
					if (Candidate.ImageRemap)
					{
						if (Targets.size() != 1)
							throw std::invalid_argument("Apply one typed image list edit.");
						ApplyImageEdit(Edit, Snapshot.GetDocument(), Item, ComponentCatalog_, *Candidate.ImageRemap);
					}
					else
					{
						std::vector<TFormProperty> Patch;
						Patch.reserve(Candidate.Values.size());
						for (const auto& V : Candidate.Values)
							Patch.emplace_back(V.Name,
								Detail::CaptureFormValue(V.Value,
									[&](const auto& Ref) -> std::string
									{
										for (const auto& N : Snapshot.GetDocument().GetData().Nodes)
											if (N.Parent.Id == Id && HasActualPreview(N.Id) &&
												Preview_.GetReference(N.Id).GetIdentity() == Ref.GetIdentity())
												return N.Id;
										throw std::invalid_argument("The selected control no longer belongs to the status bar.");
									}));
						Edit.SetProperties(Id, Patch);
					}
					continue;
				}
				const auto* Property = Type.FindProperty(PropertyKey);
				if (!Property || Property->IsReadOnly() || Property->GetRole() != TPropertyRole::PersistentValue)
					throw std::invalid_argument("The property is read-only.");
				TFormValue Value;
				if (Property->GetKind() == TValueKind::ComponentReference)
				{
					const auto* Row = PropertiesGrid_->FindRow(Request.Key);
					const auto Choices = PropertiesGrid_->ResolveChoices(Request.Key);
					const bool Editing = PropertiesGrid_->HasPendingEdit() && PropertiesGrid_->GetSelectedKey() == Request.Key;
					if (!InspectorSnapshot_ || InspectorTargets_ != Targets || !Row || Row->Editor != TPropertyEditorKind::Reference ||
						(Editing && !std::ranges::equal(Detail::TPropertyGridChoicesAccess::EditingChoices(*PropertiesGrid_), Choices)) ||
						(Request.Choice ? *Request.Choice >= Choices.size() || Choices[*Request.Choice].Token != Request.Text
										: std::none_of(Choices.begin(), Choices.end(),
											  [&](const auto& C)
											  {
												  return C.Token == Request.Text;
											  })))
						throw std::invalid_argument("The reference choices changed; select the property again.");
					const auto& OldItem = Node(InspectorSnapshot_.GetDocument(), Id);
					const auto* OldProperty = Catalog_.PropertyClass(InspectorSnapshot_.GetDocument().GetData(), OldItem).FindProperty(PropertyKey);
					if (!OldProperty || !CompatibleProperty(*Property, *OldProperty) ||
						InspectorValue(InspectorSnapshot_.GetDocument(), OldItem,
							Catalog_.PropertyClass(InspectorSnapshot_.GetDocument().GetData(), OldItem),
							PropertyKey) != InspectorValue(Snapshot.GetDocument(), Item, Type, PropertyKey))
						throw std::invalid_argument("The reference target or value changed.");
					Value = ReferenceFromToken(Utf8(Request.Text));
				}
				else
				{
					if (!Display_.Metadata)
						throw std::logic_error("The inspector metadata plan is unavailable.");
					// Field and member rows clone the captured value, so the basis must be unchanged.
					const bool Geometry = Property->GetKind() == TValueKind::Geometry;
					if (Geometry || Display_.Metadata->Find(Request.Key)->IsRecordMember())
					{
						if (!InspectorSnapshot_)
							throw std::invalid_argument("The selected value is unavailable.");
						const auto& Before = Node(InspectorSnapshot_.GetDocument(), Id);
						const auto& BeforeType = Catalog_.PropertyClass(InspectorSnapshot_.GetDocument().GetData(), Before);
						if (InspectorValue(InspectorSnapshot_.GetDocument(), Before, BeforeType, PropertyKey) !=
							InspectorValue(Snapshot.GetDocument(), Item, Type, PropertyKey))
							throw std::invalid_argument(Geometry ? "The selected geometry changed; select the field again."
																 : "The selected value changed; select the field again.");
					}
					const auto Converted = Display_.Metadata->Convert(
						Request.Key, Request.Text, Display_.Metadata->Find(Request.Key)->GetRow().Choices, Request.Choice, TargetIndex);
					if (!Converted.Value)
						throw std::invalid_argument(Utf8(Converted.Error));
					Value = std::visit(
						[](const auto& V) -> TFormValue
						{
							if constexpr (std::is_same_v<std::decay_t<decltype(V)>, TMetadataReferenceValue>)
								throw std::logic_error("Reference edits require their document identity lease.");
							else
								return Detail::ConvertPropertyValue(TPropertyValue(V));
						},
						*Converted.Value);
				}
				if (PropertyKey == "Checked" && Type.IsA(TRadioButton::StaticIdentity()) && std::get<bool>(Value) && Item.Parent.Id)
				{
					const auto Draft = Edit.GetDocument();
					for (const auto& Sibling : Draft.GetData().Nodes)
						if (Sibling.Id != Id && !Sibling.Opaque && Sibling.Parent.Id == Item.Parent.Id &&
							Detail::RequireEditingClass(Catalog_, Sibling, "edit radio checks").IsA(TRadioButton::StaticIdentity()))
						{
							const auto& SiblingType = Detail::RequireEditingClass(Catalog_, Sibling, "edit radio checks");
							if (std::get<bool>(DclDesigner::Value(Sibling, SiblingType, "Checked")))
								Edit.SetProperties(Sibling.Id, std::array{ TFormProperty("Checked", false) });
						}
				}
				Edit.SetProperties(Id, std::array{ TFormProperty{ PropertyKey, Value } });
			}
		}
		if (Session_.get() != Session || !Self_)
			return { false, L"The editing session changed." };
		InspectorCommit_ = true;
		bool Changed = false;
		try
		{
			Changed = Session_->Commit(std::move(Edit));
		}
		catch (...)
		{
			InspectorCommit_ = false;
			throw;
		}
		InspectorCommit_ = false;
		if (!Changed && !Events && (PropertyKey == "ActivePage" || PropertyKey == "ActiveCard") && Preview_)
		{
			auto Choices = PreviewPages_;
			std::vector<TComponentRef<TTabSheet>> Sheets;
			for (const auto& Id : Targets)
			{
				if (!HasActualPreview(Id))
					continue;
				std::erase_if(Choices,
					[&](const auto& P)
					{
						return P.first == Id;
					});
				std::string Sheet = Utf8(Request.Text);
				if (Sheet.empty())
					for (const auto& O : Snapshot.GetDocument().GetData().ZOrder)
						if (O.Container == Id && !O.Children.empty())
							Sheet = O.Children.front();
				if (!Sheet.empty() && HasActualPreview(Sheet))
				{
					Choices.emplace_back(Id, Sheet);
					Sheets.push_back(Preview_.GetReference<TTabSheet>(Sheet));
				}
			}
			Detail::PreviewPages(Sheets);
			PreviewPages_.swap(Choices);
			ModelSelectionPending_ = true;
		}
		return {};
	}
	catch (const TFormError& Error)
	{
		if (const auto Application = Detail::TApplicationFailureScope::CurrentError())
			std::rethrow_exception(Application);
		OperationError_ = std::current_exception();
		auto Message = Diagnostic(Error);
		const auto& First = Node(Snapshot.GetDocument(), Targets.front());
		if (!First.Opaque)
			if (const auto* Property = Detail::RequireEditingClass(Catalog_, First, "read component metadata").FindProperty(PropertyKey);
				Property && !Property->GetDescription().empty())
				Message += L"\n" + std::wstring(Property->GetDescription());
		return { false, std::move(Message) };
	}
	catch (const std::invalid_argument&)
	{
		if (const auto Application = Detail::TApplicationFailureScope::CurrentError())
			std::rethrow_exception(Application);
		OperationError_ = std::current_exception();
		return { false, ErrorText(OperationError_) };
	}
	catch (const std::out_of_range&)
	{
		if (const auto Application = Detail::TApplicationFailureScope::CurrentError())
			std::rethrow_exception(Application);
		OperationError_ = std::current_exception();
		return { false, ErrorText(OperationError_) };
	}
	catch (const TImageError&)
	{
		if (const auto Application = Detail::TApplicationFailureScope::CurrentError())
			std::rethrow_exception(Application);
		OperationError_ = std::current_exception();
		return { false, ErrorText(OperationError_) };
	}
}

void TDesignerShell::ObserveSession()
{
	ModelSubscription_.Reset();
	InspectorSnapshot_ = {};
	InspectorTargets_.clear();
	PropertiesGrid_->Clear();
	EventsGrid_->Clear();
	ModelContentPending_ = false;
	ModelSelectionPending_ = false;
	ModelError_ = {};
	StatusContentRevision_ = 0;
	StatusSelectionRevision_ = 0;
	StatusDirty_ = true;
	PendingChanges_.Reset();
	FullRecoveryRevision_.reset();
	ModelSubscription_ = Session_->Observe(this, ModelChanged);
}

void TDesignerShell::ModelChanged(void* Receiver, const TEditingChange& Change) noexcept
{
	auto& Shell = *static_cast<TDesignerShell*>(Receiver);
	const auto Self = Shell.Self_;
	if (!Self)
		return;
	if (!Shell.Busy_)
	{
		Shell.BrowserCaretId_.clear();
		Shell.BrowserAnchorId_.clear();
	}
	Shell.StatusContentRevision_ = Change.ContentRevision;
	Shell.StatusSelectionRevision_ = Change.SelectionRevision;
	Shell.StatusDirty_ = true;
	try
	{
		Shell.InvalidateCommandContext();
	}
	catch (...)
	{
		Shell.ModelError_ = std::current_exception();
		Detail::TFormAccess::ReportDeferred(Shell, Shell.ModelError_, TDeferredFailureSource::EditorPreview);
	}
	if (auto Editor = Shell.ActiveTreeEditor_; Editor && !Editor.Get()->Accepting_)
		Editor.Get()->Abort();
	if (auto Editor = Shell.ActiveListEditor_; Editor && !Detail::TListDataDialogAccess::Accepting(*Editor.Get()))
		Detail::TListDataDialogAccess::Abort(*Editor.Get());
	if (Change.Content)
	{
		if (!Change.Envelope)
			std::terminate();
		Shell.PendingChanges_.Append(Change.Envelope);
	}
	Shell.ModelContentPending_ = Shell.ModelContentPending_ || Change.Content;
	Shell.ModelSelectionPending_ = Shell.ModelSelectionPending_ || Change.Selection;
	try
	{
		Shell.InvalidateContext();
	}
	catch (...)
	{
		Shell.ModelError_ = std::current_exception();
		Detail::TFormAccess::ReportDeferred(Shell, Shell.ModelError_, TDeferredFailureSource::EditorPreview);
	}
	if (Shell.Busy_ || Shell.InspectorCommit_)
		return;
	try
	{
		TDispatchScope Dispatch(Shell.GetContext());
		TWork Work(Shell, true);
		Shell.FlushModelChanges();
		if (Self && Shell.SelectionStatusDirty_)
			Shell.DeferredProjection(TDeferredFailureSource::Status,
				[&]
				{
					Shell.UpdateSelectionStatus();
				});
		if (Self && Shell.RestorePending_)
			Shell.DeferredProjection(TDeferredFailureSource::Adornments,
				[&]
				{
					if (auto Hook = std::exchange(Shell.ObserverAdornmentHook_, nullptr))
					{
						++Shell.ObserverAdornmentConsumptions_;
						Hook();
					}
					Shell.QueueAdornment();
				});
		if (Self)
			Shell.CommandActions_->Update();
		if (Self)
			Shell.DeferredProjection(TDeferredFailureSource::Status,
				[&]
				{
					Shell.RenderStatus();
				});
	}
	catch (...)
	{
		if (Self)
			Self.Get()->ProjectionFailure(std::current_exception());
	}
}

void TDesignerShell::FlushModelChanges()
{
	if (InspectorCommit_ || !Self_ || !Session_)
		return;
	const bool Content = ModelContentPending_, Selection = ModelSelectionPending_;
	ModelContentPending_ = false;
	ModelSelectionPending_ = false;
	if (Content)
	{
		const auto Self = Self_;
		auto Batch = std::move(PendingChanges_);
		PendingChanges_.Reset();
		bool Published = false;
		try
		{
			auto Envelope = Batch.Seal();
			Published = PublishChange(*Envelope);
		}
		catch (...)
		{
			if (!Self)
				return;
			const auto Error = std::current_exception();
			const auto Revision = Session_->GetContentRevision();
			ProjectionFailure(Error);
			DeferredProjection(TDeferredFailureSource::Status,
				[&]
				{
					RenderStatus();
				});
			if (Self_ && Session_ && FullRecoveryRevision_ != Revision)
			{
				FullRecoveryRevision_ = Revision;
				try
				{
					TShellEffectPlan Recovery;
					Recovery.FullReason = TShellFullReason::Recovery;
					Present(PrepareProjection(*Session_), &Recovery);
					if (Self)
						CompletePreviewRecovery();
				}
				catch (...)
				{
					if (Self)
						Self.Get()->ProjectionFailure(std::current_exception());
				}
			}
		}
		(void)Published;
		return;
	}
	if (Selection)
	{
		RevealPages(Session_->GetSelection().empty() ? std::string_view{} : Session_->GetSelection().back());
		Advance(SelectionSerial_);
		RestorePending_ = true;
		auto Presentation = PreparePresentation(*Session_);
		if (BrowserStale_ || SelectorStale_)
			SyncBrowser(Presentation);
		else
			SyncSelection(Presentation);
		CheckLive();
		UpdateInspector(Presentation);
		Display_ = std::move(Presentation);
		SyncMenuEditors();
		SyncToolbarEditors();
		SelectionStatusDirty_ = true;
	}
}

void TDesignerShell::ProjectionFailure(std::exception_ptr Error) noexcept
{
	ModelError_ = Error;
	ProjectionError_ = Error;
	StatusDirty_ = true;
	ModelContentPending_ = false;
	ModelSelectionPending_ = false;
	PendingChanges_.Reset();
	Display_ = {};
	Scene_ = {};
	RestorePending_ = false;
	BrowserStale_ = true;
	SelectorStale_ = true;
	try
	{
		Components_->SetViewMarks({});
	}
	catch (...)
	{
		Detail::TFormAccess::ReportDeferred(*this, std::current_exception(), TDeferredFailureSource::ControlViews);
	}
	// Retirement publishes an inactive attachment before any fallible cleanup.
	// A retirement error is reported as the failed view's more specific error.
	try
	{
		Canvas_->Detach();
	}
	catch (...)
	{
		Detail::TFormAccess::ReportDeferred(*this, std::current_exception(), TDeferredFailureSource::ControlViews);
	}
	Preview_ = {};
	Detail::TFormAccess::ReportDeferred(*this, ModelError_, TDeferredFailureSource::EditorPreview);
}

void TDesignerShell::ShowModelError()
{
	const auto Error = ModelError_;
	if (!Error)
		return;
	PropertiesGrid_->CancelEdit();
	EventsGrid_->CancelEdit();
	PropertiesGrid_->Clear();
	EventsGrid_->Clear();
	try
	{
		std::rethrow_exception(Error);
	}
	catch (const std::exception&)
	{
		SetDescription(L"The document changed, but its views could not be refreshed. Use Retry Preview.");
		Status(ErrorText(std::current_exception()), TStatusKind::Error);
	}
	ModelError_ = {};
}
