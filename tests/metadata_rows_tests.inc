class TRowSource final : public TMetadataPresentationSource
{
public:
	const TClassDescriptor* Type;
	std::vector<std::pair<std::string, TMetadataValue>> Values;
	const TRowSource* Owner = nullptr;
	std::vector<std::pair<std::string, const TRowSource*>> References;
	bool FailRead = false;

	explicit TRowSource(const TClassDescriptor& T)
		: Type(&T)
	{
	}

	const TClassDescriptor& GetType() const override
	{
		return *Type;
	}

	TMetadataValue Read(std::string_view Name) const override
	{
		if (FailRead)
			throw TTaggedMetadataFailure(this);
		for (const auto& V : Values)
			if (V.first == Name)
				return V.second;
		const auto* P = Type->FindProperty(Name);
		if (!P)
			throw std::invalid_argument("Undeclared presentation input.");
		if (P->GetKind() == TValueKind::ComponentReference)
			return TMetadataReferenceValue{ L"(none)", L"", { { L"(none)", L"" } } };
		if (const auto* V = Type->FindDefault(Name))
			return MetadataValue(*V);
		if (Name == "Name")
			return std::string("Test");
		throw std::logic_error("Missing presentation test value.");
	}

	std::unique_ptr<TMetadataPresentationSource> Follow(const TMetadataContextStep& Step) const override
	{
		if (Step.Kind == TMetadataContextStepKind::Owner)
			return Owner ? std::make_unique<TRowSource>(*Owner) : nullptr;
		for (const auto& R : References)
			if (R.first == Step.Property)
				return std::make_unique<TRowSource>(*R.second);
		return {};
	}
};

class TCustomImagePresentation final : public TMetadataPropertyProvider
{
public:
	bool FailPrepare = false, FailConvert = false, ClaimRemap = false;

	TMetadataEditorContext DoPrepare(const TMetadataPresentationSource& S, const TPropertyDescriptor& P) const override
	{
		if (FailPrepare)
			throw TTaggedMetadataFailure(this);
		TMetadataEditorContext C;
		C.Editor = TPropertyEditorKind::Dialog;
		C.RemapImageSource = ClaimRemap;
		TImageListDialogOptions O;
		O.SourceSize = { static_cast<int>(std::get<std::int64_t>(S.Read("CellWidth"))), 9 };
		O.DisplaySize = { O.SourceSize.Width, O.SourceSize.Height };
		O.Depth = TImageColorDepth::Color16;
		O.Images = std::get<TImageCollection>(S.Read(P.GetName()));
		C.ImageOptions = O;
		TImageListEditValue V(O.SourceSize, O.DisplaySize, O.Depth, O.Images);
		C.DialogValue = V;
		return C;
	}

	TMetadataPatchResult DoConvert(const TPropertyDescriptor& P, const TPropertyDialogValue& V) const override
	{
		if (FailConvert)
			throw TTaggedMetadataFailure(this);
		if (const auto* Images = std::get_if<TImageListEditValue>(&V))
			return { { { std::string(P.GetName()), Images->Images } }, {} };
		return { {}, L"Expected a custom picture collection." };
	}
};

void MetadataRowPlanning()
{
	constexpr auto Persistent = TPropertyRole::PersistentValue;
	const auto Getter = +[](const TComponent&) -> TPropertyValue
	{
		return std::int64_t{ 0 };
	};
	const auto Setter = +[](TComponent&, const TPropertyValue&) {};
	const auto Receiver = +[](TComponent&) {};
	std::vector<TPropertyDescriptor> Properties;
	std::vector<TPropertyAssignment> Defaults;
	const auto Add = [&](std::string_view Name, TValueKind Kind, TPropertyValue V,
						 std::span<const TPropertyChoice> Choices = std::span<const TPropertyChoice>{},
						 std::shared_ptr<const TPropertyPresentation> Provider = {})
	{
		Properties.emplace_back(Name, Kind, Getter, Setter, nullptr, Persistent, nullptr, nullptr, Receiver, L"Declared description", Choices,
			TReferenceLoadPhase::References, nullptr, nullptr, std::move(Provider));
		Defaults.push_back({ Name, std::move(V) });
	};
	Add("Utf8", TValueKind::String, std::string("owned text"));
	Add("Utf16", TValueKind::Utf16String, std::wstring(L"Unicode Ω"));
	Add("Integer", TValueKind::Integer, std::int64_t{ 7 });
	Add("Flag", TValueKind::Boolean, true);
	Add("Reference", TValueKind::ComponentReference, TComponentRef<TComponent>{});
	Add("Strings", TValueKind::Utf16StringList, TStringList{}, {}, StockPropertyPresentation(TStockPropertyPresentation::StringList));
	Add("UndeclaredStrings", TValueKind::Utf16StringList, TStringList{});
	Add("Pictures", TValueKind::ImageCollection, TImageCollection{});
	Add("MissingProfile", TValueKind::ImageCollection, TImageCollection{}, {},
		StockPropertyPresentation(TStockPropertyPresentation::ImageCollection));
	Add("Panels", TValueKind::StatusBarPanelCollection, TStatusBarPanelCollection{}, {},
		StockPropertyPresentation(TStockPropertyPresentation::StatusBarPanels));
	Add("UndeclaredPanels", TValueKind::StatusBarPanelCollection, TStatusBarPanelCollection{});
	Add("Columns", TValueKind::ListColumnCollection, TListColumnCollection{});
	Add("Items", TValueKind::ListItemCollection, TListItemCollection{});
	Add("Groups", TValueKind::ListGroupCollection, TListGroupCollection{});
	Add("Filters", TValueKind::FileDialogFilterCollection, TFileDialogFilterCollection{});
	const std::array Choices{ TPropertyChoice{ std::int64_t{ 1 }, L"One" }, TPropertyChoice{ std::int64_t{ 2 }, L"Two" } };
	Add("Choice", TValueKind::Integer, std::int64_t{ 2 }, Choices);
	Add("CellWidth", TValueKind::Integer, std::int64_t{ 23 });
	auto CustomProvider = std::make_shared<TCustomImagePresentation>();
	Add("CustomPictures", TValueKind::ImageCollection, TImageCollection{}, {}, CustomProvider);
	Properties.emplace_back("Runtime", TValueKind::Boolean, Getter, Setter);
	Properties.emplace_back("Structural", TValueKind::Integer, Getter, Setter, nullptr, TPropertyRole::Structural);
	const std::array<std::string_view, 2> Members{ "Integer", "Flag" };
	const std::array Groups{ TPropertyGroupDescriptor(
		"Numbers", Members, [](std::span<const TPropertyValue>) {}, [](TComponent&, std::span<const TPropertyValue>) {}, Receiver) };
	const Dcl::TClassIdentity Type_Identity("TRowPlanTest", &TComponent::StaticIdentity());
	const TClassDescriptor Type(Type_Identity, &TComponent::StaticClass(), Properties, {}, Dcl::TClassConstruction::Abstract, Defaults,
		std::vector(Groups.begin(), Groups.end()));
	TRowSource Source(Type);
	Source.Values.emplace_back("Runtime", true);
	Source.Values.emplace_back("Structural", std::int64_t{ 0 });
	Source.Values.emplace_back("Reference",
		TMetadataReferenceValue{
			L"Same name", L"document:2", { { L"(none)", L"" }, { L"Same name", L"document:1" }, { L"Same name", L"document:2" } } });
	auto Snapshot = CaptureMetadataRows(Source);
	const std::array Snapshots{ Snapshot };
	const TMetadataRows Runtime(Snapshots);
	CHECK(Runtime.Find("property:Runtime")->GetRow().ReadOnly && Runtime.Find("property:Structural")->GetRow().ReadOnly);
	CHECK(Runtime.Find("property:Name")->GetRow().ReadOnly && Runtime.Find("property:Integer")->GetRow().ReadOnly);
	CHECK(Runtime.Find("group:Numbers")->GetRow().Editor == TPropertyEditorKind::Parent);
	CHECK(Runtime.Find("property:Integer")->GetRow().Parent == "group:Numbers" && Runtime.Find("property:Flag")->GetRow().Parent == "group:Numbers");
	const TMetadataRows Rows(Snapshots, { TMetadataRowPolicy::Document, false });
	CHECK(!Rows.Find("property:Runtime") && !Rows.Find("property:Structural") && !Rows.Find("property:Name")->GetRow().ReadOnly);
	CHECK(Rows.Find("property:Utf16")->GetRow().Value == L"Unicode Ω");
	CHECK(Rows.Find("property:Strings")->GetRow().Editor == TPropertyEditorKind::Dialog);
	CHECK(Rows.Find("property:Panels")->GetRow().Editor == TPropertyEditorKind::Dialog);
	for (const auto Key : { "Pictures", "Columns", "Items", "Groups", "Filters", "UndeclaredStrings", "UndeclaredPanels" })
	{
		const auto* R = Rows.Find("property:" + std::string(Key));
		CHECK(R && R->GetRow().ReadOnly && R->GetRow().Description.find(L"no declared editor context") != std::wstring::npos);
	}
	CHECK(Rows.Find("property:MissingProfile")->GetRow().ReadOnly);
	CHECK(Rows.Find("property:MissingProfile")->GetRow().Description.find(L"Width") != std::wstring::npos);
	CHECK(!Rows.Find("property:Integer")->GetRow().ReadOnly &&
		Rows.ConvertDialog("property:MissingProfile", TImageListEditValue({ 23, 9 }, { 23, 9 }, TImageColorDepth::Color16)).Values.empty());
	const auto* Custom = Rows.Find("property:CustomPictures");
	CHECK(Custom && !Custom->GetRow().ReadOnly && Custom->GetContext().ImageOptions->SourceSize == (TPixelSize{ 23, 9 }));
	CHECK(Custom->GetContext().ImageOptions->Depth == TImageColorDepth::Color16 && Custom->GetRow().Editor == TPropertyEditorKind::Dialog);
	auto ReadOnlyProfile = std::get<TImageListEditValue>(Custom->GetRow().DialogValue);
	ReadOnlyProfile.DisplaySize = { 46, 18 };
	const auto RefusedProfile = Rows.ConvertDialog("property:CustomPictures", ReadOnlyProfile);
	CHECK(RefusedProfile.Values.empty() && !RefusedProfile.ImageRemap && RefusedProfile.Error.find(L"read-only") != std::wstring::npos);
	CHECK(Rows.ConvertDialog("property:CustomPictures", TImageListEditValue({ 23, 9 }, { 23, 9 }, TImageColorDepth::Color16)).Values.front().Name ==
		"CustomPictures");
	CHECK(Rows.ConvertDialog("property:CustomPictures", TStringList{}).Values.empty());
	CustomProvider->ClaimRemap = true;
	auto InvalidSnapshot = CaptureMetadataRows(Source);
	const TMetadataRows InvalidOperation(std::span(&InvalidSnapshot, 1), { TMetadataRowPolicy::Document, false });
	CHECK(Throws<std::logic_error>(
		[&]
		{
			InvalidOperation.ConvertDialog("property:CustomPictures", TImageListEditValue({ 23, 9 }, { 23, 9 }, TImageColorDepth::Color16));
		}));
	CustomProvider->ClaimRemap = false;
	CustomProvider->FailPrepare = true;
	CHECK(Throws<TTaggedMetadataFailure>(
		[&]
		{
			CaptureMetadataRows(Source);
		}));
	CustomProvider->FailPrepare = false;
	CustomProvider->FailConvert = true;
	CHECK(Throws<TTaggedMetadataFailure>(
		[&]
		{
			Rows.ConvertDialog("property:CustomPictures", TImageListEditValue({ 23, 9 }, { 23, 9 }, TImageColorDepth::Color16));
		}));
	CustomProvider->FailConvert = false;
	{
		Detail::TApplicationFailureScope Barrier(true), Origin;
		CustomProvider->FailConvert = true;
		CHECK(Throws<TTaggedMetadataFailure>(
			[&]
			{
				Rows.ConvertDialog("property:CustomPictures", TImageListEditValue({ 23, 9 }, { 23, 9 }, TImageColorDepth::Color16));
			}));
		CustomProvider->FailConvert = false;
		const auto Error = Detail::TApplicationFailureScope::CurrentError();
		CHECK(Error);
		try
		{
			std::rethrow_exception(Error);
		}
		catch (const TTaggedMetadataFailure& E)
		{
			CHECK(E.Token == CustomProvider.get());
		}
	}
	CHECK(std::get<std::int64_t>(*Rows.Convert("property:Integer", L"-9223372036854775808", Rows.Find("property:Integer")->GetRow().Choices).Value) ==
		INT64_MIN);
	CHECK(std::get<std::int64_t>(*Rows.Convert("property:Integer", L"9223372036854775807", Rows.Find("property:Integer")->GetRow().Choices).Value) ==
		INT64_MAX);
	for (const auto Text : { L"", L"9223372036854775808", L"-9223372036854775809", L"1x", L" 1", L"1 ", L"+1" })
		CHECK(!Rows.Convert("property:Integer", Text, Rows.Find("property:Integer")->GetRow().Choices).Value);
	const std::wstring Invalid(1, wchar_t{ 0xd800 });
	CHECK(!Rows.Convert("property:Utf16", Invalid, Rows.Find("property:Utf16")->GetRow().Choices).Value &&
		!Rows.Convert("property:Integer", Invalid, Rows.Find("property:Integer")->GetRow().Choices).Value);
	CHECK(!Rows.Convert("property:Utf8", std::wstring_view(L"a\0b", 3), Rows.Find("property:Utf8")->GetRow().Choices).Value);
	CHECK(!Rows.Convert("property:Utf16", L"a\nb", Rows.Find("property:Utf16")->GetRow().Choices).Value);
	CHECK(std::get<std::wstring>(*Rows.Convert("property:Utf16", L"Ω", Rows.Find("property:Utf16")->GetRow().Choices).Value) == L"Ω");
	CHECK(std::get<bool>(*Rows.Convert("property:Flag", L"false", Rows.Find("property:Flag")->GetRow().Choices).Value) == false);
	CHECK(!Rows.Convert("property:Flag", L"TRUE", Rows.Find("property:Flag")->GetRow().Choices).Value);
	CHECK(std::get<std::int64_t>(*Rows.Convert("property:Choice", L"", Rows.Find("property:Choice")->GetRow().Choices, 1).Value) == 2);
	CHECK(!Rows.Convert("property:Choice", L"", Rows.Find("property:Choice")->GetRow().Choices, 2).Value);
	CHECK(
		std::get<TMetadataReferenceValue>(*Rows.Convert("property:Reference", L"document:2", Rows.Find("property:Reference")->GetRow().Choices).Value)
			.Token == L"document:2");
	CHECK(!Rows.Convert("property:Reference", L"Same name", Rows.Find("property:Reference")->GetRow().Choices).Value);
	CHECK(Throws<std::invalid_argument>(
		[]
		{
			MetadataValue(TPropertyValue(TComponentRef<TComponent>{}));
		}));
	Source.FailRead = true;
	CHECK(Throws<TTaggedMetadataFailure>(
		[&]
		{
			CaptureMetadataRows(Source);
		}));
	Source.FailRead = false;

	const std::array OtherChoices{ TPropertyChoice{ std::int64_t{ 2 }, L"Two" }, TPropertyChoice{ std::int64_t{ 3 }, L"Three" } };
	std::vector<TPropertyDescriptor> OtherProperties;
	for (const auto& P : Properties)
	{
		if (P.GetName() == "Choice")
			OtherProperties.emplace_back(
				"Choice", TValueKind::Integer, Getter, Setter, nullptr, Persistent, nullptr, nullptr, Receiver, L"", OtherChoices);
		else
			OtherProperties.push_back(P);
	}
	const Dcl::TClassIdentity OtherType_Identity("TOtherRowPlanTest", &TComponent::StaticIdentity());
	const TClassDescriptor OtherType(OtherType_Identity, &TComponent::StaticClass(), std::move(OtherProperties), {},
		Dcl::TClassConstruction::Abstract, Defaults, std::vector(Groups.begin(), Groups.end()));
	TRowSource Other(OtherType);
	Other.Values = Source.Values;
	Other.Values.emplace_back("Integer", std::int64_t{ 9 });
	const std::array Multiple{ Snapshot, CaptureMetadataRows(Other) };
	const TMetadataRows Mixed(Multiple, { TMetadataRowPolicy::Document, false });
	CHECK(!Mixed.Find("property:Name") && Mixed.Find("property:Integer")->GetRow().Mixed);
	CHECK(Mixed.Find("property:Choice")->GetRow().Choices.size() == 1);
	CHECK(std::get<std::int64_t>(*Mixed.Convert("property:Choice", L"", Mixed.Find("property:Choice")->GetRow().Choices, 0).Value) == 2);
	Source.Values.emplace_back("Utf8", std::string("replacement"));
	CHECK(Rows.Find("property:Utf8")->GetRow().Value == L"owned text");
	Source.Values.back().second = std::string(32768, 'x');
	auto LongSnapshot = CaptureMetadataRows(Source);
	const TMetadataRows Long(std::span(&LongSnapshot, 1), { TMetadataRowPolicy::Document, false });
	CHECK(!Long.Find("property:Utf8")->GetRow().ReadOnly && Long.Find("property:Utf8")->GetRow().Value.size() == 32768);

	TClassRegistry Registry;
	RegisterWindowsClasses(Registry);
	unsigned Collections = 0, IndexSets = 0;
	for (std::size_t I = 0; I < Registry.GetClassCount(); ++I)
		for (const auto* P : Registry.GetClass(I).GetEffectiveProperties())
			if (P->GetKind() == TValueKind::AccessibleRole)
			{
				const auto RoleChoices = P->GetChoices();
				CHECK(std::ranges::find(RoleChoices, L"Link", &TPropertyChoice::Label) != RoleChoices.end());
			}
			else if (P->GetKind() == TValueKind::IndexSet)
			{
				++IndexSets;
				TRowSource Native(Registry.GetClass(I));
				const auto IntrinsicSnapshot = CaptureMetadataRows(Native, TMetadataRowPolicy::Document);
				const TMetadataRows BuiltIn(std::span(&IntrinsicSnapshot, 1), { TMetadataRowPolicy::Document, false });
				const auto Key = "property:" + std::string(P->GetName());
				const auto* Plan = BuiltIn.Find(Key);
				const auto& Identity = Native.GetType().GetIdentity();
				const bool CheckedList = Identity.IsA(TCheckListBox::StaticIdentity());
				if (CheckedList || Identity.IsA(TCheckGroup::StaticIdentity()) || Identity.IsA(TCheckComboBox::StaticIdentity()))
				{
					CHECK(Plan && !Plan->GetRow().ReadOnly && Plan->GetRow().Editor == TPropertyEditorKind::Dialog);
					if (Plan)
					{
						const auto& Row = Plan->GetRow();
						const auto* Draft = std::get_if<TCheckedItemsEditValue>(&Row.DialogValue);
						CHECK(Draft && Draft->SelectedIndices.has_value() == CheckedList);
						const auto Patch = BuiltIn.ConvertDialog(Key, Row.DialogValue);
						CHECK(Patch.Error.empty() && Patch.Values.size() == (CheckedList ? 5u : 3u));
						CHECK(!BuiltIn.Convert(Key, L"0,2", Row.Choices).Error.empty());
					}
					continue;
				}
				CHECK(Plan && !Plan->GetRow().ReadOnly && Plan->GetRow().Editor == TPropertyEditorKind::Text);
				const auto Parsed = BuiltIn.Convert(Key, L"0,2", BuiltIn.Find(Key)->GetRow().Choices);
				CHECK(Parsed.Value && Parsed.Error.empty());
				if (Parsed.Value)
					CHECK(std::get<TIndexSet>(*Parsed.Value) == TIndexSet(std::array<std::size_t, 2>{ 0, 2 }));
				if (Parsed.Value)
					CHECK(MetadataValueText(*Parsed.Value) == L"0,2");
				CHECK(!BuiltIn.Convert(Key, L"2,0", BuiltIn.Find(Key)->GetRow().Choices).Error.empty());
				std::printf("METADATA_INTRINSIC_INDEX_SET class=%.*s property=%.*s formatter_parser=1 unordered_refused=1%c",
					static_cast<int>(Registry.GetClass(I).GetName().size()), Registry.GetClass(I).GetName().data(),
					static_cast<int>(P->GetName().size()), P->GetName().data(), 10);
			}
			else if (P->GetKind() >= TValueKind::Utf16StringList)
			{
				++Collections;
				CHECK(dynamic_cast<const TMetadataPropertyProvider*>(P->GetPresentation()));
			}
	CHECK(Collections > 0 && IndexSets > 0);
	{
		TRowSource Left(TCheckComboBox::StaticClass()), Right(TCheckComboBox::StaticClass());
		const TStringList Items(std::array<std::wstring_view, 3>{ L"Blue", L"Green", L"Red" });
		Left.Values = { { "Items", Items }, { "CheckedIndices", TIndexSet{ 0, 2 } } };
		Right.Values = { { "Items", Items }, { "CheckedIndices", TIndexSet{ 1 } } };
		std::array ComboSnapshots{ CaptureMetadataRows(Left, TMetadataRowPolicy::Document),
			CaptureMetadataRows(Right, TMetadataRowPolicy::Document) };
		const TMetadataRows ComboRows(ComboSnapshots, { TMetadataRowPolicy::Document, false });
		const auto& Parent = ComboRows.Find("property:CheckedIndices")->GetRow();
		CHECK(Parent.Mixed && Parent.ReadOnly && Parent.HasMembers);
		const auto& Green = ComboRows.Find("property:CheckedIndices.1")->GetRow();
		CHECK(Green.Mixed && !Green.ReadOnly && Green.Name == L"Green");
		const auto First = ComboRows.Convert(Green.Key, L"true", Green.Choices, {}, 0);
		const auto Second = ComboRows.Convert(Green.Key, L"true", Green.Choices, {}, 1);
		CHECK(First.Value && std::get<TIndexSet>(*First.Value) == TIndexSet({ 0, 1, 2 }));
		CHECK(Second.Value && std::get<TIndexSet>(*Second.Value) == TIndexSet({ 1 }));
		for (auto& Member : ComboSnapshots[0].Properties)
			if (Member.Property->GetName() == "CheckedIndices")
				Member.ReadOnlyReason = L"Locked";
		const TMetadataRows Locked(ComboSnapshots, { TMetadataRowPolicy::Document, false });
		CHECK(Locked.Find(Green.Key)->GetRow().ReadOnly);
	}
	TRowSource Images(TImageList::StaticClass());
	Images.Values.emplace_back("SourceWidth", std::int64_t{ 20 });
	Images.Values.emplace_back("SourceHeight", std::int64_t{ 17 });
	Images.Values.emplace_back("DisplayWidth", std::int64_t{ 20 });
	Images.Values.emplace_back("DisplayHeight", std::int64_t{ 17 });
	for (const auto Depth : { 16, 24, 32 })
	{
		Images.Values.emplace_back("ColorDepth", std::int64_t{ Depth });
		auto S = CaptureMetadataRows(Images, TMetadataRowPolicy::Document);
		const TMetadataRows Plan(std::span(&S, 1), { TMetadataRowPolicy::Document, false });
		for (const auto Policy : { TMetadataRowPolicy::Document, TMetadataRowPolicy::Runtime })
		{
			const TMetadataRows Profile(std::span(&S, 1), { Policy, true });
			const std::array Fields{ std::pair{ "SourceWidth", L"Source Width" }, std::pair{ "SourceHeight", L"Source Height" },
				std::pair{ "DisplayWidth", L"Display Width" }, std::pair{ "DisplayHeight", L"Display Height" },
				std::pair{ "ColorDepth", L"Color Depth" } };
			for (const auto& [Key, Label] : Fields)
			{
				const auto* Field = Profile.Find("property:" + std::string(Key));
				CHECK(
					Field && Field->GetProperty()->GetName() == Key && Field->GetRow().Name == Label && Field->GetRow().Parent == "group:ImageData");
				CHECK(!Profile.Find("property:" + Detail::Utf8(Label)));
			}
		}
		CHECK(Plan.Find("property:Images")->GetContext().ImageOptions->SourceSize == (TPixelSize{ 20, 17 }));
		CHECK(Plan.Find("property:Images")->GetRow().Value.find(std::to_wstring(Depth)) != std::wstring::npos);
		const auto Operation = Plan.ConvertDialog("property:Images", Plan.Find("property:Images")->GetRow().DialogValue);
		CHECK(Operation.ImageRemap && Operation.Values.empty() && Operation.Error.empty());
		Images.Values.pop_back();
	}
	Images.Values.emplace_back("ColorDepth", std::int64_t{ 15 });
	CHECK(Throws<std::out_of_range>(
		[&]
		{
			CaptureMetadataRows(Images, TMetadataRowPolicy::Document);
		}));
	Images.Values.pop_back();
	CHECK(Throws<std::invalid_argument>(
		[]
		{
			StockPropertyPresentation(static_cast<TStockPropertyPresentation>(999));
		}));

	TRowSource ActionList(TActionList::StaticClass());
	ActionList.Values.emplace_back("Images", TMetadataReferenceValue{ L"Source", L"image:1", {} });
	ActionList.References.emplace_back("Images", &Images);
	TRowSource Action(TAction::StaticClass());
	Action.Owner = &ActionList;
	auto ActionSnapshot = CaptureMetadataRows(Action, TMetadataRowPolicy::Document);
	const TMetadataRows ActionRows(std::span(&ActionSnapshot, 1), { TMetadataRowPolicy::Document, false });
	const auto& ImageContext = ActionRows.Find("property:ImageIndex")->GetContext();
	CHECK(ImageContext.ImageSourceToken == L"image:1" && ImageContext.ImageOptions->SourceSize == (TPixelSize{ 20, 17 }));
	TRowSource List(TListView::StaticClass());
	auto ListSnapshot = CaptureMetadataRows(List, TMetadataRowPolicy::Document);
	const TMetadataRows ListRows(std::span(&ListSnapshot, 1), { TMetadataRowPolicy::Document, false });
	CHECK(ListRows.Find("property:IconSpacing") && !ListRows.Find("property:IconSpacingWidth") && !ListRows.Find("property:IconSpacingHeight"));
	CHECK(ListRows.Find("property:Columns")->GetContext().ListKind == TListDataEditorKind::Columns);
	CHECK(ListRows.Find("property:Items")->GetContext().ListKind == TListDataEditorKind::Items);
	CHECK(ListRows.Find("property:Groups")->GetContext().ListKind == TListDataEditorKind::Groups);
	CHECK(ListRows.Find("property:IconSpacing")->GetContext().ListKind == TListDataEditorKind::Spacing);
	const TMetadataRows RuntimeListRows(std::span(&ListSnapshot, 1));
	CHECK(RuntimeListRows.Find("property:IconSpacingWidth") && !RuntimeListRows.Find("property:IconSpacing"));
	CHECK(RuntimeListRows.Find("property:IconSpacingWidth")->GetProperty()->GetName() == "IconSpacingWidth");
	List.Values.emplace_back("SmallImages", TMetadataReferenceValue{ L"Unavailable", L"unavailable:1", {} });
	auto MissingListSnapshot = CaptureMetadataRows(List, TMetadataRowPolicy::Document);
	const TMetadataRows MissingList(std::span(&MissingListSnapshot, 1), { TMetadataRowPolicy::Document, false });
	CHECK(MissingList.Find("property:Items")->GetRow().ReadOnly);
	CHECK(MissingList.Find("property:Items")->GetContext().ListImageSourceTokens[0] == L"unavailable:1");
	auto ListCandidate = std::get<TListDataEditValue>(ListRows.Find("property:Items")->GetRow().DialogValue);
	ListCandidate.IconSpacing = TLogicalSize{ 21, 31 };
	const auto ListPatch = ListRows.ConvertDialog("property:IconSpacing", ListCandidate);
	CHECK(ListPatch.Error.empty() && ListPatch.Values.size() == 9);
	CHECK(ListPatch.Values[7].Name == "IconSpacingWidth" && std::get<std::int64_t>(ListPatch.Values[7].Value) == 21);
	TRowSource Filters(TFileOpenDialog::StaticClass());
	auto FilterSnapshot = CaptureMetadataRows(Filters, TMetadataRowPolicy::Document);
	const TMetadataRows FilterRows(std::span(&FilterSnapshot, 1), { TMetadataRowPolicy::Document, false });
	CHECK(std::holds_alternative<TFileDialogFilterEditValue>(FilterRows.Find("property:Filters")->GetRow().DialogValue));
	const auto FilterPatch = FilterRows.ConvertDialog("property:Filters", TFileDialogFilterEditValue{});
	CHECK(FilterPatch.Error.empty() && FilterPatch.Values.size() == 2 && FilterPatch.Values[1].Name == "FilterIndex");
	std::printf(
		"METADATA_ROW_PLANNER kinds=13 strict=1 references=explicit mixed=1 choice_intersection=1 collection_context=1 custom_provider=1 shipped_collections=%u\n",
		Collections);
}

void GeometryMetadataRows()
{
	TRowSource First(TPanel::StaticClass()), Second(TPanel::StaticClass());
	const TChildGeometry A{ { 11, 12 }, 80, 24 }, B{ { 90, 91 }, 120, 60 };
	First.Values.emplace_back("Geometry", TControlGeometry(A));
	Second.Values.emplace_back("Geometry", TControlGeometry(B));
	const std::array Snapshots{ CaptureMetadataRows(First, TMetadataRowPolicy::Document), CaptureMetadataRows(Second, TMetadataRowPolicy::Document) };
	const TMetadataRows Rows(Snapshots);
	const auto& Parent = Rows.Find("property:Geometry")->GetRow();
	const auto& Width = Rows.Find("property:Geometry.width")->GetRow();
	CHECK(Parent.Editor == TPropertyEditorKind::Parent && Parent.ReadOnly && Parent.Expanded);
	CHECK(Width.Name == L"Width" && Width.Parent == Parent.Key && Width.Mixed && !Width.ReadOnly);
	CHECK(Width.Description == L"Position and size in the parent's client area.");
	const auto ForFirst = Rows.Convert(Width.Key, L"42", Rows.Find(Width.Key)->GetRow().Choices, {}, 0),
			   ForSecond = Rows.Convert(Width.Key, L"42", Rows.Find(Width.Key)->GetRow().Choices, {}, 1);
	CHECK(ForFirst.Value && ForSecond.Value);
	CHECK(std::get<TControlGeometry>(*ForFirst.Value) == TControlGeometry(TChildGeometry{ { 11, 12 }, 42, 24 }));
	CHECK(std::get<TControlGeometry>(*ForSecond.Value) == TControlGeometry(TChildGeometry{ { 90, 91 }, 42, 60 }));
	CHECK(!Rows.Convert(Width.Key, L"-1", Rows.Find(Width.Key)->GetRow().Choices).Value &&
		!Rows.Convert(Width.Key, L"2147483647", Rows.Find(Width.Key)->GetRow().Choices).Value);
	CHECK(!Rows.Convert(Width.Key, L"2147483648", Rows.Find(Width.Key)->GetRow().Choices).Value &&
		!Rows.Convert(Width.Key, L" 42", Rows.Find(Width.Key)->GetRow().Choices).Value);
	CHECK(!Rows.Convert(Width.Key, L"42", Rows.Find(Width.Key)->GetRow().Choices, {}, 2).Value &&
		!Rows.Convert(Parent.Key, L"42", Rows.Find(Parent.Key)->GetRow().Choices).Value);
	TRowSource Combo(TComboBox::StaticClass());
	const auto ComboSnapshot = CaptureMetadataRows(Combo, TMetadataRowPolicy::Document);
	const TMetadataRows ComboRows(std::span(&ComboSnapshot, 1));
	const auto& Intrinsic = ComboRows.Find("property:Geometry.height")->GetRow();
	CHECK(Intrinsic.ReadOnly && Intrinsic.Value == L"Intrinsic" &&
		!ComboRows.Convert(Intrinsic.Key, L"40", ComboRows.Find(Intrinsic.Key)->GetRow().Choices).Value);
	CHECK(Intrinsic.Description == L"The control sets this size itself.");
	TRowSource Form(TForm::StaticClass());
	const auto FormSnapshot = CaptureMetadataRows(Form, TMetadataRowPolicy::Document);
	const TMetadataRows FormRows(std::span(&FormSnapshot, 1));
	CHECK(FormRows.Find("property:Geometry.x")->GetRow().Description.find(L"desktop") != std::wstring::npos);
	CHECK(FormRows.Find("property:Geometry.clientWidth")->GetRow().Name == L"Client width");
	const auto Positioned = FormRows.Convert("property:Geometry.x", L"-120", FormRows.Find("property:Geometry.x")->GetRow().Choices);
	CHECK(Positioned.Value && std::get<TControlGeometry>(*Positioned.Value) == TControlGeometry(TFormGeometry{ { -120, 100 }, { 640, 480 } }));
	const std::array MixedShape{ Snapshots[0], FormSnapshot };
	const TMetadataRows Mixed(MixedShape, { TMetadataRowPolicy::Document, false });
	CHECK(Mixed.Find("property:Geometry") && !Mixed.Find("property:Geometry.width") && !Mixed.Find("property:Geometry.x"));
	std::printf("GEOMETRY_METADATA_FIELDS per_object_preservation=1 units=1 intrinsic_readonly=1 range_refusal=1 mixed_shape=1\n");
}

void ScrollBarMetadataRows()
{
	TRowSource First(TForm::StaticClass()), Second(TForm::StaticClass());
	First.Values.emplace_back("HorzScrollBar", TControlScrollBarValue{});
	Second.Values.emplace_back("HorzScrollBar", TControlScrollBarValue{ 12, 0, 0, false, true });
	const std::array Snapshots{ CaptureMetadataRows(First, TMetadataRowPolicy::Document), CaptureMetadataRows(Second, TMetadataRowPolicy::Document) };
	const TMetadataRows Rows(Snapshots);
	const auto& Parent = Rows.Find("property:HorzScrollBar")->GetRow();
	const auto& Increment = Rows.Find("property:HorzScrollBar.increment")->GetRow();
	const auto& Margin = Rows.Find("property:HorzScrollBar.margin")->GetRow();
	const auto& Tracking = Rows.Find("property:HorzScrollBar.tracking")->GetRow();
	const auto& Visible = Rows.Find("property:HorzScrollBar.visible")->GetRow();
	CHECK(Parent.Editor == TPropertyEditorKind::Parent && Parent.ReadOnly && Rows.Find("property:VertScrollBar.range"));
	CHECK(Increment.Name == L"Increment" && Increment.Parent == Parent.Key && Increment.Mixed && !Increment.ReadOnly &&
		Increment.Editor == TPropertyEditorKind::Text);
	CHECK(!Margin.Mixed && Margin.Value == L"0" && Tracking.Mixed && Tracking.Editor == TPropertyEditorKind::Choice && Tracking.Choices.size() == 2);
	CHECK(!Visible.Mixed && Visible.Value == L"true" && Increment.Description == L"Scroll step for the arrows and the mouse wheel.");
	const auto Convert = [&](const TPropertyGridRow& Row, std::wstring_view Text, std::size_t Object)
	{
		return Rows.Convert(Row.Key, Text, Rows.Find(Row.Key)->GetRow().Choices, {}, Object);
	};
	const auto ForFirst = Convert(Increment, L"20", 0), ForSecond = Convert(Increment, L"20", 1);
	CHECK(ForFirst.Value && ForSecond.Value);
	CHECK(std::get<TControlScrollBarValue>(*ForFirst.Value) == (TControlScrollBarValue{ 20, 0, 0, true, true }));
	CHECK(std::get<TControlScrollBarValue>(*ForSecond.Value) == (TControlScrollBarValue{ 20, 0, 0, false, true }));
	const auto Hidden = Convert(Visible, L"false", 1);
	CHECK(Hidden.Value && std::get<TControlScrollBarValue>(*Hidden.Value) == (TControlScrollBarValue{ 12, 0, 0, false, false }));
	for (const auto Text : { L"0", L"32768", L"2147483648", L" 20", L"x" })
		CHECK(!Convert(Increment, Text, 0).Value && !Convert(Increment, Text, 0).Error.empty());
	CHECK(!Convert(Margin, L"65536", 0).Value && !Convert(Tracking, L"yes", 0).Value && !Convert(Increment, L"20", 2).Value);
	CHECK(!Rows.Convert(Parent.Key, L"20", Parent.Choices).Value);
	TRowSource Panel(TPanel::StaticClass());
	const std::array MixedShape{ Snapshots[0], CaptureMetadataRows(Panel, TMetadataRowPolicy::Document) };
	const TMetadataRows Mixed(MixedShape, { TMetadataRowPolicy::Document, false });
	CHECK(!Mixed.Find("property:HorzScrollBar") && !Mixed.Find("property:HorzScrollBar.increment"));
	std::printf("SCROLL_BAR_METADATA_MEMBERS per_object_record=1 mixed=per_member boolean=choice refusal=validated mixed_shape=absent\n");
}

void FontMetadataRows()
{
	const TFontValue First = TExplicitFont{ L"Segoe UI", 600, 537, false, false, false };
	const TFontValue Second = TExplicitFont{ L"Segoe UI", 768, 700, false, false, false };
	TRowSource Parent(TForm::StaticClass()), Other(TForm::StaticClass());
	Parent.Values.emplace_back("Font", First);
	Other.Values.emplace_back("Font", Second);
	TRowSource A(TButton::StaticClass()), B(TButton::StaticClass());
	A.Owner = &Other;
	B.Owner = &Other;
	A.Values.emplace_back("Parent", TMetadataReferenceValue{ L"Parent", L"parent", {} });
	B.Values = A.Values;
	A.References.emplace_back("Parent", &Parent);
	B.References = A.References;
	const auto SnapshotA = CaptureMetadataRows(A, TMetadataRowPolicy::Document);
	auto SnapshotB = CaptureMetadataRows(B, TMetadataRowPolicy::Document);
	const auto Rows = [&](const TMetadataObjectSnapshot& Right)
	{
		return TMetadataRows(std::array{ SnapshotA, Right }, { TMetadataRowPolicy::Document, false });
	};
	const auto Common = Rows(SnapshotB);
	const auto* Plan = Common.Find("property:Font");
	CHECK(Plan && !Plan->GetRow().ReadOnly && Plan->GetRow().Editor == TPropertyEditorKind::Dialog);
	CHECK(Plan->GetContext().FontOptions && Plan->GetContext().FontOptions->InheritedFont == First);
	CHECK(!Plan->GetRow().Mixed);
	const auto Patch = Common.ConvertDialog("property:Font", TPropertyDialogValue(Second));
	CHECK(Patch.Error.empty() && Patch.Values.size() == 1 && std::get<TFontValue>(Patch.Values[0].Value) == Second);
	CHECK(!Common.ConvertDialog("property:Font", TPropertyDialogValue(std::int64_t{ 4 })).Error.empty());
	B.References[0].second = &Other;
	SnapshotB = CaptureMetadataRows(B, TMetadataRowPolicy::Document);
	const auto Varying = Rows(SnapshotB);
	CHECK(!Varying.Find("property:Font")->GetContext().FontOptions->InheritedFont);
	CHECK(!Varying.Find("property:Font")->GetRow().Mixed);
	B.Values.emplace_back("Font", Second);
	SnapshotB = CaptureMetadataRows(B, TMetadataRowPolicy::Document);
	CHECK(Rows(SnapshotB).Find("property:Font")->GetRow().Mixed);
	A.References.clear();
	const auto Unknown = CaptureMetadataRows(A, TMetadataRowPolicy::Document);
	const TMetadataRows UnknownRows(std::span(&Unknown, 1), { TMetadataRowPolicy::Document, false });
	CHECK(!UnknownRows.Find("property:Font")->GetContext().FontOptions->InheritedFont);
	TRowSource X(TButton::StaticClass()), Y(TButton::StaticClass());
	X.Values.emplace_back("Font", TFontValue{ TExplicitFont{ L"Segoe UI", 600, 537, false, true, false } });
	Y.Values.emplace_back("Font", TFontValue{ TExplicitFont{ L"Segoe UI", 600, 699, true, true, false } });
	const auto SX = CaptureMetadataRows(X, TMetadataRowPolicy::Document), SY = CaptureMetadataRows(Y, TMetadataRowPolicy::Document);
	const TMetadataRows Styles(std::array{ SX, SY }, { TMetadataRowPolicy::Document, false });
	const TMetadataRows Reversed(std::array{ SY, SX }, { TMetadataRowPolicy::Document, false });
	const auto Summary = Styles.Find("property:Font")->GetContext().FontOptions->Styles;
	CHECK(Summary.Bold == false && !Summary.Italic && Summary.Underline == true && Summary.StrikeOut == false);
	CHECK(Summary == Reversed.Find("property:Font")->GetContext().FontOptions->Styles);
	Y.Values[0].second = TFontValue{ TExplicitFont{ L"Segoe UI", 600, 700, true, true, false } };
	const auto Bold = CaptureMetadataRows(Y, TMetadataRowPolicy::Document);
	const TMetadataRows MixedBold(std::array{ SX, Bold }, { TMetadataRowPolicy::Document, false });
	CHECK(!MixedBold.Find("property:Font")->GetContext().FontOptions->Styles.Bold);
	for (const TFontValue V : { TFontValue{ TParentFont{} }, TFontValue{ TSystemMessageFont{} } })
	{
		Y.Values[0].second = V;
		const auto NonExplicit = CaptureMetadataRows(Y, TMetadataRowPolicy::Document);
		const TMetadataRows UnknownStyle(std::array{ SX, NonExplicit }, { TMetadataRowPolicy::Document, false });
		CHECK(UnknownStyle.Find("property:Font")->GetContext().FontOptions->Styles == TFontStyleSummary{});
	}
	std::printf("FONT_METADATA_ROWS visual_parent_not_owner=1 common_basis=1 varying_basis=1 mixed_requested=1 unknown_basis=1 typed_conversion=1\n");
}

void ShapeImageMetadataRows()
{
	TRowSource Shape(TShape::StaticClass()), Other(TShape::StaticClass());
	Other.Values = { { "Pen", TPenValue{ TRgbColor{ 11, 22, 33 }, 4, TPenStyle::Dot, TPenMode::Copy } } };
	const TMetadataRows Rows(
		std::array{ CaptureMetadataRows(Shape, TMetadataRowPolicy::Document), CaptureMetadataRows(Other, TMetadataRowPolicy::Document) },
		{ TMetadataRowPolicy::Document, false });
	const auto* Pen = Rows.Find("property:Pen");
	const auto* Brush = Rows.Find("property:Brush");
	CHECK(Pen && Brush && Pen->GetRow().Mixed && !Brush->GetRow().Mixed);
	CHECK(Pen->GetRow().Editor == TPropertyEditorKind::Dialog && !Pen->GetRow().ReadOnly && Pen->GetContext().ColorOptions);
	const TPenValue Value{ TSystemColor::Highlight, 2, TPenStyle::Dash, TPenMode::ExclusiveOr };
	const auto Converted = Rows.ConvertDialog("property:Pen", Value);
	CHECK(Converted.Error.empty() && Converted.Values.size() == 1 && std::get<TPenValue>(Converted.Values[0].Value) == Value);
	CHECK(!Rows.ConvertDialog("property:Pen", TBrushValue{}).Error.empty());
	auto Bad = Value;
	Bad.Width = -1;
	CHECK(Throws<std::out_of_range>(
		[&]
		{
			Rows.ConvertDialog("property:Pen", Bad);
		}));
	TRowSource Picture(TImage::StaticClass());
	const auto Images = DclShapeImageTests::Pixels();
	Picture.Values = { { "Picture", Images } };
	const TMetadataRows PictureRows(
		std::array{ CaptureMetadataRows(Picture, TMetadataRowPolicy::Document) }, { TMetadataRowPolicy::Document, false });
	const auto* P = PictureRows.Find("property:Picture");
	CHECK(P && !P->GetRow().ReadOnly && P->GetContext().ImageOptions);
	const auto& Options = *P->GetContext().ImageOptions;
	CHECK(Options.CanonicalPicture && Options.Images == Images);
	const TImageListEditValue Candidate(Options.SourceSize, Options.DisplaySize, Options.Depth, Images);
	const auto Patch = PictureRows.ConvertDialog("property:Picture", Candidate);
	CHECK(Patch.Error.empty() && Patch.Values.size() == 1 && !Patch.ImageRemap && std::get<TImageCollection>(Patch.Values[0].Value) == Images);
	auto TooMany = Candidate;
	TooMany.Images = TImageCollection(std::array{ Images.GetAsset(0), Images.GetAsset(0) });
	CHECK(!PictureRows.ConvertDialog("property:Picture", TooMany).Error.empty());

	// The larger variant needs a fitted preview. The smaller PNG supplies its pixels.
	const TImageEntry Png(TPngImageView{ 241, 241, std::as_bytes(std::span(ImageVariantBudgetFixtures::Png241)) });
	const std::vector<std::byte> White(257 * 257 * 3, std::byte{ 255 });
	const TImageEntry Bitmap(TBitmapImageView{ 257, 257, TBitmapAlphaMode::Opaque, White, {} });
	const TImageAsset Photo(std::array{ Png, Bitmap });
	const auto Preview = [&](const TImageAsset& Asset)
	{
		Picture.Values = { { "Picture", TImageCollection(std::array{ Asset }) } };
		const TMetadataRows Capture(
			std::array{ CaptureMetadataRows(Picture, TMetadataRowPolicy::Document) }, { TMetadataRowPolicy::Document, false });
		return Capture.Find("property:Picture")->GetRow().PreviewImage.value();
	};
	const auto Decodes = []
	{
		return Detail::TImageTestAccess::Counts().Resources[3].Created;
	};
	const auto Before = Decodes();
	const auto First = Preview(Photo);
	CHECK(First.GetVariant(0).GetWidth() == 64 && Decodes() == Before + 1);
	CHECK(Preview(Photo) == First && Decodes() == Before + 1);
	const auto Second = Preview(TImageAsset(Bitmap));
	CHECK(Second != First && Second.GetVariant(0).GetWidth() == 64);
	CHECK(Preview(Photo) == First && Decodes() == Before + 1);
	std::puts(
		"SHAPE_IMAGE_METADATA typed_styles=complete mixed=editable wrong_kind=refused invalid_pen=refused picture_limit=1 source_variants=exact image_remap=absent");
}
