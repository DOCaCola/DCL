void PropertyWithholding()
{
	const auto& Base = TProbe::StaticClass();
	const std::array<std::string_view, 1> Small{ "Small" }, Missing{ "Unknown" }, Own{ "Own" };
	const std::array<std::string_view, 2> Duplicate{ "Small", "Small" };
	const std::array OwnProperties{ MakeProperty<TProbe, bool, &TProbe::GetFlag, &TProbe::SetFlag>("Own") };
	const auto Construct =
		[&](const TClassDescriptor* Parent, std::span<const TPropertyDescriptor> Properties, std::span<const std::string_view> Names)
	{
		const Dcl::TClassIdentity Invalid_Identity("WithholdingRefusal", Parent ? &Parent->GetIdentity() : nullptr);
		TClassDescriptor Invalid(Invalid_Identity, Parent, std::vector(Properties.begin(), Properties.end()), {}, Dcl::TClassConstruction::Abstract,
			{}, {}, {}, nullptr, nullptr, nullptr, Names);
	};
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Construct(&Base, {}, Missing);
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Construct(&Base, {}, Duplicate);
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Construct(&Base, OwnProperties, Own);
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Construct(nullptr, {}, Small);
		}));
	const Dcl::TClassIdentity Middle_Identity("WithheldMiddle", &Base.GetIdentity());
	const TClassDescriptor Middle(Middle_Identity, &Base, {}, {}, Dcl::TClassConstruction::Abstract, {}, {}, {}, nullptr, nullptr, nullptr, Small);
	const Dcl::TClassIdentity Leaf_Identity("WithheldLeaf", &Middle.GetIdentity());
	const TClassDescriptor Leaf(
		Leaf_Identity, &Middle, std::vector(OwnProperties.begin(), OwnProperties.end()), {}, Dcl::TClassConstruction::Abstract);
	CHECK(!Middle.FindProperty("Small") && !Leaf.FindProperty("Small"));
	CHECK(!Middle.FindDefault("Small") && !Leaf.FindDefault("Small"));
	CHECK(Leaf.FindProperty("Flag") == Base.FindProperty("Flag"));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Construct(&Middle, {}, Small);
		}));
	const std::array Shadow{ MakeProperty<TProbe, bool, &TProbe::GetFlag, &TProbe::SetFlag>("Small") };
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Construct(&Middle, Shadow, {});
		}));
	std::vector<const TPropertyDescriptor*> Expected(Base.GetEffectiveProperties().begin(), Base.GetEffectiveProperties().end());
	std::erase_if(Expected,
		[](const auto* P)
		{
			return P->GetName() == "Small";
		});
	CHECK(Leaf.GetDeclaredProperties().size() == 1 && Leaf.FindProperty("Own") != &OwnProperties[0]);
	Expected.push_back(&Leaf.GetDeclaredProperties()[0]);
	CHECK(std::equal(Expected.begin(), Expected.end(), Leaf.GetEffectiveProperties().begin(), Leaf.GetEffectiveProperties().end()));
	const auto Values = Leaf.PreparePersistentValues();
	CHECK(std::none_of(Values.GetValues().begin(), Values.GetValues().end(),
		[](const auto& V)
		{
			return V.Name == "Small";
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Leaf.PreparePersistentValues(std::array<TPropertyAssignment, 1>{ { { "Small", std::int64_t{ 7 } } } });
		}));

	TClassRegistry Registry;
	RegisterWindowsClasses(Registry);
	for (std::size_t I = 0; I < Registry.GetClassCount(); ++I)
	{
		const auto& Type = Registry.GetClass(I);
		// Historical declaration walk is the independent regression oracle.
		std::vector<const TClassDescriptor*> Chain(0);
		for (auto* C = &Type; C; C = C->GetBase())
			Chain.push_back(C);
		if (std::any_of(Chain.begin(), Chain.end(),
				[](const auto* C)
				{
					return !C->GetDeclaredWithheldInheritedProperties().empty();
				}))
			continue;
		std::vector<const TPropertyDescriptor*> Old(0);
		for (auto C = Chain.rbegin(); C != Chain.rend(); ++C)
			for (const auto& P : (*C)->GetDeclaredProperties())
				Old.push_back(&P);
		const bool Equal = std::equal(Old.begin(), Old.end(), Type.GetEffectiveProperties().begin(), Type.GetEffectiveProperties().end());
		CHECK(Equal);
		if (!Equal)
			throw TScenarioFailure{};
		std::printf(
			"EFFECTIVE_PROPERTIES class=%.*s unchanged=1 count=%zu\n", static_cast<int>(Type.GetName().size()), Type.GetName().data(), Old.size());
	}
	const auto& Status = TStatusBar::StaticClass();
	const auto& Split = TSplitter::StaticClass();
	CHECK(!Split.FindProperty("Caption"));
	for (const auto Name : { "Geometry", "Font", "Visible", "Enabled", "EdgePane", "ClientPane", "Align", "LayoutOrder", "MinWidth", "MinHeight" })
		CHECK(Split.FindProperty(Name) && Split.FindProperty(Name)->GetRole() == TPropertyRole::PersistentValue);
	CHECK(Split.GetLayoutCapabilities() == (TLayoutCapabilities{ 30, true, true, true }));
	CHECK(std::ranges::any_of(Split.GetEffectiveGroups(),
			  [](const auto* Group)
			  {
				  return Group->GetName() == "Accessibility";
			  }) &&
		Split.FindProperty("Geometry")->GetKind() == TValueKind::Geometry && Split.FindProperty("Geometry")->HasPreparedWrite());
	CHECK(Split.CanConstruct() && Split.FindEvent("OnMoved"));
	CHECK(!Status.FindProperty("Caption") && !Status.FindDefault("Caption"));
	const auto Prepared = Status.PreparePersistentValues();
	CHECK(std::none_of(Prepared.GetValues().begin(), Prepared.GetValues().end(),
		[](const auto& V)
		{
			return V.Name == "Caption";
		}));
	CHECK(std::none_of(Status.GetEffectiveProperties().begin(), Status.GetEffectiveProperties().end(),
		[](const auto* P)
		{
			return P->GetName() == "Caption";
		}));
}

void GroupExtension()
{
	const auto Group = [](std::string_view Name, std::span<const std::string_view> Members)
	{
		return TPropertyGroupDescriptor(
			Name, Members, [](std::span<const TPropertyValue>) {}, [](TComponent&, std::span<const TPropertyValue>) {}, [](TComponent&) {});
	};
	const std::array<std::string_view, 2> Original{ "Small", "Flag" };
	const std::array<std::string_view, 1> Target{ "Target" }, Appended{ "Extra" };
	const TClassIdentity ParentId("ExtensionBase", &TProbe::StaticIdentity());
	const auto InheritedExtra =
		MakeProperty<TProbe, bool, &TProbe::GetFlag, &TProbe::SetFlag>("InheritedExtra", nullptr, TPropertyRole::PersistentValue);
	const TClassDescriptor Parent(ParentId, &TProbe::StaticClass(), { InheritedExtra }, {}, TClassConstruction::Abstract, {},
		{ Group("Tuple", Original), Group("Independent", Target) });
	const TClassIdentity ChildId("Extended", &ParentId);
	const std::array<std::string_view, 3> Members{ "Small", "Flag", "Extra" };
	const auto Property = [](TPropertyRole Role)
	{
		return MakeProperty<TProbe, bool, &TProbe::GetFlag, &TProbe::SetFlag>("Extra", nullptr, Role);
	};
	const auto Extend =
		[&](std::initializer_list<std::string_view> Names, TPropertyDescriptor Extra, bool Overlap = false, std::string_view From = "Tuple")
	{
		std::vector<TPropertyGroupDescriptor> Groups{ Group("ExtendedTuple", { Names.begin(), Names.size() }) };
		if (Overlap)
			Groups.push_back(Group("Other", Appended));
		const std::array Replacements{ TPropertyGroupReplacement{ From, "ExtendedTuple" } };
		return TClassDescriptor(ChildId, &Parent, { std::move(Extra) }, {}, TClassConstruction::Abstract, {}, std::move(Groups), {}, nullptr, nullptr,
			nullptr, {}, {}, Replacements);
	};
	const auto Extra = Property(TPropertyRole::PersistentValue);
	const auto Good = Extend({ "Small", "Flag", "Extra" }, Extra);
	CHECK(Good.GetEffectiveGroups().size() == 2);
	CHECK(Good.GetEffectiveGroups()[0] == &Good.GetDeclaredGroups()[0]);
	CHECK(std::ranges::equal(Good.GetEffectiveGroups()[0]->GetMembers(), Members));
	CHECK(Good.GetEffectiveGroups()[1] == &Parent.GetDeclaredGroups()[1]);
	CHECK(Parent.GetEffectiveGroups()[0] == &Parent.GetDeclaredGroups()[0]);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Extend({ "Flag", "Extra" }, Extra);
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Extend({ "Flag", "Small", "Extra" }, Extra);
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Extend({ "Small", "Flag" }, Extra);
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Extend({ "Small", "Flag", "Extra" }, Property(TPropertyRole::RuntimeOnly));
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Extend(
				{ "Small", "Flag", "Extra" }, MakeReadOnlyProperty<TProbe, bool, &TProbe::GetFlag>("Extra", nullptr, TPropertyRole::PersistentValue));
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Extend({ "Small", "Flag", "InheritedExtra" }, Extra);
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Extend({ "Small", "Flag", "Extra" }, Extra, true);
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Extend({ "Small", "Flag", "Extra" }, Extra, false, "Unknown");
		}));
}

void GroupReplacement()
{
	GroupExtension();
	TClassRegistry Registry;
	RegisterWindowsClasses(Registry);
	unsigned Audited = 0;
	for (std::size_t I = 0; I < Registry.GetClassCount(); ++I)
	{
		const auto& Type = Registry.GetClass(I);
		std::vector<const TPropertyGroupDescriptor*> Expected;
		for (const auto& Group : Type.GetDeclaredGroups())
			Expected.push_back(&Group);
		if (auto* Base = Type.GetBase())
		{
			for (const auto* Group : Base->GetEffectiveGroups())
			{
				const auto Overridden = [&](const std::string& Member)
				{
					if (!Type.FindProperty(Member))
						return true;
					return std::ranges::any_of(Type.GetDeclaredGroups(),
						[&](const auto& Own)
						{
							const auto Members = Own.GetMembers();
							return std::ranges::find(Members, Member) != Members.end();
						});
				};
				if (!std::ranges::any_of(Group->GetMembers(), Overridden))
					Expected.push_back(Group);
			}
		}
		CHECK(std::ranges::equal(Type.GetEffectiveGroups(), Expected));
		++Audited;
	}
	const std::array<std::string_view, 2> Members{ "Small", "Flag" };
	const std::array BaseGroups{ TPropertyGroupDescriptor(
		"Tuple", Members, [](std::span<const TPropertyValue>) {}, [](TComponent&, std::span<const TPropertyValue>) {}, [](TComponent&) {}) };
	const Dcl::TClassIdentity Base_Identity("GroupReplacementBase", &TProbe::StaticIdentity());
	const TClassDescriptor Base(
		Base_Identity, &TProbe::StaticClass(), {}, {}, Dcl::TClassConstruction::Abstract, {}, std::vector(BaseGroups.begin(), BaseGroups.end()));
	const std::array<std::string_view, 1> Retained{ "Flag" }, Withheld{ "Small" };
	const std::array OwnGroups{ TPropertyGroupDescriptor(
		"RetainedTuple", Retained, [](std::span<const TPropertyValue>) {}, [](TComponent&, std::span<const TPropertyValue>) {}, [](TComponent&) {}) };
	const std::array Replacement{ TPropertyGroupReplacement{ "Tuple", "RetainedTuple" } };
	const Dcl::TClassIdentity Good_Identity("ReplacedGroup", &Base.GetIdentity());
	const TClassDescriptor Good(Good_Identity, &Base, {}, {}, Dcl::TClassConstruction::Abstract, {}, std::vector(OwnGroups.begin(), OwnGroups.end()),
		{}, nullptr, nullptr, nullptr, Withheld, {}, Replacement);
	CHECK(Good.GetEffectiveGroups().size() == 1 && Good.GetDeclaredGroups().size() == 1 &&
		Good.GetEffectiveGroups()[0] == &Good.GetDeclaredGroups()[0] && Good.GetEffectiveGroups()[0] != &OwnGroups[0] && !Good.FindProperty("Small"));
	CHECK(std::get<bool>(Good.PreparePersistentValues().Get("Flag")));
	const auto Refuse = [&](std::span<const std::string_view> Names, std::span<const TPropertyGroupReplacement> Replacements)
	{
		const Dcl::TClassIdentity Bad_Identity("InvalidGroupReplacement", &Base.GetIdentity());
		TClassDescriptor Bad(Bad_Identity, &Base, {}, {}, Dcl::TClassConstruction::Abstract, {}, std::vector(OwnGroups.begin(), OwnGroups.end()), {},
			nullptr, nullptr, nullptr, Names, {}, Replacements);
	};
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Refuse(Withheld, {});
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Refuse({}, Replacement);
		}));
	const std::array Unknown{ TPropertyGroupReplacement{ "Unknown", "RetainedTuple" } }, Foreign{ TPropertyGroupReplacement{ "Tuple", "Unknown" } };
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Refuse(Withheld, Unknown);
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Refuse(Withheld, Foreign);
		}));
	const std::array Duplicate{ Replacement[0], Replacement[0] };
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Refuse(Withheld, Duplicate);
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			const Dcl::TClassIdentity Bad_Identity("ReReplacement", &Good.GetIdentity());
			TClassDescriptor Bad(Bad_Identity, &Good, {}, {}, Dcl::TClassConstruction::Abstract, {}, std::vector(OwnGroups.begin(), OwnGroups.end()),
				{}, nullptr, nullptr, nullptr, {}, {}, Replacement);
		}));
	const std::array WrongGroups{ TPropertyGroupDescriptor(
		"RetainedTuple", Members, [](std::span<const TPropertyValue>) {}, [](TComponent&, std::span<const TPropertyValue>) {}, [](TComponent&) {}) };
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			const Dcl::TClassIdentity Bad_Identity("ExtraReplacementMember", &Base.GetIdentity());
			TClassDescriptor Bad(Bad_Identity, &Base, {}, {}, Dcl::TClassConstruction::Abstract, {},
				std::vector(WrongGroups.begin(), WrongGroups.end()), {}, nullptr, nullptr, nullptr, Withheld, {}, Replacement);
		}));
	const std::array Removal{ TPropertyGroupReplacement{ "Tuple", std::nullopt } };
	const Dcl::TClassIdentity Removed_Identity("RemovedGroup", &Base.GetIdentity());
	const TClassDescriptor Removed(
		Removed_Identity, &Base, {}, {}, Dcl::TClassConstruction::Abstract, {}, {}, {}, nullptr, nullptr, nullptr, Members, {}, Removal);
	CHECK(Removed.GetEffectiveGroups().empty() && !Removed.FindProperty("Small") && !Removed.FindProperty("Flag"));
	const auto Remove =
		[&](const TClassDescriptor& Parent, std::span<const std::string_view> Names, std::span<const TPropertyGroupReplacement> Changes)
	{
		const Dcl::TClassIdentity Bad_Identity("InvalidGroupRemoval", &Parent.GetIdentity());
		TClassDescriptor Bad(
			Bad_Identity, &Parent, {}, {}, Dcl::TClassConstruction::Abstract, {}, {}, {}, nullptr, nullptr, nullptr, Names, {}, Changes);
	};
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Remove(Base, Withheld, Removal);
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Remove(Base, {}, Removal);
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Remove(Removed, {}, Removal);
		}));
	const std::array DuplicateRemoval{ Removal[0], Removal[0] };
	const std::array UnknownRemoval{ TPropertyGroupReplacement{ "Unknown", std::nullopt } };
	const std::array EmptyReplacement{ TPropertyGroupReplacement{ "Tuple", std::string_view{} } };
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Remove(Base, Members, DuplicateRemoval);
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Remove(Base, Members, UnknownRemoval);
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Remove(Base, Members, EmptyReplacement);
		}));
	const std::array<std::string_view, 1> TargetMember{ "Target" };
	const std::array ShadowGroup{ TPropertyGroupDescriptor(
		"Tuple", TargetMember, [](std::span<const TPropertyValue>) {}, [](TComponent&, std::span<const TPropertyValue>) {}, [](TComponent&) {}) };
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			const Dcl::TClassIdentity Bad_Identity("RemovedGroupShadow", &Base.GetIdentity());
			TClassDescriptor Bad(Bad_Identity, &Base, {}, {}, Dcl::TClassConstruction::Abstract, {},
				std::vector(ShadowGroup.begin(), ShadowGroup.end()), {}, nullptr, nullptr, nullptr, Members, {}, Removal);
		}));
	const std::array<std::string_view, 1> SmallMember{ "Small" };
	const std::array SeparateGroups{ TPropertyGroupDescriptor(
										 "SmallGroup", SmallMember, [](std::span<const TPropertyValue>) {},
										 [](TComponent&, std::span<const TPropertyValue>) {}, [](TComponent&) {}),
		TPropertyGroupDescriptor(
			"FlagGroup", Retained, [](std::span<const TPropertyValue>) {}, [](TComponent&, std::span<const TPropertyValue>) {}, [](TComponent&) {}) };
	const Dcl::TClassIdentity Separate_Identity("SeparateRemovalBase", &TProbe::StaticIdentity());
	const TClassDescriptor Separate(Separate_Identity, &TProbe::StaticClass(), {}, {}, Dcl::TClassConstruction::Abstract, {},
		std::vector(SeparateGroups.begin(), SeparateGroups.end()));
	const std::array BothRemovals{ TPropertyGroupReplacement{ "SmallGroup", std::nullopt }, TPropertyGroupReplacement{ "FlagGroup", std::nullopt } };
	const Dcl::TClassIdentity BothRemoved_Identity("SeparateRemovedGroups", &Separate.GetIdentity());
	const TClassDescriptor BothRemoved(
		BothRemoved_Identity, &Separate, {}, {}, Dcl::TClassConstruction::Abstract, {}, {}, {}, nullptr, nullptr, nullptr, Members, {}, BothRemovals);
	CHECK(BothRemoved.GetEffectiveGroups().empty());
	const auto& Combo = TComboBox::StaticClass();
	CHECK(!Combo.FindProperty("Height") && !Combo.FindProperty("MinHeight"));
	const auto Defaults = Combo.PreparePersistentValues();
	for (const auto Key : { "Height", "MinHeight" })
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				Combo.PreparePersistentPatch(Defaults.GetValues(), std::array{ TPropertyAssignment{ Key, std::int64_t{ 24 } } });
			}));
	TUiContext Ui;
	auto C = MakeComponent<TComboBox>(TConstructionContext(Ui));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			C->SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 80, 340 });
		}));
	const auto Patched = Combo.PreparePersistentPatch(Defaults.GetValues(),
		std::array{ TPropertyAssignment{ "Geometry", Dcl::TControlGeometry{ Dcl::TChildGeometry{ { 12, 14 }, 180, std::nullopt } } } });
	Patched.Apply(*C);
	CHECK(C->GetGeometry() == Dcl::TControlGeometry(Dcl::TChildGeometry{ { 12, 14 }, 180, std::nullopt }));
	std::printf(
		"7K_GROUPS unchanged_descriptors=%u derived_first=1 explicit_replacement=1 negative_contracts=1 combo_atomic_intrinsic_height=1\n", Audited);
}

void PageMetadata()
{
	const auto& Pages = TPageControl::StaticClass();
	const auto& Sheet = TTabSheet::StaticClass();
	CHECK(Pages.CanConstruct() && Sheet.CanConstruct());
	CHECK(Pages.FindProperty("Font") == TControl::StaticClass().FindProperty("Font") &&
		Sheet.FindProperty("Font") == TControl::StaticClass().FindProperty("Font"));
	CHECK(!Pages.FindProperty("Caption") && !Pages.FindDefault("Caption"));
	for (const auto* Type : { &Pages, &Sheet })
	{
		const auto Groups = Type->GetEffectiveGroups();
		CHECK(std::ranges::any_of(Groups,
			[](const auto* G)
			{
				return G->GetName() == "Accessibility";
			}));
		CHECK(std::ranges::any_of(Groups,
			[](const auto* G)
			{
				return G->GetName() == "HintVisibility";
			}));
	}
	CHECK(Sheet.GetEffectiveGroups()[0]->GetName() == "SheetCaption" && Sheet.GetEffectiveGroups()[0]->GetMembers().size() == 1 &&
		Sheet.GetEffectiveGroups()[0]->GetMembers()[0] == "Caption" && Sheet.GetEffectiveGroups()[0]->HasPreparedWrite());
	for (const auto Key : { "Geometry", "Left", "Top", "Width", "Height", "Visible", "Align", "LayoutOrder" })
		CHECK(!Sheet.FindProperty(Key) && !Sheet.FindDefault(Key));
	CHECK(Pages.GetLayoutCapabilities() == (TLayoutCapabilities{ 63, true, true, true }));
	CHECK(Sheet.GetLayoutCapabilities() == (TLayoutCapabilities{ 0, false, true, true }));
	const auto P = Pages.PreparePersistentValues(), S = Sheet.PreparePersistentValues();
	CHECK(std::get<TInsets>(P.Get("Padding")) == std::get<TInsets>(S.Get("Padding")));
	for (const auto Key : { "Geometry", "Left", "Top", "Width", "Height", "Visible" })
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				Sheet.PreparePersistentPatch(S.GetValues(), std::array{ TPropertyAssignment{ Key, std::int64_t{ 10 } } });
			}));
	CHECK(Pages.FindEvent("OnPageChange") && !Sheet.FindEvent("OnPageChange"));
	Sheet.ValidateOwner(Pages);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Sheet.ValidateOwner(TForm::StaticClass());
		}));
	TClassRegistry Registry;
	RegisterWindowsClasses(Registry);
	CHECK(Registry.Find("TCustomControl") == Sheet.GetBase() && Registry.Find("TPageControl") == &Pages && Registry.Find("TTabSheet") == &Sheet);
	std::printf("7L_METADATA real_factories=2 page_caption_withheld=1 sheet_geometry_visibility_withheld=1 managed_geometry=1 minima_only_sheet=1\n");
}
