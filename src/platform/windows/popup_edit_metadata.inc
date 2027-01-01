namespace
{
	constexpr unsigned PopupInput = Detail::InputClick | Detail::InputDoubleClick;

	TClassTraits PopupTraits()
	{
		auto T = TCustomPopupEdit::StaticIdentity().GetTraits();
		T.Construction = TClassConstruction::Concrete;
		return T;
	}

	void UpdatePopup(TComponent& O)
	{
		static_cast<TCustomPopupEdit&>(O).Invalidate();
	}

	template<class C, auto Member>
	std::unique_ptr<TPreparedPropertyWrite> PreparePopup(TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		auto& Target = Detail::DescriptorReceiver<C>(O);
		auto& Slot = Target.*Member;
		using T = std::remove_cvref_t<decltype(Slot)>;
		return std::make_unique<Detail::TPreparedStoredField<T, UpdatePopup>>(O, Slot, std::get<T>(V.front()));
	}

	void ValidatePopupText(const TPropertyValue& V)
	{
		CheckText(std::get<std::wstring>(V));
	}

	constexpr auto Stored = TPropertyRole::PersistentValue;
}

const TClassIdentity& TCustomPopupEdit::StaticIdentity()
{
	static const TClassIdentity Id("TCustomPopupEdit", &TCustomControl::StaticIdentity(),
		[]
		{
			auto T = TCustomControl::StaticIdentity().GetTraits();
			T.Construction = TClassConstruction::Abstract;
			T.Visual = { true, false, false, false, false };
			T.Layout = { 63, true, true, true, false };
			T.TabStop = true;
			T.InputEvents |= PopupInput;
			T.Geometry = FaceGeometry;
			return T;
		}());
	return Id;
}

const TClassIdentity& TCustomPopupEdit::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TCustomPopupEdit::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TCustomPopupEdit;
		const auto& L = GetCustomControlLayoutMetadata();
		auto Props = L.Properties;
		auto Defaults = L.Defaults;
		Props.push_back(MakeProperty<C, std::int64_t, &C::GetDropDownWidth, &C::SetDropDownWidth>(
			"DropDownWidth", nullptr, Stored,
			[](const TPropertyValue& V)
			{
				CheckWidth(std::get<std::int64_t>(V));
			},
			L"Minimum width in logical pixels, or zero to match the field.", {}, PreparePopup<C, &C::Width_>));
		Props.push_back(MakeProperty<C, bool, &C::GetReadOnly, &C::SetReadOnly>(
			"ReadOnly", nullptr, Stored, nullptr, L"Allow viewing the popup without changing its value.", {},
			+[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				auto& Owner = Detail::DescriptorReceiver<C>(O);
				return std::make_unique<Detail::TPreparedStoredField<bool, &C::ReadOnlyChanged>>(O, Owner.ReadOnly_, std::get<bool>(V.front()));
			}).WithCategory(TPropertyCategory::Behavior));
		Defaults.emplace_back("ReadOnly", false);
		Defaults.emplace_back("DropDownWidth", std::int64_t{ 0 });
		Defaults.emplace_back("TabStop", true);
		Defaults.emplace_back("Geometry", TControlGeometry{ FaceGeometry });
		const std::array OwnEvents{ MakeEvent<C, &C::GetOnChange>("OnChange", L"After a user changes the accepted value."),
			MakeEvent<C, &C::GetOnDropDown>("OnDropDown", L"Before the popup opens."),
			MakeEvent<C, &C::GetOnCloseUp>("OnCloseUp", L"After the popup closes, with its acceptance flag.") };
		return TClassDescriptor(StaticIdentity(), &TCustomControl::StaticClass(), std::move(Props),
			Detail::ControlInputEvents<C, PopupInput>(OwnEvents), TClassConstruction::Abstract, std::move(Defaults), {},
			TVisualCapabilities{ true, false, false }, nullptr, nullptr, nullptr, std::array<std::string_view, 1>{ "Caption" }, L.Capabilities);
	}();
	return Type;
}

const TClassIdentity& TCheckComboBox::StaticIdentity()
{
	static const TClassIdentity Id("TCheckComboBox", &TCustomPopupEdit::StaticIdentity(), PopupTraits());
	return Id;
}

const TClassIdentity& TCheckComboBox::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TCheckComboBox::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TCheckComboBox;
		const auto Presentation = Detail::CheckedItemsPresentation();
		const std::array<std::string_view, 3> Members{ "Items", "CheckedIndices", "DisabledIndices" };
		return TClassDescriptor(StaticIdentity(), &TCustomPopupEdit::StaticClass(),
			{ MakeProperty<C, TStringList, &C::GetItems, &C::SetItems>("Items", nullptr, Stored).WithPresentation(Presentation),
				MakeProperty<C, TIndexSet, &C::GetCheckedIndices, &C::SetCheckedIndices>("CheckedIndices", nullptr, Stored)
					.WithPresentation(Detail::CheckedIndicesPresentation()),
				MakeProperty<C, TIndexSet, &C::GetDisabledIndices, &C::SetDisabledIndices>("DisabledIndices", nullptr, Stored)
					.WithPresentation(Presentation) },
			{}, TClassConstruction::Concrete, { { "Items", TStringList{} }, { "CheckedIndices", TIndexSet{} }, { "DisabledIndices", TIndexSet{} } },
			{ TPropertyGroupDescriptor(
				"CheckComboData", Members,
				[](std::span<const TPropertyValue> V)
				{
					ValidateChecks(std::get<TStringList>(V[0]), std::get<TIndexSet>(V[1]), std::get<TIndexSet>(V[2]));
				},
				[](TComponent& O, std::span<const TPropertyValue> V)
				{
					Detail::DescriptorReceiver<C>(O).SetChecks(std::get<TStringList>(V[0]), std::get<TIndexSet>(V[1]), std::get<TIndexSet>(V[2]));
				},
				[](TComponent& O)
				{
					(void)Detail::DescriptorReceiver<C>(O);
				},
				[](std::span<const TPropertyValue> Old, std::span<TPropertyValue> V, std::span<const std::string_view> Supplied)
				{
					if (std::get<TStringList>(Old[0]) == std::get<TStringList>(V[0]))
						return;
					if (std::ranges::find(Supplied, "CheckedIndices") == Supplied.end())
						V[1] = TIndexSet{};
					if (std::ranges::find(Supplied, "DisabledIndices") == Supplied.end())
						V[2] = TIndexSet{};
				},
				TPropertyGroupLoadPhase::Ordinary,
				[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					TChecks Data{ std::get<TStringList>(V[0]), std::get<TIndexSet>(V[1]), std::get<TIndexSet>(V[2]) };
					return std::make_unique<Detail::TPreparedStoredField<TChecks, UpdatePopup>>(
						O, Detail::DescriptorReceiver<C>(O).Data_, std::move(Data));
				}) });
	}();
	return Type;
}

void TCompiledFormWrites::CheckComboData(TCheckComboBox& C, const TStringList& Items, const TIndexSet& Checks, const TIndexSet& Disabled)
{
	C.SetChecks(Items, Checks, Disabled);
}

const TClassIdentity& TLookupComboBox::StaticIdentity()
{
	static const TClassIdentity Id("TLookupComboBox", &TCustomPopupEdit::StaticIdentity(), PopupTraits());
	return Id;
}

const TClassIdentity& TLookupComboBox::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TLookupComboBox::StaticClass()
{
	using C = TLookupComboBox;
	static const TClassDescriptor Type(StaticIdentity(), &TCustomPopupEdit::StaticClass(),
		{ MakeProperty<C, std::wstring, &C::GetKeyValue, &C::SetKeyValue>(
			  "KeyValue", nullptr, Stored, ValidatePopupText, L"Key of the selected record.", {}, PreparePopup<C, &C::Key_>),
			MakeProperty<C, std::int64_t, &C::GetListFieldIndex, &C::SetListFieldIndex>(
				"ListFieldIndex", nullptr, Stored,
				[](const TPropertyValue& V)
				{
					CheckField(std::get<std::int64_t>(V));
				},
				L"Zero-based display column.", {}, PreparePopup<C, &C::Field_>) },
		{}, TClassConstruction::Concrete, { { "KeyValue", std::wstring{} }, { "ListFieldIndex", std::int64_t{ 0 } } });
	return Type;
}

const TClassIdentity& TPopupMemoEdit::StaticIdentity()
{
	static const TClassIdentity Id("TPopupMemoEdit", &TCustomPopupEdit::StaticIdentity(), PopupTraits());
	return Id;
}

const TClassIdentity& TPopupMemoEdit::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TPopupMemoEdit::StaticClass()
{
	using C = TPopupMemoEdit;
	static const TClassDescriptor Type(StaticIdentity(), &TCustomPopupEdit::StaticClass(),
		{ MakeProperty<C, std::wstring, &C::GetText, &C::SetText>(
			"Text", nullptr, Stored, ValidatePopupText, L"The complete multiline text.", {}, PreparePopup<C, &C::Text_>) },
		{}, TClassConstruction::Concrete, { { "Text", std::wstring{} } });
	return Type;
}
