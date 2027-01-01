namespace Detail
{
	void ValidateTreeText(const TPropertyValue& Value)
	{
		const auto& Text = std::get<std::wstring>(Value);
		TControl::ValidateCaption(Text);
		if (Text.find_first_of(L"\r\n") != Text.npos)
			throw std::invalid_argument("Tree document text requires bounded single-line UTF-16.");
	}

	void ValidateTreeSlot(const TPropertyValue& Value)
	{
		const auto Index = std::get<std::int64_t>(Value);
		if (Index < -1 || Index > INT_MAX)
			throw std::out_of_range("Tree image index exceeds native range.");
	}

	template<bool Selected>
	TPropertyDescriptor TreeSlotProperty()
	{
		return TPropertyDescriptor(
			Selected ? "SelectedImageIndex" : "ImageIndex", TValueKind::Integer,
			[](const TComponent& C) -> TPropertyValue
			{
				const auto& N = DescriptorReceiver<TTreeNode>(C);
				const auto Index = Selected ? N.GetSelectedImageIndex() : N.GetImageIndex();
				return Index ? static_cast<std::int64_t>(*Index) : std::int64_t{ -1 };
			},
			[](TComponent& C, const TPropertyValue& V)
			{
				auto& N = DescriptorReceiver<TTreeNode>(C);
				const auto Index = std::get<std::int64_t>(V);
				const auto Value = Index < 0 ? std::optional<std::size_t>{} : std::optional<std::size_t>{ static_cast<std::size_t>(Index) };
				if constexpr (Selected)
					N.SetSelectedImageIndex(Value);
				else
					N.SetImageIndex(Value);
			},
			nullptr, TPropertyRole::PersistentValue, ValidateTreeSlot, nullptr,
			[](TComponent& C)
			{
				(void)DescriptorReceiver<TTreeNode>(C);
			},
			L"Index in the owning TreeView's Images; -1 means none. Without a source the stored index is dormant.", {},
			TReferenceLoadPhase::References, nullptr,
			TCollectionAccess::PrepareTreeNodeWrite<Selected ? TCollectionAccess::TTreeNodeWriteKind::SelectedImage
															 : TCollectionAccess::TTreeNodeWriteKind::Image>)
			.WithCategory(TPropertyCategory::Appearance)
			.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::ImageIndex));
	}

	TPropertyDescriptor TreeParentProperty()
	{
		return TPropertyDescriptor(
			"ParentNode", TValueKind::ComponentReference,
			[](const TComponent& C) -> TPropertyValue
			{
				return TComponentRef<TComponent>(DescriptorReceiver<TTreeNode>(C).GetParentNode());
			},
			[](TComponent& C, const TPropertyValue& V)
			{
				DescriptorReceiver<TTreeNode>(C).SetParentNode(StoredReferenceValue<TTreeNode>(V));
			},
			nullptr, TPropertyRole::PersistentValue, nullptr, nullptr,
			[](TComponent& C)
			{
				(void)DescriptorReceiver<TTreeNode>(C);
			},
			L"Logical parent in the same owning TreeView; empty means a root. Ownership stays with the TreeView.", {},
			TReferenceLoadPhase::References, &TTreeNode::StaticIdentity,
			TCollectionAccess::PrepareTreeNodeWrite<TCollectionAccess::TTreeNodeWriteKind::Parent>)
			.WithCategory(TPropertyCategory::Design);
	}

	void ValidateTreeOwner(const TClassDescriptor& Owner)
	{
		if (!Owner.IsA(TTreeView::StaticIdentity()))
			throw std::invalid_argument("A document tree node requires a TreeView owner.");
	}

	void ValidateTreeComposition(std::span<const TOwnedComponentValues> Children, const TComponentGraphView& Graph)
	{
		for (const auto& Child : Children)
		{
			if (!Child.IsClassAvailable())
			{
				Graph.Defer(Child, "TreeComposition");
				continue;
			}
			if (!Child.RequireClass("TreeComposition").IsA(TTreeNode::StaticIdentity()))
				throw std::invalid_argument("A document TreeView owns only tree nodes.");
		}
	}

	void ValidateTreeNodeGraph(const TComponentGraphNode& N, const TComponentGraphView& G)
	{
		G.CheckRule(
			[&]
			{
				if (G.Root && (!N.Owner || !G.Find(*N.Owner).RequireClass("TreeOwner").IsA(TTreeView::StaticIdentity())))
					throw TComponentGraphError(TComponentGraphErrorKind::Ownership, N.Id, "Owner", "Tree node requires its TreeView owner.");
			});
		if (N.Parent)
			throw TComponentGraphError(TComponentGraphErrorKind::Property, N.Id, "Parent", "Tree nodes have no visual Parent.");
		G.CheckRule(
			[&]
			{
				auto Parent = N.GetReference("ParentNode", "TreeGraph");
				std::size_t Depth = 1;
				while (Parent)
				{
					const auto& P = G.Find(*Parent);
					if (P.Id == N.Id || P.Owner != N.Owner || !P.RequireClass("TreeParent").IsA(TTreeNode::StaticIdentity()))
						throw TComponentGraphError(
							TComponentGraphErrorKind::Reference, N.Id, "ParentNode", "Tree parent must be a distinct node in the same tree.");
					if (++Depth > 64)
						throw TComponentGraphError(TComponentGraphErrorKind::Property, N.Id, "ParentNode", "Tree document depth exceeds64.");
					Parent = P.GetReference("ParentNode", "TreeParent");
				}
			});
		if (!N.Owner)
			return;
		const auto& Tree = G.Find(*N.Owner);
		const auto Images = Tree.GetReference("Images", "TreeGraph");
		if (std::get<bool>(Tree.GetValue("CheckBoxes", "TreeGraph")))
		{
			const auto Styles = static_cast<TTreeCheckStyles>(std::get<std::int64_t>(Tree.GetValue("CheckStyles", "TreeGraph")));
			const auto State = static_cast<TNodeCheckState>(std::get<std::int64_t>(N.GetValue("CheckState", "TreeGraph")));
			try
			{
				(void)TreeStateIndex(State, Styles);
			}
			catch (const std::invalid_argument& E)
			{
				throw TComponentGraphError(TComponentGraphErrorKind::Property, N.Id, "CheckState", E.what());
			}
		}
		if (Images)
		{
			const auto Count = std::get<TImageCollection>(G.Find(*Images).GetValue("Images", "TreeGraph")).GetCount();
			for (const auto Field : { "ImageIndex", "SelectedImageIndex" })
			{
				const auto Index = std::get<std::int64_t>(N.GetValue(Field, "TreeGraph"));
				if (Index >= 0 && static_cast<std::uint64_t>(Index) >= Count)
					throw TComponentGraphError(TComponentGraphErrorKind::Reference, N.Id, Field, "Tree image index exceeds its source count.");
			}
		}
	}

	void ValidateTreeGraph(const TComponentGraphNode& N, const TComponentGraphView& G)
	{
		if (const auto Selected = N.GetReference("SelectedNode", "TreeGraph"); Selected && G.Find(*Selected).Owner != N.Id)
			throw TComponentGraphError(
				TComponentGraphErrorKind::Reference, N.Id, "SelectedNode", "Configured selection requires a node in this tree.");
		G.CheckRule(
			[&]
			{
				if (const auto Images = N.GetReference("Images", "TreeGraph");
					Images && G.Root && MenuGraphForm(N, G) != MenuGraphForm(G.Find(*Images), G))
					throw TComponentGraphError(TComponentGraphErrorKind::Reference, N.Id, "Images", "Tree images require the same document form.");
			});
		for (const auto& Other : G.Nodes)
			if (Other.Parent == N.Id)
				throw TComponentGraphError(TComponentGraphErrorKind::Property, Other.Id, "Parent", "TreeView is a visual leaf.");
	}
}

const Dcl::TClassIdentity& TTreeNode::StaticIdentity()
{
	static const Dcl::TClassIdentity Identity("TTreeNode", &TComponent::StaticIdentity(),
		[]
		{
			auto Traits = TComponent::StaticIdentity().GetTraits();
			Traits.LogicalParentProperty = "ParentNode";
			return Traits;
		}());
	return Identity;
}

const TClassDescriptor& TTreeNode::StaticClass()
{
	static const Dcl::TClassDescriptor Type = []
	{
		constexpr auto P = TPropertyRole::PersistentValue;
		const std::array Properties{ MakeProperty<TTreeNode, bool, &TTreeNode::GetChecked, &TTreeNode::SetChecked>(
										 "Checked", nullptr, P, nullptr, L"Whether this node is checked.")
										 .WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"CheckState", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TTreeNode>(C).CheckState);
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<TTreeNode>(C).SetCheckState(static_cast<TNodeCheckState>(std::get<std::int64_t>(V)));
				},
				nullptr, P, nullptr, nullptr,
				[](TComponent& C)
				{
					(void)Detail::DescriptorReceiver<TTreeNode>(C);
				},
				L"State image beside the node.",
				std::to_array<TPropertyChoice>(
					{ { std::int64_t{ 0 }, L"None" }, { std::int64_t{ 1 }, L"Unchecked" }, { std::int64_t{ 2 }, L"Checked" },
						{ std::int64_t{ 3 }, L"Partial" }, { std::int64_t{ 4 }, L"Dimmed" }, { std::int64_t{ 5 }, L"Exclusion" } }))
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TTreeNode, TColorValue, &TTreeNode::GetTextColor, &TTreeNode::SetTextColor>("TextColor", nullptr, P, nullptr,
				L"Node text color. Parent uses the tree's text color.", {},
				[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					return std::make_unique<TColorWrite>(Detail::DescriptorReceiver<TTreeNode>(C), std::get<TColorValue>(V[0]));
				})
				.WithCategory(TPropertyCategory::Appearance)
				.WithPresentation(Detail::ContentColorPresentation(TSystemColor::WindowText)),
			MakeProperty<TTreeNode, std::wstring, &TTreeNode::GetText, &TTreeNode::SetText>("Text", nullptr, TPropertyRole::PersistentValue,
				Detail::ValidateTreeText, {}, {},
				Detail::TCollectionAccess::PrepareTreeNodeWrite<Detail::TCollectionAccess::TTreeNodeWriteKind::Text>)
				.WithCategory(TPropertyCategory::Appearance),
			MakeProperty<TTreeNode, bool, &TTreeNode::GetConfiguredHasChildren, &TTreeNode::SetHasChildren>("HasChildren", nullptr,
				TPropertyRole::PersistentValue, nullptr, L"Show the expansion button even before children are added.", {},
				Detail::TCollectionAccess::PrepareTreeNodeWrite<Detail::TCollectionAccess::TTreeNodeWriteKind::HasChildren>)
				.WithCompiledRead("GetConfiguredHasChildren")
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TTreeNode, bool, &TTreeNode::GetConfiguredExpanded, &TTreeNode::SetConfiguredExpanded>("Expanded", nullptr,
				TPropertyRole::PersistentValue, nullptr, {}, {},
				Detail::TCollectionAccess::PrepareTreeNodeWrite<Detail::TCollectionAccess::TTreeNodeWriteKind::Expanded>)
				.WithCompiledRead("GetConfiguredExpanded")
				.WithCategory(TPropertyCategory::Behavior),
			Detail::WithLogicalOrderRole(MakeProperty<TTreeNode, std::int64_t, &TTreeNode::GetNodeOrder, &TTreeNode::SetNodeOrder>("NodeOrder",
				nullptr, TPropertyRole::PersistentValue, Detail::ValidateLayoutOrder, {}, {},
				Detail::TCollectionAccess::PrepareTreeNodeWrite<Detail::TCollectionAccess::TTreeNodeWriteKind::Order>)),
			Detail::TreeParentProperty(), Detail::TreeSlotProperty<false>(), Detail::TreeSlotProperty<true>() };
		const std::array Defaults{ TPropertyAssignment{ "Checked", false }, TPropertyAssignment{ "CheckState", std::int64_t{ 1 } },
			TPropertyAssignment{ "TextColor", TColorValue{ TParentColor{} } }, TPropertyAssignment{ "Text", std::wstring(L"") },
			TPropertyAssignment{ "HasChildren", false }, TPropertyAssignment{ "Expanded", false },
			TPropertyAssignment{ "NodeOrder", std::int64_t{ 0 } }, TPropertyAssignment{ "ParentNode", TComponentRef<TComponent>{} },
			TPropertyAssignment{ "ImageIndex", std::int64_t{ -1 } }, TPropertyAssignment{ "SelectedImageIndex", std::int64_t{ -1 } } };
		const std::array Events{ MakeEvent<TTreeNode, &TTreeNode::GetOnExpandedChange>("OnExpandedChange",
			L"After native user navigation changes this node expansion. Read GetExpanded; configured expansion is unchanged. Programmatic setters are quiet.")
				.WithCategory(TPropertyCategory::Behavior) };

		constexpr std::array<std::string_view, 2> Members{ "Checked", "CheckState" };
		const TPropertyGroupDescriptor Checks(
			"NodeCheck", Members,
			[](std::span<const TPropertyValue> V)
			{
				if (std::get<bool>(V[0]) != (std::get<std::int64_t>(V[1]) == static_cast<int>(TNodeCheckState::Checked)))
					throw std::invalid_argument("Checked and CheckState disagree.");
			},
			[](TComponent& C, std::span<const TPropertyValue> V)
			{
				Detail::DescriptorReceiver<TTreeNode>(C).SetCheckState(static_cast<TNodeCheckState>(std::get<std::int64_t>(V[1])));
			},
			[](TComponent& C)
			{
				(void)Detail::DescriptorReceiver<TTreeNode>(C);
			},
			[](std::span<const TPropertyValue>, std::span<TPropertyValue> V, std::span<const std::string_view> Keys)
			{
				if (Keys.size() != 1)
					return;
				if (Keys.front() == "Checked")
					V[1] = std::int64_t{ std::get<bool>(V[0]) ? 2 : 1 };
				else
					V[0] = std::get<std::int64_t>(V[1]) == 2;
			},
			TPropertyGroupLoadPhase::Ordinary,
			[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				return std::make_unique<TCheckWrite>(
					Detail::DescriptorReceiver<TTreeNode>(C), static_cast<TNodeCheckState>(std::get<std::int64_t>(V[1])));
			});
		return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(), Detail::AccessibilityProperties<TTreeNode>(Properties),
			std::vector(Events.begin(), Events.end()), Dcl::TClassConstruction::Concrete, Detail::AccessibilityDefaults(Defaults),
			Detail::AccessibilityGroups<TTreeNode>(std::array{ Checks }), TVisualCapabilities{}, Detail::ValidateTreeOwner, nullptr,
			Detail::ValidateTreeNodeGraph, {}, {}, {}, "ParentNode");
	}();
	return Type;
}

const TClassIdentity& TTreeNode::GetClassIdentity() const
{
	return StaticIdentity();
}

const Dcl::TClassIdentity& TTreeView::StaticIdentity()
{
	static const Dcl::TClassIdentity Identity("TTreeView", &TWinControl::StaticIdentity(),
		[]
		{
			auto Traits = TWinControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Layout = { 63, true, true, true, false };
			Traits.TabStop = true;
			Traits.InputEvents |= Dcl::Detail::InputClick | Dcl::Detail::InputDoubleClick | Dcl::Detail::InputMouseDown | Dcl::Detail::InputMouseUp |
				Dcl::Detail::InputMouseMove | Dcl::Detail::InputMouseEnter | Dcl::Detail::InputMouseLeave | Dcl::Detail::InputEnter |
				Dcl::Detail::InputExit | Dcl::Detail::InputKeyDown | Dcl::Detail::InputKeyPress | Dcl::Detail::InputKeyUp;
			return Traits;
		}());
	return Identity;
}

struct TTreeView::TReadOnlyWrite final : TPreparedPropertyWrite
{
	TComponentRef<TTreeView> Tree;
	bool Before, After;

	TReadOnlyWrite(TTreeView& Target, bool Value)
		: Tree(Target)
		, Before(Target.ReadOnly_)
		, After(Value)
	{
	}

	bool IsCurrent() const override
	{
		return Tree && Tree.Get()->ReadOnly_ == Before;
	}

	void Publish() noexcept override
	{
		Tree.Get()->ReadOnly_ = After;
	}

	void Complete() override
	{
		if (Tree)
			Tree.Get()->ApplyLabelEditStyle();
	}
};

template<bool TTreeView::* Slot>
std::unique_ptr<TPreparedPropertyWrite> TTreeView::PrepareBranchStyle(
	TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
{
	auto& Tree = Detail::DescriptorReceiver<TTreeView>(O);
	return std::make_unique<Detail::TPreparedStoredField<bool,
		+[](TComponent& C)
		{
			Detail::DescriptorReceiver<TTreeView>(C).ApplyBranchStyle();
		}>>(Tree, Tree.*Slot, std::get<bool>(V[0]));
}

const TClassDescriptor& TTreeView::StaticClass()
{
	static const Dcl::TClassDescriptor Type = []
	{
		using C = TTreeView;
		constexpr auto P = TPropertyRole::PersistentValue;
		const std::array Own{
            MakeProperty<C,bool,&C::GetShowButtons,&C::SetShowButtons>("ShowButtons", nullptr, P, nullptr, L"Show expand and collapse buttons.", {},
                PrepareBranchStyle<&C::ShowButtons_>).WithCategory(TPropertyCategory::Appearance),
            MakeProperty<C,bool,&C::GetShowLines,&C::SetShowLines>("ShowLines", nullptr, P, nullptr, L"Draw lines between nodes.", {},
                PrepareBranchStyle<&C::ShowLines_>).WithCategory(TPropertyCategory::Appearance),
            MakeProperty<C,bool,&C::GetShowRoot,&C::SetShowRoot>("ShowRoot", nullptr, P, nullptr, L"Draw branches at the root level.", {},
                PrepareBranchStyle<&C::ShowRoot_>).WithCategory(TPropertyCategory::Appearance),
            MakeProperty<C,bool,&C::GetCheckBoxes,&C::SetCheckBoxes>("CheckBoxes", nullptr, P, nullptr, L"Show node checkboxes.").WithCategory(TPropertyCategory::Behavior),
            TPropertyDescriptor("CheckStyles", TValueKind::Integer,
                [](const TComponent& O) -> TPropertyValue { return static_cast<std::int64_t>(Detail::DescriptorReceiver<C>(O).CheckStyles); },
                [](TComponent& O, const TPropertyValue& V){ Detail::DescriptorReceiver<C>(O).SetCheckStyles(static_cast<TTreeCheckStyles>(std::get<std::int64_t>(V))); },
                nullptr, P, nullptr, nullptr, [](TComponent& O){ (void)Detail::DescriptorReceiver<C>(O); }, L"Additional state images available to the nodes.",
                std::to_array<TPropertyChoice>({{std::int64_t{0},L"None"},{std::int64_t{1},L"Partial"},{std::int64_t{2},L"Dimmed"},{std::int64_t{3},L"Partial, Dimmed"},
                 {std::int64_t{4},L"Exclusion"},{std::int64_t{5},L"Partial, Exclusion"},{std::int64_t{6},L"Dimmed, Exclusion"},
                 {std::int64_t{7},L"Partial, Dimmed, Exclusion"}})).WithCategory(TPropertyCategory::Behavior).WithSetMembers({"Partial", "Dimmed", "Exclusion"}),
            ClientBorderProperty(+[](TComponent& C){ (void)Detail::DescriptorReceiver<TTreeView>(C); }),
            MakeProperty<TTreeView, bool, &TTreeView::GetReadOnly, &TTreeView::SetReadOnly>(
                "ReadOnly", nullptr, TPropertyRole::PersistentValue, nullptr, L"Prevent editing node labels.", {},
                [](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
                    -> std::unique_ptr<TPreparedPropertyWrite> {
                    return std::make_unique<TReadOnlyWrite>(Detail::DescriptorReceiver<TTreeView>(C), std::get<bool>(Values.front()));
                }).WithCategory(TPropertyCategory::Behavior),
            TPropertyDescriptor("Images",TValueKind::ComponentReference,
                [](const TComponent& C)->TPropertyValue{return TComponentRef<TComponent>(Detail::DescriptorReceiver<TTreeView>(C).GetImages());},
                [](TComponent& C,const TPropertyValue& V) {
                    Detail::DescriptorReceiver<TTreeView>(C).SetImages(Detail::StoredReferenceValue<TImageList>(V));
                },&TImageList::StaticIdentity(),TPropertyRole::PersistentValue,nullptr,nullptr,
                [](TComponent& C){(void)Detail::DescriptorReceiver<TTreeView>(C);},L"Explicit image source for both node slots; clearing retains dormant indices.",{},TReferenceLoadPhase::Attachments,nullptr,
                Detail::TCollectionAccess::PrepareTreeImagesWrite).WithCategory(TPropertyCategory::Appearance),
            TPropertyDescriptor("SelectedNode",TValueKind::ComponentReference,
                [](const TComponent& C)->TPropertyValue{return TComponentRef<TComponent>(Detail::DescriptorReceiver<TTreeView>(C).GetConfiguredSelectedNode());},
                [](TComponent& C,const TPropertyValue& V) {
                    Detail::DescriptorReceiver<TTreeView>(C).SetConfiguredSelectedNode(Detail::StoredReferenceValue<TTreeNode>(V));
                },&TTreeNode::StaticIdentity(),TPropertyRole::PersistentValue,nullptr,nullptr,
                [](TComponent& C){(void)Detail::DescriptorReceiver<TTreeView>(C);},L"Configured initial caret; empty means none. User navigation changes current state only.",{},TReferenceLoadPhase::Attachments,nullptr,
                Detail::TCollectionAccess::PrepareTreeSelectionWrite).WithCompiledRead("GetConfiguredSelectedNode").WithCategory(TPropertyCategory::Behavior)};
		const auto Properties = Detail::WithLayoutProperties<63>(Own);
		const auto Defaults = Detail::WithLayoutDefaults<63>(std::array{ TPropertyAssignment{ "TabStop", true },
			TPropertyAssignment{ "BorderStyle", std::int64_t{ 1 } }, TPropertyAssignment{ "ShowButtons", true },
			TPropertyAssignment{ "ShowLines", true }, TPropertyAssignment{ "ShowRoot", true }, TPropertyAssignment{ "CheckBoxes", false },
			TPropertyAssignment{ "CheckStyles", std::int64_t{ 0 } }, TPropertyAssignment{ "ReadOnly", false },
			TPropertyAssignment{ "Images", TComponentRef<TComponent>{} }, TPropertyAssignment{ "SelectedNode", TComponentRef<TComponent>{} } });
		const std::array Events{ MakeEvent<C, &C::GetOnCheckStateChanging>(
									 "OnCheckStateChanging", L"Before a user changes a node's check state. Clear Allow to cancel."),
			MakeEvent<C, &C::GetOnCheckStateChanged>("OnCheckStateChanged", L"After a user changes a node's check state."),
			MakeEvent<TTreeView, &TTreeView::GetOnExpanding>("OnExpanding", L"Load children before expansion or set Allow to false to cancel.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TTreeView, &TTreeView::GetOnEditing>("OnEditing", L"Permit or veto editing a node label.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TTreeView, &TTreeView::GetOnEdited>("OnEdited", L"Inspect or change the edited label before it is stored.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TTreeView, &TTreeView::GetOnSelectionChange>("OnSelectionChange",
				L"After native user navigation changes the current node. Read GetSelectedNode; configured selection is unchanged. Programmatic setters are quiet.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TTreeView, &TTreeView::GetOnActivate>(
				"OnActivate", L"When a node is activated by double-click or Enter. Read GetActivatedNode for the activated component.")
				.WithCategory(TPropertyCategory::Behavior) };
		const std::array<std::string_view, 1> Withheld{ "Caption" };

		auto Colors = MakeContentColorMetadata(ColorDefaults_);
		constexpr std::array<std::string_view, 2> Members{ "CheckBoxes", "CheckStyles" };
		Colors.Groups.emplace_back(
			"TreeChecks", Members,
			+[](std::span<const TPropertyValue> V)
			{
				if (!std::in_range<unsigned>(std::get<std::int64_t>(V[1])) || std::get<std::int64_t>(V[1]) > 7)
					throw std::invalid_argument("Invalid tree check styles.");
			},
			+[](TComponent& O, std::span<const TPropertyValue> V)
			{
				TChecksWrite Write(
					Detail::DescriptorReceiver<C>(O), std::get<bool>(V[0]), static_cast<TTreeCheckStyles>(std::get<std::int64_t>(V[1])));
				Write.Publish();
				Write.Complete();
			},
			+[](TComponent& O)
			{
				(void)Detail::DescriptorReceiver<C>(O);
			},
			nullptr, TPropertyGroupLoadPhase::Ordinary,
			+[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				return std::make_unique<TChecksWrite>(
					Detail::DescriptorReceiver<C>(O), std::get<bool>(V[0]), static_cast<TTreeCheckStyles>(std::get<std::int64_t>(V[1])));
			});
		for (const auto& Property : Properties)
			Colors.Properties.push_back(Property);
		Colors.Defaults.insert(Colors.Defaults.end(), Defaults.begin(), Defaults.end());
		return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), std::move(Colors.Properties),
			Detail::ControlInputEvents<TTreeView,
				Detail::InputClick | Detail::InputDoubleClick | Detail::InputMouseDown | Detail::InputMouseUp | Detail::InputMouseMove |
					Detail::InputMouseEnter | Detail::InputMouseLeave | Detail::InputEnter | Detail::InputExit | Detail::InputKeyDown |
					Detail::InputKeyPress | Detail::InputKeyUp>(Events),
			Dcl::TClassConstruction::Concrete, std::move(Colors.Defaults), std::move(Colors.Groups), TVisualCapabilities{ true, false, false },
			nullptr, Detail::ValidateTreeComposition, Detail::ValidateTreeGraph, Withheld, Detail::OrdinaryLayout);
	}();
	return Type;
}

const TClassIdentity& TTreeView::GetClassIdentity() const
{
	return StaticIdentity();
}

void TCompiledFormWrites::TreeChecks(TTreeView& Control, bool CheckBoxes, std::int64_t CheckStyles)
{
	using namespace Detail;
	TTreeView::TChecksWrite Write(Control, CheckBoxes, static_cast<TTreeCheckStyles>(CheckStyles));
	Write.Publish();
	Write.Complete();
}

void TCompiledFormWrites::NodeCheck(TTreeNode& Control, bool Checked, std::int64_t CheckState)
{
	using namespace Detail;
	(void)Checked;
	Control.SetCheckState(static_cast<TNodeCheckState>(CheckState));
}
