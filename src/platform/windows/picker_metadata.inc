namespace Detail
{
	TPaletteOptions PaletteOptions(std::span<const TPropertyValue> V)
	{
		return { std::get<bool>(V[0]), std::get<bool>(V[1]), std::get<bool>(V[2]), std::get<bool>(V[3]), std::get<TStringList>(V[4]),
			std::get<TColorValue>(V[5]) };
	}

	struct TPickerAccess::TPaletteWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TCustomColorList> Target;
		TPaletteOptions Before, After;
		std::vector<TPaletteEntry> Rows;

		TPaletteWrite(TCustomColorList& C, std::span<const TPropertyValue> V)
			: Target(C)
			, Before(C.State_->Options)
			, After(PaletteOptions(V))
			, Rows(PaletteEntries(After, C.State_->LastCustom))
		{
		}

		bool IsCurrent() const override
		{
			return Target && Target.Get()->State_->Options == Before;
		}

		void Publish() noexcept override
		{
			auto& S = *Target.Get()->State_;
			std::swap(S.Options, After);
			S.Rows.swap(Rows);
		}

		void Complete() override
		{
			if (Target)
				Project(*Target.Get());
		}
	};

	struct TPickerAccess::TItemsWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TComboBoxEx> Target;
		TComboExItems Before, After;
		int Old, Index;

		TItemsWrite(TComboBoxEx& C, std::span<const TPropertyValue> V)
			: Target(C)
			, Before(C.GetItems())
			, After(std::get<TComboExItems>(V[0]))
			, Old(C.GetItemIndex())
			, Index(CheckedIntegerCast<int>(std::get<std::int64_t>(V[1])))
		{
			ValidateComboRows(After, Index, C.GetImages().Get());
		}

		bool IsCurrent() const override
		{
			return Target && Target.Get()->GetItems() == Before && Target.Get()->GetItemIndex() == Old;
		}

		void Publish() noexcept override
		{
			Target.Get()->State_->Items = After;
			Target.Get()->State_->Index = Index;
		}

		void Complete() override
		{
			if (Target)
				Project(*Target.Get());
		}
	};

	struct TPickerAccess::TStyleWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TComboBoxEx> Target;
		TComboBoxStyle Before, After;

		TStyleWrite(TComboBoxEx& C, std::span<const TPropertyValue> V)
			: Target(C)
			, Before(C.GetStyle())
			, After(static_cast<TComboBoxStyle>(std::get<std::int64_t>(V[0])))
		{
		}

		bool IsCurrent() const override
		{
			return Target && Before == Target.Get()->GetStyle();
		}

		void Publish() noexcept override
		{
			Target.Get()->State_->Style = After;
		}

		void Complete() override
		{
			if (Target && Before != After && Target.Get()->HandleAllocated())
				Target.Get()->RecreateHandle();
		}
	};

	struct TPickerAccess::TImagesWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TComboBoxEx> Target;
		TComponentRef<TImageList> Before, After;
		TImageMembershipWrite Membership;

		TImagesWrite(TComboBoxEx& C, std::span<const TPropertyValue> V)
			: Target(C)
			, Before(C.GetImages())
			, After(ButtonImageSource(V[0]))
		{
			if (After)
			{
				C.CheckRelationship(*After.Get());
				if (C.GetMode() != After.Get()->GetMode())
					throw std::invalid_argument("Image combo and image list require matching modes.");
			}
			ValidateComboRows(C.GetItems(), C.GetItemIndex(), After.Get());
			Membership.Bind(Target, std::array{ Before }, std::array{ After });
		}

		bool IsCurrent() const override
		{
			return Target && Before.GetIdentity() == Target.Get()->GetImages().GetIdentity() && (!After.GetIdentity() || After) &&
				Membership.Current();
		}

		void Publish() noexcept override
		{
			Membership.Publish();
			Target.Get()->State_->Images = After;
		}

		void Complete() override
		{
			if (Target)
				Project(*Target.Get());
		}
	};

	void ValidateComboGraph(const TComponentGraphNode& N, const TComponentGraphView& G)
	{
		const auto Source = N.GetReference("Images", "ComboImages");
		if (!Source)
			return;
		const auto Count = std::get<TImageCollection>(G.Find(*Source).GetValue("Images", "ComboImages")).GetCount();
		const auto Items = std::get<TComboExItems>(N.GetValue("Items", "ComboImages"));
		for (const auto& R : Items.GetValues())
			for (const auto Slot : { R.ImageIndex, R.SelectedImageIndex, R.OverlayImageIndex })
				if (Slot >= 0 && static_cast<std::size_t>(Slot) >= Count)
					throw TComponentGraphError(TComponentGraphErrorKind::Property, N.Id, "Items", "Combo image exceeds source count.");
	}
} // namespace Detail

const TClassIdentity& TCustomColorList::StaticIdentity()
{
	static const TClassIdentity Id("TCustomColorList", &TWinControl::StaticIdentity(),
		[]
		{
			auto Traits = TWinControl::StaticIdentity().GetTraits();
			Traits.Layout = { 63, true, true, true, false };
			Traits.TabStop = true;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 150, 24 };
			Traits.InputEvents |= Dcl::Detail::InputClick | Dcl::Detail::InputDoubleClick | Dcl::Detail::InputMouseDown | Dcl::Detail::InputMouseUp |
				Dcl::Detail::InputMouseMove | Dcl::Detail::InputMouseEnter | Dcl::Detail::InputMouseLeave | Dcl::Detail::InputEnter |
				Dcl::Detail::InputExit | Dcl::Detail::InputKeyDown | Dcl::Detail::InputKeyPress | Dcl::Detail::InputKeyUp;

			return Traits;
		}());
	return Id;
}

const TClassIdentity& TColorBox::StaticIdentity()
{
	static const TClassIdentity Id("TColorBox", &TCustomColorList::StaticIdentity(),
		[]
		{
			auto Traits = TCustomColorList::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;

			return Traits;
		}());
	return Id;
}

const TClassIdentity& TColorBox::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TColorBox::StaticClass()
{
	static const TClassDescriptor Type(StaticIdentity(), &TCustomColorList::StaticClass(),
		{
			Detail::ComboOption<TColorBox, &TColorBox::GetDropDownWidth, &TColorBox::SetDropDownWidth, &TColorBox::DropDownWidth_,
				&TColorBox::ProjectDropDownWidth, 0, 32767>("DropDownWidth", L"Minimum list width in 96 dpi units. Zero follows the field width."),
			Detail::ComboOption<TColorBox, &TColorBox::GetDropDownCount, &TColorBox::SetDropDownCount, &TColorBox::DropDownCount_,
				&TColorBox::ProjectDropDownCount, 1, 4096>("DropDownCount", L"Requested number of visible list rows."),
		},
		{ MakeEvent<TColorBox, &TColorBox::GetOnDropDown>("OnDropDown", L"Before the list opens. The handler can populate its rows.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TColorBox, &TColorBox::GetOnCloseUp>(
				"OnCloseUp", L"After the list closes. Accepted is true when the user confirmed the choice.")
				.WithCategory(TPropertyCategory::Behavior) },
		TClassConstruction::Concrete,
		{
			{ "DropDownWidth", std::int64_t{ 0 } },
			{ "DropDownCount", std::int64_t{ 8 } },
		});
	return Type;
}

const TClassIdentity& TColorListBox::StaticIdentity()
{
	static const TClassIdentity Id("TColorListBox", &TCustomColorList::StaticIdentity(),
		[]
		{
			auto Traits = TCustomColorList::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 150, 110 };

			return Traits;
		}());
	return Id;
}

const TClassIdentity& TColorListBox::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TColorListBox::StaticClass()
{
	static const TClassDescriptor Type(StaticIdentity(), &TCustomColorList::StaticClass(), {}, {}, TClassConstruction::Concrete,
		{ { "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 150, 110 } } } });
	return Type;
}

const TClassIdentity& TComboBoxEx::StaticIdentity()
{
	static const TClassIdentity Id("TComboBoxEx", &TWinControl::StaticIdentity(),
		[]
		{
			auto Traits = TWinControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Layout = { 63, true, true, true, false };
			Traits.TabStop = true;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 160, 24 };
			Traits.InputEvents |= Dcl::Detail::InputClick | Dcl::Detail::InputDoubleClick | Dcl::Detail::InputMouseDown | Dcl::Detail::InputMouseUp |
				Dcl::Detail::InputMouseMove | Dcl::Detail::InputMouseEnter | Dcl::Detail::InputMouseLeave | Dcl::Detail::InputEnter |
				Dcl::Detail::InputExit | Dcl::Detail::InputKeyDown | Dcl::Detail::InputKeyPress | Dcl::Detail::InputKeyUp;
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TComboBoxEx::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TCustomColorList::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TCustomColorList;
		using namespace Detail;
		constexpr auto P = TPropertyRole::PersistentValue;
		const std::array Own{ MakeProperty<C, bool, &C::GetStandardColors, &C::SetStandardColors>(
								  "StandardColors", nullptr, P, nullptr, L"Show the standard palette.")
								  .WithCategory(TPropertyCategory::Behavior),
			MakeProperty<C, bool, &C::GetExtendedColors, &C::SetExtendedColors>("ExtendedColors", nullptr, P, nullptr, L"Include extended colors.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<C, bool, &C::GetSystemColors, &C::SetSystemColors>("SystemColors", nullptr, P, nullptr, L"Include system color roles.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<C, bool, &C::GetShowCustomColor, &C::SetShowCustomColor>(
				"ShowCustomColor", nullptr, P, nullptr, L"Offer the custom color dialog.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<C, TStringList, &C::GetCustomColors, &C::SetCustomColors>(
				"CustomColors", nullptr, P, nullptr, L"Named palette additions in Name=#RRGGBB form.")
				.WithCategory(TPropertyCategory::Behavior)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::StringList)),
			MakeProperty<C, TColorValue, &C::GetSelected, &C::SetSelected>("Selected", nullptr, P, nullptr, L"Selected RGB color or system role.")
				.WithCategory(TPropertyCategory::Behavior)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Color)) };
		const std::array<TPropertyAssignment, 8> OwnDefaults{ { { "TabStop", true }, { "StandardColors", true }, { "ExtendedColors", true },
			{ "SystemColors", true }, { "ShowCustomColor", false }, { "CustomColors", TStringList{} }, { "Selected", TColorValue{ TRgbColor{} } },
			{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 150, 24 } } } } };
		const std::array<std::string_view, 6> Members{ "StandardColors", "ExtendedColors", "SystemColors", "ShowCustomColor", "CustomColors",
			"Selected" };
		const std::array<std::string_view, 1> Withheld{ "Caption" };
		const auto Props = WithLayoutProperties<63>(Own);
		const auto Defaults = WithLayoutDefaults<63>(OwnDefaults);
		return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), { Props.begin(), Props.end() },
			ControlInputEvents<C,
				InputClick | InputDoubleClick | InputMouseDown | InputMouseUp | InputMouseMove | InputMouseEnter | InputMouseLeave | InputEnter |
					InputExit | InputKeyDown | InputKeyUp | InputKeyPress>(std::array{
				MakeEvent<C, &C::GetOnChange>("OnChange", L"After the selected color changes.").WithCategory(TPropertyCategory::Behavior) }),
			TClassConstruction::Abstract, { Defaults.begin(), Defaults.end() },
			{ PreparedControlGroup<TPickerAccess::TPaletteWrite, C>("Palette", Members,
				[](std::span<const TPropertyValue> V)
				{
					const auto O = PaletteOptions(V);
					ValidateColorValue(O.Selected);
					(void)PaletteEntries(O, {});
				}) },
			{}, nullptr, nullptr, nullptr, Withheld, OrdinaryLayout);
	}();
	return Type;
}

const TClassDescriptor& TComboBoxEx::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using namespace Detail;
		using C = TComboBoxEx;
		using A = TPickerAccess;
		constexpr auto P = TPropertyRole::PersistentValue;
		const auto Receiver = +[](TComponent& Cmp)
		{
			(void)DescriptorReceiver<C>(Cmp);
		};
		const auto Prepare = []<class W>()
		{
			return +[](TComponent& Cmp, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				return std::make_unique<W>(DescriptorReceiver<C>(Cmp), V);
			};
		};
		const std::array Choices{ TPropertyChoice{ std::int64_t{ 0 }, L"DropDownList" }, TPropertyChoice{ std::int64_t{ 1 }, L"DropDown" } };
		const std::array Own{ Detail::ComboOption<TComboBoxEx, &TComboBoxEx::GetDropDownWidth, &TComboBoxEx::SetDropDownWidth,
								  &TComboBoxEx::DropDownWidth_, &TComboBoxEx::ProjectDropDownWidth, 0, 32767>(
								  "DropDownWidth", L"Minimum list width in 96 dpi units. Zero follows the field width."),
			Detail::ComboOption<TComboBoxEx, &TComboBoxEx::GetDropDownCount, &TComboBoxEx::SetDropDownCount, &TComboBoxEx::DropDownCount_,
				&TComboBoxEx::ProjectDropDownCount, 1, 4096>("DropDownCount", L"Requested number of visible list rows."),
			Detail::ComboOption<TComboBoxEx, &TComboBoxEx::GetMaxLength, &TComboBoxEx::SetMaxLength, &TComboBoxEx::MaxLength_,
				&TComboBoxEx::ProjectMaxLength, 0, INT_MAX>("MaxLength", L"Typing limit in UTF-16 units. Zero allows the native maximum."),
			MakeProperty<C, TComboExItems, &C::GetItems, &C::SetItems>(
				"Items", nullptr, P, nullptr, L"Captions, images and indentation for each item.")
				.WithCategory(TPropertyCategory::Data)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::ComboExItems)),
			MakeProperty<C, std::int64_t, &C::GetItemIndex, &C::SetItemIndex>(
				"ItemIndex", nullptr, P, nullptr, L"Selected row, or -1 for no selection.")
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"Style", TValueKind::Integer,
				[](const TComponent& O) -> TPropertyValue
				{
					return static_cast<std::int64_t>(DescriptorReceiver<C>(O).GetStyle());
				},
				[](TComponent& O, const TPropertyValue& V)
				{
					DescriptorReceiver<C>(O).SetStyle(static_cast<TComboBoxStyle>(std::get<std::int64_t>(V)));
				},
				nullptr, P, nullptr, nullptr, Receiver, L"Editable field or selection only.", Choices, TReferenceLoadPhase::References, nullptr,
				Prepare.template operator()<A::TStyleWrite>())
				.WithCategory(TPropertyCategory::Appearance),
			TPropertyDescriptor(
				"Images", TValueKind::ComponentReference,
				[](const TComponent& O) -> TPropertyValue
				{
					return TComponentRef<TComponent>(DescriptorReceiver<C>(O).GetImages());
				},
				[](TComponent& O, const TPropertyValue& V)
				{
					DescriptorReceiver<C>(O).SetImages(ButtonImageSource(V));
				},
				&TImageList::StaticIdentity(), P, nullptr, nullptr, Receiver, L"Image list used for the rows.", {}, TReferenceLoadPhase::References,
				nullptr, Prepare.template operator()<A::TImagesWrite>(), {}, TReferenceDeletion::Clear)
				.WithCategory(TPropertyCategory::Appearance) };
		const std::array<TPropertyAssignment, 9> OwnDefaults{ { { "DropDownWidth", std::int64_t{ 0 } }, { "DropDownCount", std::int64_t{ 8 } },
			{ "MaxLength", std::int64_t{ 0 } }, { "TabStop", true }, { "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 160, 24 } } },
			{ "Items", TComboExItems{} }, { "ItemIndex", std::int64_t{ -1 } }, { "Style", std::int64_t{ 1 } },
			{ "Images", TComponentRef<TComponent>{} } } };
		const auto Props = WithLayoutProperties<63>(Own);
		const auto Defaults = WithLayoutDefaults<63>(OwnDefaults);
		const std::array<std::string_view, 2> Members{ "Items", "ItemIndex" };
		return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), { Props.begin(), Props.end() },
			ControlInputEvents<C,
				InputClick | InputDoubleClick | InputMouseDown | InputMouseUp | InputMouseMove | InputMouseEnter | InputMouseLeave | InputEnter |
					InputExit | InputKeyDown | InputKeyUp | InputKeyPress>(std::array{
				MakeEvent<C, &C::GetOnDropDown>("OnDropDown", L"Before the list opens. The handler can populate its rows.")
					.WithCategory(TPropertyCategory::Behavior),
				MakeEvent<C, &C::GetOnCloseUp>("OnCloseUp", L"After the list closes. Accepted is true when the user confirmed the choice.")
					.WithCategory(TPropertyCategory::Behavior),
				MakeEvent<C, &C::GetOnEditChange>("OnEditChange", L"After editing text.").WithCategory(TPropertyCategory::Behavior),
				MakeEvent<C, &C::GetOnSelectionChange>("OnSelectionChange", L"After selecting a row.").WithCategory(TPropertyCategory::Behavior) }),
			TClassConstruction::Concrete, { Defaults.begin(), Defaults.end() },
			{ PreparedControlGroup<A::TItemsWrite, C>(
				"ComboSelection", Members,
				[](std::span<const TPropertyValue> V)
				{
					ValidateComboRows(std::get<TComboExItems>(V[0]), CheckedIntegerCast<int>(std::get<std::int64_t>(V[1])));
				},
				[](std::span<const TPropertyValue>, std::span<TPropertyValue> V, std::span<const std::string_view> Keys)
				{
					if (std::ranges::find(Keys, "ItemIndex") == Keys.end() &&
						std::get<std::int64_t>(V[1]) >= static_cast<std::int64_t>(std::get<TComboExItems>(V[0]).GetCount()))
						V[1] = std::int64_t{ -1 };
				},
				TPropertyGroupLoadPhase::AfterScalars) },
			{}, nullptr, nullptr, ValidateComboGraph, {}, OrdinaryLayout);
	}();
	return Type;
}

void TCompiledFormWrites::Palette(TCustomColorList& Control, bool StandardColors, bool ExtendedColors, bool SystemColors, bool ShowCustomColor,
	const TStringList& CustomColors, const TColorValue& Selected)
{
	using namespace Detail;
	const std::array<TPropertyValue, 6> Values{ StandardColors, ExtendedColors, SystemColors, ShowCustomColor, CustomColors, Selected };
	TPickerAccess::TPaletteWrite Write(Control, Values);
	Write.Publish();
	Write.Complete();
}

void TCompiledFormWrites::ComboSelection(TComboBoxEx& Control, const TComboExItems& Items, std::int64_t ItemIndex)
{
	using namespace Detail;
	const std::array<TPropertyValue, 2> Values{ Items, ItemIndex };
	TPickerAccess::TItemsWrite Write(Control, Values);
	Write.Publish();
	Write.Complete();
}
