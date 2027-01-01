const TClassIdentity& TCustomEditBox::StaticIdentity()
{
	static const TClassIdentity Identity("TCustomEditBox", &TWinControl::StaticIdentity(),
		[]
		{
			auto Traits = TWinControl::StaticIdentity().GetTraits();
			Traits.Layout = { 63, true, true, true, false };
			Traits.TabStop = true;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 140, 24 };
			Traits.InputEvents |= Dcl::Detail::InputClick | Dcl::Detail::InputDoubleClick | Dcl::Detail::InputMouseDown | Dcl::Detail::InputMouseUp |
				Dcl::Detail::InputMouseMove | Dcl::Detail::InputMouseEnter | Dcl::Detail::InputMouseLeave | Dcl::Detail::InputEnter |
				Dcl::Detail::InputExit | Dcl::Detail::InputKeyDown | Dcl::Detail::InputKeyPress | Dcl::Detail::InputKeyUp;
			return Traits;
		}());
	return Identity;
}

const TClassDescriptor& TCustomEditBox::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using W = Detail::TEditAccess::TWrite;
		constexpr auto P = TPropertyRole::PersistentValue;
		const std::array Own{ Detail::EditCaseProperty<TCustomEditBox, &TCustomEditBox::CharCase_, &TCustomEditBox::ProjectInput>(),
			MakeProperty<TCustomEditBox, std::int64_t, &TCustomEditBox::GetMaxLength, &TCustomEditBox::SetMaxLength>(
				"MaxLength", nullptr, P,
				[](const TPropertyValue& V)
				{
					Detail::ValidateEditLimit(static_cast<std::size_t>(std::get<std::int64_t>(V)));
				},
				L"Typing limit in UTF-16 units. Zero allows the native maximum. Existing text is preserved.", {},
				W::TField<TCustomEditBox, &TCustomEditBox::MaxLength_, std::int64_t>::Prepare)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TCustomEditBox, bool, &TCustomEditBox::GetReadOnly, &TCustomEditBox::SetReadOnly>(
				"ReadOnly", nullptr, P, nullptr, L"Prevent text entry.", {}, W::TField<TCustomEditBox, &TCustomEditBox::ReadOnly_, bool>::Prepare)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TCustomEditBox, std::wstring, &TCustomEditBox::GetTextHint, &TCustomEditBox::SetTextHint>(
				"TextHint", nullptr, P,
				[](const TPropertyValue& V)
				{
					Detail::TEditAccess::ValidateTextHint(std::get<std::wstring>(V));
				},
				L"Gray text shown while the field is empty.", {}, W::TField<TCustomEditBox, &TCustomEditBox::TextHint_, std::wstring>::Prepare)
				.WithCategory(TPropertyCategory::Appearance) };
		const std::array<TPropertyAssignment, 6> OwnDefaults{ { { "CharCase", std::int64_t{ 0 } }, { "MaxLength", std::int64_t{ 32767 } },
			{ "TabStop", true }, { "ReadOnly", false }, { "TextHint", std::wstring{} },
			{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 140, 24 } } } } };
		const auto Properties = Detail::WithLayoutProperties<63>(Own);
		const auto Defaults = Detail::WithLayoutDefaults<63>(OwnDefaults);
		const std::array<TEventDescriptor, 1> OwnEvents{
			MakeEvent<TCustomEditBox, &TCustomEditBox::GetOnChange>("OnChange", L"After the value changes.").WithCategory(TPropertyCategory::Behavior)
		};
		return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), { Properties.begin(), Properties.end() },
			Detail::ControlInputEvents<TCustomEditBox,
				Detail::InputClick | Detail::InputDoubleClick | Detail::InputMouseDown | Detail::InputMouseUp | Detail::InputMouseMove |
					Detail::InputMouseEnter | Detail::InputMouseLeave | Detail::InputEnter | Detail::InputExit | Detail::InputKeyDown |
					Detail::InputKeyUp | Detail::InputKeyPress>(OwnEvents),
			TClassConstruction::Abstract, { Defaults.begin(), Defaults.end() }, {}, {}, nullptr, nullptr, nullptr, {}, Detail::OrdinaryLayout);
	}();
	return Type;
}

const TClassIdentity& TMaskEdit::StaticIdentity()
{
	static const TClassIdentity Identity("TMaskEdit", &TCustomEditBox::StaticIdentity(),
		[]
		{
			auto Traits = TCustomEditBox::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			return Traits;
		}());
	return Identity;
}

const TClassDescriptor& TMaskEdit::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using W = Detail::TEditAccess::TWrite;
		constexpr auto P = TPropertyRole::PersistentValue;
		const std::array Own{ MakeProperty<TMaskEdit, std::wstring, &TMaskEdit::GetEditMask, &TMaskEdit::SetEditMask>(
			"EditMask", nullptr, P, nullptr, L"Input pattern, literal storage option and prompt.", {}, nullptr)
				.WithCategory(TPropertyCategory::Behavior) };
		const std::array<TPropertyAssignment, 1> OwnDefaults{ { { "EditMask", std::wstring{} } } };
		const std::array<std::string_view, 2> Members{ "EditMask", "Caption" };
		return TClassDescriptor(StaticIdentity(), &TCustomEditBox::StaticClass(), { Own.begin(), Own.end() }, {}, TClassConstruction::Concrete,
			{ OwnDefaults.begin(), OwnDefaults.end() }, { Detail::PreparedControlGroup<W::TMasked, TMaskEdit>("MaskText", Members, W::ValidateMask) },
			{}, nullptr, nullptr, nullptr, {}, {});
	}();
	return Type;
}

const TClassIdentity& TMaskEdit::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassIdentity& THotKey::StaticIdentity()
{
	static const TClassIdentity Identity("THotKey", &TWinControl::StaticIdentity(),
		[]
		{
			auto Traits = TWinControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Layout = { 63, true, true, true, false };
			Traits.TabStop = true;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 140, 24 };
			Traits.InputEvents |= Dcl::Detail::InputClick | Dcl::Detail::InputDoubleClick | Dcl::Detail::InputMouseDown | Dcl::Detail::InputMouseUp |
				Dcl::Detail::InputMouseMove | Dcl::Detail::InputMouseEnter | Dcl::Detail::InputMouseLeave | Dcl::Detail::InputEnter |
				Dcl::Detail::InputExit | Dcl::Detail::InputKeyDown | Dcl::Detail::InputKeyPress | Dcl::Detail::InputKeyUp;
			return Traits;
		}());
	return Identity;
}

const TClassDescriptor& THotKey::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using W = Detail::TEditAccess::TWrite;
		const std::array<std::string_view, 1> Withheld{ "Caption" };
		constexpr auto P = TPropertyRole::PersistentValue;
		const std::array Own{ MakeProperty<THotKey, std::wstring, &THotKey::GetHotKeyText, &THotKey::SetHotKeyText>(
								  "HotKey", nullptr, P,
								  [](const TPropertyValue& V)
								  {
									  (void)Detail::TEditAccess::ParseHotKey(std::get<std::wstring>(V));
								  },
								  L"Virtual key with Ctrl, Shift and Alt modifiers.", {}, W::PrepareHotKey)
								  .WithCompiledRead("Dcl::TCompiledFormReads::HotKey")
								  .WithCompiledWrite(TCompiledFormWrite::Operation)
								  .WithCategory(TPropertyCategory::Behavior),
			MakeProperty<THotKey, bool, &THotKey::GetReadOnly, &THotKey::SetReadOnly>("ReadOnly", nullptr, P, nullptr, L"Prevent shortcut entry.", {},
				W::TField<THotKey, &THotKey::ReadOnly_, bool, &THotKey::ReadOnlyChanged>::Prepare)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<THotKey, std::int64_t, &THotKey::GetInvalidKeys, &THotKey::SetInvalidKeys>(
				"InvalidKeys", nullptr, P,
				[](const TPropertyValue& V)
				{
					const auto n = std::get<std::int64_t>(V);
					if (n < 0 || n > 255)
						throw std::out_of_range("Invalid InvalidKeys.");
				},
				L"Combinations that require replacement modifiers.", {}, W::TField<THotKey, &THotKey::InvalidKeys_, std::int64_t>::Prepare)
				.WithCategory(TPropertyCategory::Behavior)
				.WithSetMembers({ "None", "Shift", "Ctrl", "Alt", "ShiftCtrl", "ShiftAlt", "CtrlAlt", "ShiftCtrlAlt" }),
			MakeProperty<THotKey, std::int64_t, &THotKey::GetModifiers, &THotKey::SetModifiers>(
				"Modifiers", nullptr, P,
				[](const TPropertyValue& V)
				{
					const auto n = std::get<std::int64_t>(V);
					if (n < 0 || n > 15)
						throw std::out_of_range("Invalid Modifiers.");
				},
				L"Replacement modifiers for invalid combinations.", {}, W::TField<THotKey, &THotKey::Modifiers_, std::int64_t>::Prepare)
				.WithCategory(TPropertyCategory::Behavior)
				.WithSetMembers({ "Shift", "Ctrl", "Alt", "Extended" }) };
		const std::array<TPropertyAssignment, 6> OwnDefaults{ { { "TabStop", true }, { "ReadOnly", false }, { "HotKey", std::wstring(L"Alt+A") },
			{ "InvalidKeys", std::int64_t{ HKCOMB_NONE | HKCOMB_S } }, { "Modifiers", std::int64_t{ HOTKEYF_ALT } },
			{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 140, 24 } } } } };
		const auto Properties = Detail::WithLayoutProperties<63>(Own);
		const auto Defaults = Detail::WithLayoutDefaults<63>(OwnDefaults);
		const std::array<TEventDescriptor, 1> OwnEvents{
			MakeEvent<THotKey, &THotKey::GetOnChange>("OnChange", L"After the value changes.").WithCategory(TPropertyCategory::Behavior)
		};
		return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), { Properties.begin(), Properties.end() },
			Detail::ControlInputEvents<THotKey,
				Detail::InputClick | Detail::InputDoubleClick | Detail::InputMouseDown | Detail::InputMouseUp | Detail::InputMouseMove |
					Detail::InputMouseEnter | Detail::InputMouseLeave | Detail::InputEnter | Detail::InputExit | Detail::InputKeyDown |
					Detail::InputKeyUp | Detail::InputKeyPress>(OwnEvents),
			TClassConstruction::Concrete, { Defaults.begin(), Defaults.end() }, {}, {}, nullptr, nullptr, nullptr, Withheld, Detail::OrdinaryLayout);
	}();
	return Type;
}

const TClassIdentity& THotKey::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassIdentity& TLabeledEdit::StaticIdentity()
{
	static const TClassIdentity Identity("TLabeledEdit", &TMaskEdit::StaticIdentity(),
		[]
		{
			auto Traits = TMaskEdit::StaticIdentity().GetTraits();
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 160, 48 };
			return Traits;
		}());
	return Identity;
}

const TClassDescriptor& TLabeledEdit::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using W = Detail::TEditAccess::TWrite;
		constexpr auto P = TPropertyRole::PersistentValue;
		const TPropertyChoice Positions[]{ { std::int64_t{ 0 }, L"Above" }, { std::int64_t{ 1 }, L"Below" }, { std::int64_t{ 2 }, L"Left" },
			{ std::int64_t{ 3 }, L"Right" } };
		const std::array Own{ MakeProperty<TLabeledEdit, std::wstring, &TLabeledEdit::GetLabelCaption, &TLabeledEdit::SetLabelCaption>(
								  "LabelCaption", nullptr, P,
								  [](const TPropertyValue& V)
								  {
									  TControl::ValidateCaption(std::get<std::wstring>(V));
								  },
								  L"Text beside the editor.", {}, W::TField<TLabeledEdit, &TLabeledEdit::LabelCaption_, std::wstring>::Prepare)
								  .WithCategory(TPropertyCategory::Appearance),
			TPropertyDescriptor(
				"LabelPosition", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TLabeledEdit>(C).GetLabelPosition());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<TLabeledEdit>(C).SetLabelPosition(static_cast<TLabelPosition>(std::get<std::int64_t>(V)));
				},
				nullptr, P,
				[](const TPropertyValue& V)
				{
					const auto n = std::get<std::int64_t>(V);
					if (n < 0 || n > 3)
						throw std::out_of_range("Invalid LabelPosition.");
				},
				nullptr,
				[](TComponent& C)
				{
					(void)Detail::DescriptorReceiver<TLabeledEdit>(C);
				},
				L"Side of the editor displaying the label.", Positions, TReferenceLoadPhase::References, nullptr,
				W::TField<TLabeledEdit, &TLabeledEdit::Position_, std::int64_t>::Prepare)
				.WithCategory(TPropertyCategory::Layout),
			MakeProperty<TLabeledEdit, std::int64_t, &TLabeledEdit::GetLabelSpacing, &TLabeledEdit::SetLabelSpacing>(
				"LabelSpacing", nullptr, P,
				[](const TPropertyValue& V)
				{
					const auto n = std::get<std::int64_t>(V);
					if (n < 0 || n > 32767)
						throw std::out_of_range("Invalid LabelSpacing.");
				},
				L"Gap between label and editor in logical pixels.", {}, W::TField<TLabeledEdit, &TLabeledEdit::Spacing_, std::int64_t>::Prepare)
				.WithCategory(TPropertyCategory::Layout) };
		const std::array<TPropertyAssignment, 4> OwnDefaults{ { { "LabelCaption", std::wstring(L"Label") }, { "LabelPosition", std::int64_t{ 0 } },
			{ "LabelSpacing", std::int64_t{ 3 } }, { "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 160, 48 } } } } };
		return TClassDescriptor(StaticIdentity(), &TMaskEdit::StaticClass(), { Own.begin(), Own.end() }, {}, TClassConstruction::Concrete,
			{ OwnDefaults.begin(), OwnDefaults.end() }, {}, {}, nullptr, nullptr, nullptr, {}, {});
	}();
	return Type;
}

const TClassIdentity& TLabeledEdit::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassIdentity& TPathEdit::StaticIdentity()
{
	static const TClassIdentity Identity("TPathEdit", &TCustomEditBox::StaticIdentity(),
		[]
		{
			auto Traits = TCustomEditBox::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			return Traits;
		}());
	return Identity;
}

const TClassDescriptor& TPathEdit::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using W = Detail::TEditAccess::TWrite;
		constexpr auto P = TPropertyRole::PersistentValue;
		const TPropertyChoice Kinds[]{ { std::int64_t{ 0 }, L"File" }, { std::int64_t{ 1 }, L"Folder" } };
		const TPropertyChoice Modes[]{ { std::int64_t{ 0 }, L"None" }, { std::int64_t{ 1 }, L"Suggest" }, { std::int64_t{ 2 }, L"Append" },
			{ std::int64_t{ 3 }, L"SuggestAppend" } };
		const auto Choice = []<auto Getter, auto Setter, auto Member>(
								std::string_view Name, std::wstring_view Description, std::span<const TPropertyChoice> Options)
		{
			using E = std::invoke_result_t<decltype(Getter), const TPathEdit&>;
			return TPropertyDescriptor(
				Name, TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>((Detail::DescriptorReceiver<TPathEdit>(C).*Getter)());
				},
				[](TComponent& C, const TPropertyValue& Value)
				{
					(Detail::DescriptorReceiver<TPathEdit>(C).*Setter)(static_cast<E>(std::get<std::int64_t>(Value)));
				},
				nullptr, TPropertyRole::PersistentValue,
				[](const TPropertyValue& V)
				{
					const auto Value = std::get<std::int64_t>(V);
					if (Value < 0 || Value > (std::same_as<E, TPathKind> ? 1 : 3))
						throw std::out_of_range("Invalid path edit option.");
				},
				nullptr,
				[](TComponent& C)
				{
					(void)Detail::DescriptorReceiver<TPathEdit>(C);
				},
				Description, Options, TReferenceLoadPhase::References, nullptr,
				W::TField<TPathEdit, Member, std::int64_t, &TPathEdit::UpdateCompletion>::Prepare)
				.WithCategory(TPropertyCategory::Behavior);
		};
		const std::array Own{ Choice.operator()<&TPathEdit::GetPathKind, &TPathEdit::SetPathKind, &TPathEdit::Kind_>(
								  "PathKind", L"Choose a file or a folder.", Kinds),
			Choice.operator()<&TPathEdit::GetAutoCompleteMode, &TPathEdit::SetAutoCompleteMode, &TPathEdit::Mode_>(
				"AutoCompleteMode", L"How Windows completes a path as you type.", Modes),
			MakeProperty<TPathEdit, std::wstring, &TPathEdit::GetDialogTitle, &TPathEdit::SetDialogTitle>(
				"DialogTitle", nullptr, P,
				[](const TPropertyValue& V)
				{
					TControl::ValidateCaption(std::get<std::wstring>(V));
				},
				L"Title of the browse dialog. Leave empty for the system title.", {},
				W::TField<TPathEdit, &TPathEdit::DialogTitle_, std::wstring>::Prepare)
				.WithCategory(TPropertyCategory::Appearance) };
		return TClassDescriptor(StaticIdentity(), &TCustomEditBox::StaticClass(), { Own.begin(), Own.end() }, {}, TClassConstruction::Concrete,
			{ { "PathKind", std::int64_t{ 0 } }, { "AutoCompleteMode", std::int64_t{ 1 } }, { "DialogTitle", std::wstring{} } }, {}, {}, nullptr,
			nullptr, nullptr, {}, {});
	}();
	return Type;
}

const TClassIdentity& TPathEdit::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassIdentity& TButtonedEdit::StaticIdentity()
{
	static const TClassIdentity Identity("TButtonedEdit", &TCustomEditBox::StaticIdentity(),
		[]
		{
			auto Traits = TCustomEditBox::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			return Traits;
		}());
	return Identity;
}

const TClassDescriptor& TButtonedEdit::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using W = Detail::TEditAccess::TWrite;
		constexpr auto P = TPropertyRole::PersistentValue;
		const std::array Own{ Detail::BoundImagesProperty<TButtonedEdit,&TButtonedEdit::PrepareImages>(),MakeProperty<TButtonedEdit,bool,&TButtonedEdit::GetLeftButtonEnabled,&TButtonedEdit::SetLeftButtonEnabled>("LeftButtonEnabled",nullptr,P,nullptr,L"Allow this button to be pressed.",{},W::TField<TButtonedEdit,&TButtonedEdit::LeftEnabled_,bool>::Prepare).WithCategory(TPropertyCategory::Behavior),
MakeProperty<TButtonedEdit,std::int64_t,&TButtonedEdit::GetLeftButtonImageIndex,&TButtonedEdit::SetLeftButtonImageIndex>("LeftButtonImageIndex",nullptr,P,[](const TPropertyValue& V){(void)Detail::ItemImageIndex(std::get<std::int64_t>(V));},L"Image index for this button, or -1 for its caption.",{},W::TField<TButtonedEdit,&TButtonedEdit::LeftImageIndex_,std::int64_t>::Prepare).WithCategory(TPropertyCategory::Appearance),
TPropertyDescriptor("LeftButtonDropDownMenu",TValueKind::ComponentReference,
 [](const TComponent& C)->TPropertyValue{return TComponentRef<TComponent>(Detail::DescriptorReceiver<TButtonedEdit>(C).GetLeftButtonDropDownMenu());},
 [](TComponent& C,const TPropertyValue& V){Detail::DescriptorReceiver<TButtonedEdit>(C).SetLeftButtonDropDownMenu(Detail::StoredReferenceValue<TContextMenu>(V));},
 &TContextMenu::StaticIdentity(), P, nullptr,nullptr, [](TComponent& C){ (void)Detail::DescriptorReceiver<TButtonedEdit>(C);},
 L"Menu opened instead of clicking this button.",{},TReferenceLoadPhase::References,nullptr,
 [](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)->std::unique_ptr<TPreparedPropertyWrite>{auto& Edit=Detail::DescriptorReceiver<TButtonedEdit>(C); return std::make_unique<Detail::TPopupAccess::TControlWrite>(Edit, Edit.Menus_[0],Detail::StoredReferenceValue<TContextMenu>(V.front()));},{},TReferenceDeletion::Clear).WithCategory(TPropertyCategory::Behavior),
MakeProperty<TButtonedEdit,bool,&TButtonedEdit::GetRightButtonEnabled,&TButtonedEdit::SetRightButtonEnabled>("RightButtonEnabled",nullptr,P,nullptr,L"Allow this button to be pressed.",{},W::TField<TButtonedEdit,&TButtonedEdit::RightEnabled_,bool>::Prepare).WithCategory(TPropertyCategory::Behavior),
MakeProperty<TButtonedEdit,std::int64_t,&TButtonedEdit::GetRightButtonImageIndex,&TButtonedEdit::SetRightButtonImageIndex>("RightButtonImageIndex",nullptr,P,[](const TPropertyValue& V){(void)Detail::ItemImageIndex(std::get<std::int64_t>(V));},L"Image index for this button, or -1 for its caption.",{},W::TField<TButtonedEdit,&TButtonedEdit::RightImageIndex_,std::int64_t>::Prepare).WithCategory(TPropertyCategory::Appearance),
TPropertyDescriptor("RightButtonDropDownMenu",TValueKind::ComponentReference,
 [](const TComponent& C)->TPropertyValue{return TComponentRef<TComponent>(Detail::DescriptorReceiver<TButtonedEdit>(C).GetRightButtonDropDownMenu());},
 [](TComponent& C,const TPropertyValue& V){Detail::DescriptorReceiver<TButtonedEdit>(C).SetRightButtonDropDownMenu(Detail::StoredReferenceValue<TContextMenu>(V));},
 &TContextMenu::StaticIdentity(), P, nullptr,nullptr, [](TComponent& C){ (void)Detail::DescriptorReceiver<TButtonedEdit>(C);},
 L"Menu opened instead of clicking this button.",{},TReferenceLoadPhase::References,nullptr,
 [](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)->std::unique_ptr<TPreparedPropertyWrite>{auto& Edit=Detail::DescriptorReceiver<TButtonedEdit>(C); return std::make_unique<Detail::TPopupAccess::TControlWrite>(Edit, Edit.Menus_[1],Detail::StoredReferenceValue<TContextMenu>(V.front()));},{},TReferenceDeletion::Clear).WithCategory(TPropertyCategory::Behavior),
MakeProperty<TButtonedEdit, bool, &TButtonedEdit::GetLeftButtonVisible, &TButtonedEdit::SetLeftButtonVisible>(
								  "LeftButtonVisible", nullptr, P, nullptr, L"Display this edit button.", {},
								  W::TField<TButtonedEdit, &TButtonedEdit::LeftVisible_, bool>::Prepare)
								  .WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TButtonedEdit, std::wstring, &TButtonedEdit::GetLeftButtonCaption, &TButtonedEdit::SetLeftButtonCaption>(
				"LeftButtonCaption", nullptr, P,
				[](const TPropertyValue& V)
				{
					TControl::ValidateCaption(std::get<std::wstring>(V));
				},
				L"Text on this edit button.", {}, W::TField<TButtonedEdit, &TButtonedEdit::LeftCaption_, std::wstring>::Prepare)
				.WithCategory(TPropertyCategory::Appearance),
			MakeProperty<TButtonedEdit, bool, &TButtonedEdit::GetRightButtonVisible, &TButtonedEdit::SetRightButtonVisible>("RightButtonVisible",
				nullptr, P, nullptr, L"Display this edit button.", {}, W::TField<TButtonedEdit, &TButtonedEdit::RightVisible_, bool>::Prepare)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TButtonedEdit, std::wstring, &TButtonedEdit::GetRightButtonCaption, &TButtonedEdit::SetRightButtonCaption>(
				"RightButtonCaption", nullptr, P,
				[](const TPropertyValue& V)
				{
					TControl::ValidateCaption(std::get<std::wstring>(V));
				},
				L"Text on this edit button.", {}, W::TField<TButtonedEdit, &TButtonedEdit::RightCaption_, std::wstring>::Prepare)
				.WithCategory(TPropertyCategory::Appearance) };
		const std::array<TPropertyAssignment, 11> OwnDefaults{ { { "Images", TComponentRef<TComponent>{} }, { "LeftButtonEnabled", true },
			{ "LeftButtonImageIndex", std::int64_t{ -1 } }, { "LeftButtonDropDownMenu", TComponentRef<TComponent>{} }, { "RightButtonEnabled", true },
			{ "RightButtonImageIndex", std::int64_t{ -1 } }, { "RightButtonDropDownMenu", TComponentRef<TComponent>{} },
			{ "LeftButtonVisible", false }, { "LeftButtonCaption", std::wstring(L"…") }, { "RightButtonVisible", false },
			{ "RightButtonCaption", std::wstring(L"…") } } };
		const std::array<TEventDescriptor, 2> OwnEvents{ MakeEvent<TButtonedEdit, &TButtonedEdit::GetOnLeftButtonClick>(
															 "OnLeftButtonClick", L"After the edit button is clicked.")
															 .WithCategory(TPropertyCategory::Action),
			MakeEvent<TButtonedEdit, &TButtonedEdit::GetOnRightButtonClick>("OnRightButtonClick", L"After the edit button is clicked.")
				.WithCategory(TPropertyCategory::Action) };
		return TClassDescriptor(StaticIdentity(), &TCustomEditBox::StaticClass(), { Own.begin(), Own.end() },
			std::vector(OwnEvents.begin(), OwnEvents.end()), TClassConstruction::Concrete, { OwnDefaults.begin(), OwnDefaults.end() }, {}, {},
			nullptr, nullptr, nullptr, {}, {});
	}();
	return Type;
}

const TClassIdentity& TButtonedEdit::GetClassIdentity() const
{
	return StaticIdentity();
}

namespace Detail
{
	template<auto Get, auto Set>
	TPropertyDescriptor DecimalProperty(std::string_view Name, std::wstring_view Description)
	{
		return TPropertyDescriptor(
			Name, TValueKind::Utf16String,
			[](const TComponent& C) -> TPropertyValue
			{
				return (DescriptorReceiver<TNumericUpDown>(C).*Get)().ToString();
			},
			[](TComponent& C, const TPropertyValue& V)
			{
				(DescriptorReceiver<TNumericUpDown>(C).*Set)(TDecimal::Parse(std::get<std::wstring>(V)));
			},
			nullptr, TPropertyRole::PersistentValue, nullptr, nullptr,
			[](TComponent& C)
			{
				(void)DescriptorReceiver<TNumericUpDown>(C);
			},
			Description)
			.WithCompiledRead("Get" + std::string(Name) + "().ToString")
			.WithWireFormat(TPropertyWireFormat::Decimal);
	}
} // namespace Detail

const TClassIdentity& TNumericUpDown::StaticIdentity()
{
	static const TClassIdentity Identity("TNumericUpDown", &TCustomEditBox::StaticIdentity(),
		[]
		{
			auto Traits = TCustomEditBox::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			return Traits;
		}());
	return Identity;
}

const TClassDescriptor& TNumericUpDown::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using W = Detail::TEditAccess::TWrite;
		const std::array<std::string_view, 1> Withheld{ "Caption" };
		constexpr auto P = TPropertyRole::PersistentValue;
		const std::array Own{ MakeProperty<TNumericUpDown, std::int64_t, &TNumericUpDown::GetDecimalPlaces, &TNumericUpDown::SetDecimalPlaces>(
								  "DecimalPlaces", nullptr, P,
								  [](const TPropertyValue& V)
								  {
									  const auto n = std::get<std::int64_t>(V);
									  if (n < 0 || n > 9)
										  throw std::out_of_range("Invalid DecimalPlaces.");
								  },
								  L"Number of fractional digits.", {}, nullptr)
								  .WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TNumericUpDown, bool, &TNumericUpDown::GetThousandsSeparator, &TNumericUpDown::SetThousandsSeparator>("ThousandsSeparator",
				nullptr, P, nullptr, L"Group integer digits using the user's number format.", {},
				W::TField<TNumericUpDown, &TNumericUpDown::ThousandsSeparator_, bool, &TNumericUpDown::RefreshText>::Prepare)
				.WithCategory(TPropertyCategory::Appearance),
			Detail::DecimalProperty<&TNumericUpDown::GetMinimum, &TNumericUpDown::SetMinimum>("Minimum", L"Lowest permitted value."),
			Detail::DecimalProperty<&TNumericUpDown::GetMaximum, &TNumericUpDown::SetMaximum>("Maximum", L"Highest permitted value."),
			Detail::DecimalProperty<&TNumericUpDown::GetIncrement, &TNumericUpDown::SetIncrement>("Increment", L"Amount added by one step."),
			Detail::DecimalProperty<&TNumericUpDown::GetValue, &TNumericUpDown::SetValue>("Value", L"Current decimal value.")
				.WithPresentation(Detail::IntegerRangePresentation("Minimum", "Maximum", "Increment")) };
		const std::array<TPropertyAssignment, 6> OwnDefaults{ { { "ThousandsSeparator", false }, { "DecimalPlaces", std::int64_t{ 0 } },
			{ "Minimum", std::wstring(L"0") }, { "Maximum", std::wstring(L"100") }, { "Increment", std::wstring(L"1") },
			{ "Value", std::wstring(L"0") } } };
		const std::array<std::string_view, 5> Members{ "DecimalPlaces", "Minimum", "Maximum", "Increment", "Value" };
		return TClassDescriptor(StaticIdentity(), &TCustomEditBox::StaticClass(), { Own.begin(), Own.end() },
			{ MakeEvent<TNumericUpDown, &TNumericUpDown::GetOnValueChanged>("OnValueChanged", L"After the numeric value changes.")
					.WithCategory(TPropertyCategory::Behavior) },
			TClassConstruction::Concrete, { OwnDefaults.begin(), OwnDefaults.end() },
			{ Detail::PreparedControlGroup<W::TDecimalWrite, TNumericUpDown>(
				"DecimalRange", Members,
				[](std::span<const TPropertyValue> V)
				{
					(void)W::TNumbers(V);
				},
				W::PatchNumbers) },
			{}, nullptr, nullptr, nullptr, Withheld, {});
	}();
	return Type;
}

const TClassIdentity& TNumericUpDown::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassIdentity& TDomainUpDown::StaticIdentity()
{
	static const TClassIdentity Identity("TDomainUpDown", &TCustomEditBox::StaticIdentity(),
		[]
		{
			auto Traits = TCustomEditBox::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			return Traits;
		}());
	return Identity;
}

const TClassDescriptor& TDomainUpDown::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using W = Detail::TEditAccess::TWrite;
		const std::array<std::string_view, 1> Withheld{ "Caption" };
		constexpr auto P = TPropertyRole::PersistentValue;
		const std::array Own{ MakeProperty<TDomainUpDown, TStringList, &TDomainUpDown::GetItems, &TDomainUpDown::SetItems>(
								  "Items", nullptr, P, nullptr, L"Ordered choices in the spin control.", {}, nullptr)
								  .WithCategory(TPropertyCategory::Data)
								  .WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::StringList)),
			MakeProperty<TDomainUpDown, std::int64_t, &TDomainUpDown::GetItemIndex, &TDomainUpDown::SetItemIndex>(
				"ItemIndex", nullptr, P, nullptr, L"Selected choice, or -1 for no selection.", {}, nullptr)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TDomainUpDown, bool, &TDomainUpDown::GetWrap, &TDomainUpDown::SetWrap>("Wrap", nullptr, P, nullptr,
				L"Cycle between the first and last choices.", {}, W::TField<TDomainUpDown, &TDomainUpDown::Wrap_, bool>::Prepare)
				.WithCategory(TPropertyCategory::Behavior) };
		const std::array<TPropertyAssignment, 3> OwnDefaults{ { { "Items", TStringList{} }, { "ItemIndex", std::int64_t{ -1 } },
			{ "Wrap", false } } };
		const std::array<std::string_view, 2> Members{ "Items", "ItemIndex" };
		return TClassDescriptor(StaticIdentity(), &TCustomEditBox::StaticClass(), { Own.begin(), Own.end() }, {}, TClassConstruction::Concrete,
			{ OwnDefaults.begin(), OwnDefaults.end() },
			{ Detail::PreparedControlGroup<W::TDomain, TDomainUpDown>("DomainSelection", Members, W::ValidateDomain,
				[](std::span<const TPropertyValue>, std::span<TPropertyValue> V, std::span<const std::string_view> Keys)
				{
					if (std::ranges::find(Keys, "ItemIndex") == Keys.end() &&
						std::get<std::int64_t>(V[1]) >= static_cast<std::int64_t>(std::get<TStringList>(V[0]).GetCount()))
						V[1] = std::int64_t{ -1 };
				}) },
			{}, nullptr, nullptr, nullptr, Withheld, {});
	}();
	return Type;
}

const TClassIdentity& TDomainUpDown::GetClassIdentity() const
{
	return StaticIdentity();
}

void TCompiledFormWrites::MaskText(TMaskEdit& Control, const std::wstring& EditMask, const std::wstring& Caption)
{
	using namespace Detail;
	const std::array<TPropertyValue, 2> Values{ EditMask, Caption };
	TEditAccess::TWrite::TMasked Write(Control, Values);
	Write.Publish();
	Write.Complete();
}

void TCompiledFormWrites::DecimalRange(TNumericUpDown& Control, std::int64_t DecimalPlaces, const std::wstring& Minimum, const std::wstring& Maximum,
	const std::wstring& Increment, const std::wstring& Value)
{
	using namespace Detail;
	const std::array<TPropertyValue, 5> Values{ DecimalPlaces, Minimum, Maximum, Increment, Value };
	TEditAccess::TWrite::TDecimalWrite Write(Control, Values);
	Write.Publish();
	Write.Complete();
}

void TCompiledFormWrites::DomainSelection(TDomainUpDown& Control, const TStringList& Items, std::int64_t ItemIndex)
{
	using namespace Detail;
	const std::array<TPropertyValue, 2> Values{ Items, ItemIndex };
	TEditAccess::TWrite::TDomain Write(Control, Values);
	Write.Publish();
	Write.Complete();
}

void TCompiledFormWrites::HotKey(THotKey& Control, const std::wstring& Value)
{
	Detail::TEditAccess::KeyText(Control, Value);
}

std::wstring TCompiledFormReads::HotKey(const THotKey& C)
{
	return C.GetHotKeyText();
}
