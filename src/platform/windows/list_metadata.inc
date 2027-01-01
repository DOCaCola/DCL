namespace Detail
{
	namespace
	{
		constexpr std::array<std::string_view, 16> ListDataMembers{ "Style", "ShowColumnHeaders", "Columns", "Items", "Groups", "SelectedKey",
			"FocusedKey", "IconSpacingWidth", "IconSpacingHeight", "MultiSelect", "OwnerData", "AllowColumnReorder", "LabelTips", "HideSelection",
			"CheckBoxes", "HeaderTabStop" };

		void ValidateListScalars(std::span<const TPropertyValue> V)
		{
			ValidateListStyle(std::get<std::int64_t>(V[0]));
			if (std::get<bool>(V[10]) &&
				(std::get<TListItemCollection>(V[3]).GetCount() || std::get<TListGroupCollection>(V[4]).GetCount() || std::get<bool>(V[14])))
				throw std::invalid_argument("Owner data requires application-provided rows without groups or checkboxes.");
			const auto Index =
				IndexListData(std::get<TListColumnCollection>(V[2]), std::get<TListItemCollection>(V[3]), std::get<TListGroupCollection>(V[4]), true);
			for (const auto I : { 5, 6 })
			{
				const auto& Key = std::get<std::string>(V[static_cast<std::size_t>(I)]);
				ValidateListKey(Key, true, true);
				if (!Key.empty() && !Index.Items.contains(Key))
					throw std::out_of_range("Configured list navigation key is unavailable.");
				if (!Key.empty() && !std::get<TListItemCollection>(V[3]).Get(Index.Items.at(Key)).Enabled)
					throw std::logic_error("A disabled list item cannot be selected or focused.");
			}
			const auto W = std::get<std::int64_t>(V[7]), H = std::get<std::int64_t>(V[8]);
			if (!((W == -1 && H == -1) || (W >= 4 && W <= 65535 && H >= 4 && H <= 65535)))
				throw std::out_of_range("List spacing requires automatic or a complete explicit pair.");
		}

		void ListPatch(std::span<const TPropertyValue>, std::span<TPropertyValue> Values, std::span<const std::string_view> Supplied)
		{
			if (std::find(Supplied.begin(), Supplied.end(), "Items") == Supplied.end())
				return;
			const auto& Items = std::get<TListItemCollection>(Values[3]);
			std::unordered_map<std::string, std::size_t, TListKeyHash, std::equal_to<>> Keys;
			Keys.reserve(Items.GetCount());
			for (std::size_t I = 0; I < Items.GetCount(); ++I)
				if (Items.Get(I).Enabled)
					Keys.emplace(Items.Get(I).Key, I);
			for (const auto I : { 5, 6 })
			{
				const auto Field = ListDataMembers[static_cast<std::size_t>(I)];
				if (std::find(Supplied.begin(), Supplied.end(), Field) == Supplied.end())
				{
					auto& Key = std::get<std::string>(Values[static_cast<std::size_t>(I)]);
					if (!Key.empty() && !Keys.contains(Key))
						Key.clear();
				}
			}
		}

		void ValidateListGraph(const TComponentGraphNode& N, const TComponentGraphView& G)
		{
			if (!N.RequireClass("ListGraph").FindProperty("Items"))
				return;
			const auto& Items = std::get<TListItemCollection>(N.GetValue("Items", "ListGraph"));
			for (const auto Slot : { "SmallImages", "LargeImages" })
				if (const auto Id = N.GetReference(Slot, "ListGraph"))
				{
					const auto& Source = G.Find(*Id);
					if (!Source.IsClassAvailable())
					{
						G.Defer(Source, "ListImageIndex");
						continue;
					}
					if (!Source.RequireClass("ListGraph").IsA(TImageList::StaticIdentity()))
						throw TComponentGraphError(TComponentGraphErrorKind::Reference, N.Id, Slot, "List images require an Image List.");
					const auto Count = std::get<TImageCollection>(Source.GetValue("Images", "ListGraph")).GetCount();
					for (const auto& Item : Items.GetValues())
						if (Item.ImageIndex && *Item.ImageIndex >= Count)
							throw TComponentGraphError(
								TComponentGraphErrorKind::Reference, N.Id, Slot, "List item index exceeds image source count.");
				}
		}
	}

	std::shared_ptr<TPreparedList> TCollectionAccess::PrepareListData(TListView& C, std::span<const TPropertyValue> V)
	{
		auto P = PrepareList(C);
		P->Style = static_cast<TListViewStyle>(std::get<std::int64_t>(V[0]));
		P->Headers = std::get<bool>(V[1]);
		P->Columns = std::get<TListColumnCollection>(V[2]);
		P->Items = std::get<TListItemCollection>(V[3]);
		P->Groups = std::get<TListGroupCollection>(V[4]);
		const auto& Selected = std::get<std::string>(V[5]);
		const auto& Focused = std::get<std::string>(V[6]);
		if (P->ConfiguredSelected != Selected)
		{
			P->Selected = Selected;
			P->SelectedKeys.clear();
			if (!Selected.empty())
				P->SelectedKeys.push_back(Selected);
			P->SelectionMark = Selected;
			P->Navigation = true;
		}
		if (P->ConfiguredFocused != Focused)
		{
			P->Focused = Focused;
			P->Navigation = true;
		}
		P->ConfiguredSelected = Selected;
		P->ConfiguredFocused = Focused;
		const auto W = std::get<std::int64_t>(V[7]), H = std::get<std::int64_t>(V[8]);
		if (W < 0)
			P->Spacing = {};
		else
			P->Spacing = TLogicalSize{ static_cast<int>(W), static_cast<int>(H) };
		P->MultiSelect = std::get<bool>(V[9]);
		P->OwnerData = std::get<bool>(V[10]);
		P->AllowColumnReorder = std::get<bool>(V[11]);
		P->LabelTips = std::get<bool>(V[12]);
		P->HideSelection = std::get<bool>(V[13]);
		P->CheckBoxes = std::get<bool>(V[14]);
		P->HeaderTabStop = std::get<bool>(V[15]);

		return P;
	}

	namespace
	{
		TCollectionAccess::TListProjection ListDataProjection(const TListView& C, const TPreparedList& P)
		{
			using Kind = TCollectionAccess::TListProjection;
			if (P.OwnerData != C.GetOwnerData() || P.HideSelection != C.GetHideSelection() || P.Style != C.GetStyle() ||
				P.Headers != C.GetShowColumnHeaders() || P.MultiSelect != C.GetMultiSelect() ||
				(C.GetIconSpacing() && !P.Spacing && P.Style == TListViewStyle::Icon))
				return Kind::Recreate;
			if (P.Spacing != C.GetIconSpacing() || P.AllowColumnReorder != C.GetAllowColumnReorder() || P.LabelTips != C.GetLabelTips() ||
				P.CheckBoxes != C.GetCheckBoxes() || P.HeaderTabStop != C.GetHeaderTabStop())
				return Kind::Whole;
			return P.Columns != C.GetColumns() && P.Items == C.GetItems() && P.Groups == C.GetGroups() && !P.Navigation ? Kind::Columns
																														: Kind::Content;
		}
	}

	void TCollectionAccess::ApplyListData(TListView& C, std::span<const TPropertyValue> V)
	{
		auto P = PrepareListData(C, V);
		const auto Projection = ListDataProjection(C, *P);
		if (static_cast<const TListReportOptions&>(*P) == *C.List_ && P->Style == C.Style_ && P->Headers == C.ShowColumnHeaders_ &&
			P->MultiSelect == C.MultiSelect_ && P->Spacing == C.IconSpacing_ && P->Columns == C.List_->Content->Columns &&
			P->Items == C.List_->Content->Items && P->Groups == C.List_->Content->Groups && P->ConfiguredSelected == C.List_->ConfiguredSelected &&
			P->ConfiguredFocused == C.List_->ConfiguredFocused)
			return;
		FinishList(C, *P);
		PublishList(C, *P);
		ProjectListNoThrow(C, Detail::TNativePublicationPurpose::SourceChange, Projection, P->Rebuild);
	}

	struct TCollectionAccess::TListWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TListView> Target;
		std::shared_ptr<TPreparedList> Value;
		TListProjection Projection;

		TListWrite(TListView& C, std::shared_ptr<TPreparedList> P, TListProjection Kind)
			: Target(C)
			, Value(std::move(P))
			, Projection(Kind)
		{
		}

		bool IsCurrent() const override
		{
			return Target && CurrentListPreparation(*Target.Get(), *Value);
		}

		void Publish() noexcept override
		{
			PublishList(*Target.Get(), *Value);
		}

		void Complete() override
		{
			ProjectListNoThrow(*Target.Get(), Detail::TNativePublicationPurpose::SourceChange, Projection, Value->Rebuild);
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TCollectionAccess::PrepareListWrite(
		TComponent& Target, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
	{
		auto& C = DescriptorReceiver<TListView>(Target);
		auto P = PrepareListData(C, Values);
		FinishList(C, *P);
		const auto Kind = ListDataProjection(C, *P);
		return std::make_unique<TListWrite>(C, std::move(P), Kind);
	}

	std::unique_ptr<TPreparedPropertyWrite> TCollectionAccess::PrepareListImageWrite(
		TComponent& Target, std::span<const TPropertyValue> Values, unsigned Slot)
	{
		auto& C = DescriptorReceiver<TListView>(Target);
		const auto Ref = std::get<TComponentRef<TComponent>>(Values[0]);
		auto* Images = Ref.Get();
		if (!Images && Ref.GetIdentity())
			throw std::invalid_argument("List image reference expired.");
		auto P = PrepareList(C);
		P->Images[Slot] = Images ? TComponentRef<TImageList>(DescriptorReceiver<TImageList>(*Images)) : TComponentRef<TImageList>{};
		FinishList(C, *P);
		return std::make_unique<TListWrite>(C, std::move(P), TListProjection::Images);
	}

	std::unique_ptr<TPreparedPropertyWrite> TCollectionAccess::PrepareListSmallImages(
		TComponent& Target, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
	{
		return PrepareListImageWrite(Target, Values, 0);
	}

	std::unique_ptr<TPreparedPropertyWrite> TCollectionAccess::PrepareListLargeImages(
		TComponent& Target, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
	{
		return PrepareListImageWrite(Target, Values, 1);
	}
}

const Dcl::TClassIdentity& TListView::StaticIdentity()
{
	static const Dcl::TClassIdentity Identity("TListView", &TWinControl::StaticIdentity(),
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

const TClassDescriptor& TListView::StaticClass()
{
	static const Dcl::TClassDescriptor Type = []
	{
		constexpr auto Persistent = TPropertyRole::PersistentValue;
		const std::array DropModes{ TPropertyChoice{ std::int64_t{ 0 }, L"Insert" }, TPropertyChoice{ std::int64_t{ 1 }, L"Whole" },
			TPropertyChoice{ std::int64_t{ 2 }, L"None" } };
		const std::array DragModes{ TPropertyChoice{ std::int64_t{ 0 }, L"Manual" }, TPropertyChoice{ std::int64_t{ 1 }, L"Automatic" } };
		const std::array StyleChoices{ TPropertyChoice{ std::int64_t{ 0 }, L"Report" }, TPropertyChoice{ std::int64_t{ 1 }, L"Icon" },
			TPropertyChoice{ std::int64_t{ 2 }, L"Small icon" }, TPropertyChoice{ std::int64_t{ 3 }, L"List" } };
		const auto Receiver = +[](TComponent& C)
		{
			(void)Detail::DescriptorReceiver<TListView>(C);
		};
		const auto ReadOnly = MakeProperty<TListView, bool, &TListView::GetReadOnly, &TListView::SetReadOnly>("ReadOnly", nullptr, Persistent,
			nullptr, L"Prevent editing primary item labels.", {},
			[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				auto& List = Detail::DescriptorReceiver<TListView>(O);
				return std::make_unique<Detail::TPreparedStoredField<bool, &TListView::ProjectReadOnly>>(
					List, List.List_->ReadOnly, std::get<bool>(V.front()));
			}).WithCategory(TPropertyCategory::Behavior);
		const auto GridLines = MakeProperty<TListView, bool, &TListView::GetGridLines, &TListView::SetGridLines>("GridLines", nullptr, Persistent,
			nullptr, L"Draw grid lines in report view.", {},
			[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				auto& List = Detail::DescriptorReceiver<TListView>(O);
				return std::make_unique<Detail::TPreparedStoredField<bool, &TListView::ProjectGridLines>>(
					List, List.GridLines_, std::get<bool>(V.front()));
			}).WithCategory(TPropertyCategory::Appearance);
		const std::array Own{ ClientBorderProperty(+[](TComponent& C)
								  {
									  (void)Detail::DescriptorReceiver<TListView>(C);
								  }),
			MakeProperty<TListView, bool, &TListView::GetOwnerData, &TListView::SetOwnerData>("OwnerData", nullptr, Persistent)
				.WithCategory(TPropertyCategory::Data),
			MakeProperty<TListView, bool, &TListView::GetHeaderTabStop, &TListView::SetHeaderTabStop>(
				"HeaderTabStop", nullptr, Persistent, nullptr, L"Include visible report column headers in Tab navigation.")
				.WithCategory(TPropertyCategory::Focus),
			MakeProperty<TListView, bool, &TListView::GetAllowColumnReorder, &TListView::SetAllowColumnReorder>(
				"AllowColumnReorder", nullptr, Persistent)
				.WithCategory(TPropertyCategory::Behavior),
			ReadOnly, GridLines,
			MakeProperty<TListView, bool, &TListView::GetLabelTips, &TListView::SetLabelTips>("LabelTips", nullptr, Persistent)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TListView, bool, &TListView::GetHideSelection, &TListView::SetHideSelection>("HideSelection", nullptr, Persistent)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TListView, bool, &TListView::GetCheckBoxes, &TListView::SetCheckBoxes>("CheckBoxes", nullptr, Persistent)
				.WithCategory(TPropertyCategory::Behavior),

			TPropertyDescriptor(
				"Style", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TListView>(C).GetStyle());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<TListView>(C).SetStyle(static_cast<TListViewStyle>(std::get<std::int64_t>(V)));
				},
				nullptr, Persistent,
				[](const TPropertyValue& V)
				{
					Detail::ValidateListStyle(std::get<std::int64_t>(V));
				},
				nullptr, Receiver, L"All views retain columns, groups and subitems. Only Report displays subitems.", StyleChoices)
				.WithCategory(TPropertyCategory::Appearance),
			MakeProperty<TListView, bool, &TListView::GetShowColumnHeaders, &TListView::SetShowColumnHeaders>(
				"ShowColumnHeaders", nullptr, Persistent)
				.WithCategory(TPropertyCategory::Appearance),
			TPropertyDescriptor(
				"ItemDragMode", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TListView>(C).GetItemDragMode());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<TListView>(C).SetItemDragMode(static_cast<TListItemDragMode>(std::get<std::int64_t>(V)));
				},
				nullptr, Persistent,
				[](const TPropertyValue& V)
				{
					Detail::ValidateListDragMode(std::get<std::int64_t>(V));
				},
				nullptr, Receiver, L"Start a drag with the selected stored report rows.", DragModes, TReferenceLoadPhase::References, nullptr,
				[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					auto& C = Detail::DescriptorReceiver<TListView>(O);
					return std::make_unique<Detail::TPreparedStoredField<TListItemDragMode>>(
						C, C.List_->ItemDragMode, static_cast<TListItemDragMode>(std::get<std::int64_t>(V.front())));
				})
				.WithCategory(TPropertyCategory::DragDrop),
			TPropertyDescriptor(
				"DropMode", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TListView>(C).GetDropMode());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<TListView>(C).SetDropMode(static_cast<TDropMode>(std::get<std::int64_t>(V)));
				},
				nullptr, Persistent,
				[](const TPropertyValue& V)
				{
					Detail::ValidateDropMode(std::get<std::int64_t>(V));
				},
				nullptr, Receiver, L"Propose an insertion boundary, the whole list or no position.", DropModes, TReferenceLoadPhase::References,
				nullptr,
				[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					auto& C = Detail::DescriptorReceiver<TListView>(O);
					return std::make_unique<Detail::TPreparedStoredField<TDropMode>>(
						C, C.List_->DropMode, static_cast<TDropMode>(std::get<std::int64_t>(V.front())));
				})
				.WithCategory(TPropertyCategory::DragDrop),
			MakeProperty<TListView, bool, &TListView::GetMultiSelect, &TListView::SetMultiSelect>("MultiSelect", nullptr, Persistent, nullptr,
				L"Allow native selection of multiple rows. Configured startup selection remains SelectedKey.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TListView, TListColumnCollection, &TListView::GetColumns, &TListView::SetColumns>("Columns", nullptr, Persistent)
				.WithCategory(TPropertyCategory::Data)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::ListColumns)),
			MakeProperty<TListView, TListItemCollection, &TListView::GetItems, &TListView::SetItems>("Items", nullptr, Persistent)
				.WithCategory(TPropertyCategory::Data)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::ListItems)),
			MakeProperty<TListView, TListGroupCollection, &TListView::GetGroups, &TListView::SetGroups>("Groups", nullptr, Persistent)
				.WithCategory(TPropertyCategory::Data)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::ListGroups)),
			MakeProperty<TListView, std::string, &TListView::GetConfiguredSelectedKey, &TListView::SetConfiguredSelectedKey>(
				"SelectedKey", nullptr, Persistent)
				.WithCompiledRead("GetConfiguredSelectedKey")
				.WithCategory(TPropertyCategory::Behavior)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::ListSelectedKey)),
			MakeProperty<TListView, std::string, &TListView::GetConfiguredFocusedKey, &TListView::SetConfiguredFocusedKey>(
				"FocusedKey", nullptr, Persistent)
				.WithCompiledRead("GetConfiguredFocusedKey")
				.WithCategory(TPropertyCategory::Behavior)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::ListFocusedKey)),
			TPropertyDescriptor(
				"IconSpacingWidth", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					const auto S = Detail::DescriptorReceiver<TListView>(C).GetIconSpacing();
					return std::int64_t{ S ? S->Width : -1 };
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					auto& L = Detail::DescriptorReceiver<TListView>(C);
					const auto S = L.GetIconSpacing();
					const auto W = std::get<std::int64_t>(V);
					if (W < 0)
						L.SetIconSpacing({});
					else if (S)
						L.SetIconSpacing(TLogicalSize{ static_cast<int>(W), S->Height });
					else
						throw std::invalid_argument("Apply both list spacing dimensions.");
				},
				nullptr, Persistent, nullptr, nullptr, Receiver)
				.WithCompiledRead("Dcl::TCompiledFormReads::IconSpacingWidth")
				.WithCategory(TPropertyCategory::Layout)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::ListSpacing)),
			TPropertyDescriptor(
				"IconSpacingHeight", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					const auto S = Detail::DescriptorReceiver<TListView>(C).GetIconSpacing();
					return std::int64_t{ S ? S->Height : -1 };
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					auto& L = Detail::DescriptorReceiver<TListView>(C);
					const auto S = L.GetIconSpacing();
					const auto H = std::get<std::int64_t>(V);
					if (H < 0)
						L.SetIconSpacing({});
					else if (S)
						L.SetIconSpacing(TLogicalSize{ S->Width, static_cast<int>(H) });
					else
						throw std::invalid_argument("Apply both list spacing dimensions.");
				},
				nullptr, Persistent, nullptr, nullptr, Receiver)
				.WithCompiledRead("Dcl::TCompiledFormReads::IconSpacingHeight")
				.WithCategory(TPropertyCategory::Layout)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::ListSpacingHeight)),
			TPropertyDescriptor(
				"SmallImages", TValueKind::ComponentReference,
				[](const TComponent& C) -> TPropertyValue
				{
					return TComponentRef<TComponent>(Detail::DescriptorReceiver<TListView>(C).GetSmallImages());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<TListView>(C).SetSmallImages(Detail::StoredReferenceValue<TImageList>(V));
				},
				&TImageList::StaticIdentity(), Persistent, nullptr, nullptr, Receiver, L"Small image binding.", {}, TReferenceLoadPhase::Attachments,
				nullptr, Detail::TCollectionAccess::PrepareListSmallImages)
				.WithCategory(TPropertyCategory::Appearance),
			TPropertyDescriptor(
				"LargeImages", TValueKind::ComponentReference,
				[](const TComponent& C) -> TPropertyValue
				{
					return TComponentRef<TComponent>(Detail::DescriptorReceiver<TListView>(C).GetLargeImages());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<TListView>(C).SetLargeImages(Detail::StoredReferenceValue<TImageList>(V));
				},
				&TImageList::StaticIdentity(), Persistent, nullptr, nullptr, Receiver, L"Large image binding.", {}, TReferenceLoadPhase::Attachments,
				nullptr, Detail::TCollectionAccess::PrepareListLargeImages)
				.WithCategory(TPropertyCategory::Appearance) };
		const auto Properties = Detail::WithLayoutProperties<63>(Own);
		const auto Defaults = Detail::WithLayoutDefaults<63>(std::array{ TPropertyAssignment{ "TabStop", true },
			TPropertyAssignment{ "BorderStyle", std::int64_t{ 1 } }, TPropertyAssignment{ "OwnerData", false },
			TPropertyAssignment{ "ItemDragMode", std::int64_t{ 0 } }, TPropertyAssignment{ "DropMode", std::int64_t{ 0 } },
			TPropertyAssignment{ "AllowColumnReorder", false }, TPropertyAssignment{ "HeaderTabStop", false },
			TPropertyAssignment{ "ReadOnly", true }, TPropertyAssignment{ "GridLines", false }, TPropertyAssignment{ "LabelTips", false },
			TPropertyAssignment{ "HideSelection", false }, TPropertyAssignment{ "CheckBoxes", false },

			TPropertyAssignment{ "Style", std::int64_t{ static_cast<int>(Detail::TListDataDefaults::Style) } },
			TPropertyAssignment{ "ShowColumnHeaders", Detail::TListDataDefaults::ShowColumnHeaders },
			TPropertyAssignment{ "MultiSelect", Detail::TListDataDefaults::MultiSelect },
			TPropertyAssignment{ "Columns", Detail::TListDataDefaults::Columns() },
			TPropertyAssignment{ "Items", Detail::TListDataDefaults::Items() }, TPropertyAssignment{ "Groups", Detail::TListDataDefaults::Groups() },
			TPropertyAssignment{ "SelectedKey", std::string(Detail::TListDataDefaults::EmptyKey) },
			TPropertyAssignment{ "FocusedKey", std::string(Detail::TListDataDefaults::EmptyKey) },
			TPropertyAssignment{ "IconSpacingWidth",
				std::int64_t{ Detail::TListDataDefaults::IconSpacing ? Detail::TListDataDefaults::IconSpacing->Width
																	 : Detail::TListDataDefaults::AutomaticSpacing } },
			TPropertyAssignment{ "IconSpacingHeight",
				std::int64_t{ Detail::TListDataDefaults::IconSpacing ? Detail::TListDataDefaults::IconSpacing->Height
																	 : Detail::TListDataDefaults::AutomaticSpacing } },
			TPropertyAssignment{ "SmallImages", TComponentRef<TComponent>{} }, TPropertyAssignment{ "LargeImages", TComponentRef<TComponent>{} } });
		const std::array Groups{ TPropertyGroupDescriptor(
			"ListData", Detail::ListDataMembers, Detail::ValidateListScalars,
			[](TComponent& C, std::span<const TPropertyValue> V)
			{
				Detail::TCollectionAccess::ApplyListData(Detail::DescriptorReceiver<TListView>(C), V);
			},
			Receiver, Detail::ListPatch, TPropertyGroupLoadPhase::Ordinary, Detail::TCollectionAccess::PrepareListWrite) };
		const std::array Events{ MakeEvent<TListView, &TListView::GetOnData>(
									 "OnData", L"Supply text and the primary image for a requested virtual cell."),
			MakeEvent<TListView, &TListView::GetOnDataFind>("OnDataFind", L"Find a virtual row by its text and return its index."),
			MakeEvent<TListView, &TListView::GetOnDataHint>("OnDataHint", L"Prepare virtual rows in the requested inclusive range."),
			MakeEvent<TListView, &TListView::GetOnRowSelectionChange>("OnRowSelectionChange", L"A range of rows was selected or deselected."),
			MakeEvent<TListView, &TListView::GetOnColumnClick>("OnColumnClick", L"A column heading was clicked."),
			MakeEvent<TListView, &TListView::GetOnColumnRightClick>(
				"OnColumnRightClick", L"A column context menu was requested. The position is in screen pixels."),
			MakeEvent<TListView, &TListView::GetOnColumnReordering>(
				"OnColumnReordering", L"Before a header drag changes the display order. Set Cancel to keep the current order."),
			MakeEvent<TListView, &TListView::GetOnColumnDragged>("OnColumnDragged", L"A column was moved to a new display position."),
			MakeEvent<TListView, &TListView::GetOnColumnWidthChanged>(
				"OnColumnWidthChanged", L"A column finished resizing. The width is in logical units at 96 DPI."),
			MakeEvent<TListView, &TListView::GetOnEditing>("OnEditing", L"Set Allow to false to prevent editing this label."),
			MakeEvent<TListView, &TListView::GetOnEdited>(
				"OnEdited", L"Accept or reject the proposed label. For owner data, write accepted text to the provider at Row."),
			MakeEvent<TListView, &TListView::GetOnItemChecked>("OnItemChecked", L"A stored row was checked or unchecked."),
			MakeEvent<TListView, &TListView::GetOnSelectionChange>("OnSelectionChange",
				L"After a native user gesture changes the current selection. Read current selection and focus; configured startup keys are unchanged. Programmatic setters are quiet.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TListView, &TListView::GetOnActivate>("OnActivate",
				L"When a current row is activated by double-click or Enter. Read GetActivatedRow for the row index or GetActivatedKey for its stored key.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TListView, &TListView::GetOnBackgroundClick>(
				"OnBackgroundClick", L"When the native list background is clicked. Selection sampling completes before this callback.")
				.WithCategory(TPropertyCategory::Action),
			MakeEvent<TListView, &TListView::GetOnItemDrag>(
				"OnItemDrag", L"When the user starts dragging a row past the drag threshold. Read GetDraggedKey for the row key.")
				.WithCategory(TPropertyCategory::DragDrop) };
		const std::array<std::string_view, 1> Withheld{ "Caption" };

		auto Colors = MakeContentColorMetadata(ColorDefaults_);
		for (const auto& Property : Properties)
			Colors.Properties.push_back(Property);
		Colors.Defaults.insert(Colors.Defaults.end(), Defaults.begin(), Defaults.end());
		for (const auto& Group : Groups)
			Colors.Groups.push_back(Group);
		return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), std::move(Colors.Properties),
			Detail::ControlInputEvents<TListView,
				Detail::InputClick | Detail::InputDoubleClick | Detail::InputMouseDown | Detail::InputMouseUp | Detail::InputMouseMove |
					Detail::InputMouseEnter | Detail::InputMouseLeave | Detail::InputEnter | Detail::InputExit | Detail::InputKeyDown |
					Detail::InputKeyPress | Detail::InputKeyUp>(Events),
			Dcl::TClassConstruction::Concrete, std::move(Colors.Defaults), std::move(Colors.Groups), TVisualCapabilities{ true, false, false },
			nullptr, nullptr, Detail::ValidateListGraph, Withheld, Detail::OrdinaryLayout);
	}();
	return Type;
}

void TCompiledFormWrites::ListData(TListView& Control, std::int64_t Style, bool ShowColumnHeaders, const TListColumnCollection& Columns,
	const TListItemCollection& Items, const TListGroupCollection& Groups, const std::string& SelectedKey, const std::string& FocusedKey,
	std::int64_t IconSpacingWidth, std::int64_t IconSpacingHeight, bool MultiSelect, bool OwnerData, bool AllowColumnReorder, bool LabelTips,
	bool HideSelection, bool CheckBoxes, bool HeaderTabStop)
{
	using namespace Detail;
	const std::array<TPropertyValue, 16> Values{ Style, ShowColumnHeaders, Columns, Items, Groups, SelectedKey, FocusedKey, IconSpacingWidth,
		IconSpacingHeight, MultiSelect, OwnerData, AllowColumnReorder, LabelTips, HideSelection, CheckBoxes, HeaderTabStop };
	TCollectionAccess::ApplyListData(Control, Values);
}

int TCompiledFormReads::IconSpacingWidth(const TListView& C)
{
	const auto Size = C.GetIconSpacing();
	return Size ? Size->Width : -1;
}

int TCompiledFormReads::IconSpacingHeight(const TListView& C)
{
	const auto Size = C.GetIconSpacing();
	return Size ? Size->Height : -1;
}
