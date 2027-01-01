HWND TDateTimePicker::CreateWindowHandle(CREATESTRUCTW Params)
{
	Params.style |= Detail::TDatePickerAccess::Style(*this);
	return TWinControl::CreateWindowHandle(Params);
}

void TDateTimePicker::NativeHandleCreated()
{
	Detail::TDatePickerAccess::Project(*this);
}

void TDateTimePicker::NativeHandleReleasing()
{
	Detail::TDatePickerAccess::Released(*this);
}

TDateTimePicker::TDateTimePicker(TConstructionKey Key)
	: TWinControl(Key, TNativeKind::DateTimePicker, TConstructionModes::RuntimeAndDesign)
	, Picker_(std::make_shared<Detail::TDatePickerState>())
	, UserInput_(*this)
	, OnChange_(*this)
	, OnDropDown_(*this)
	, OnCloseUp_(*this)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 186, 26 });
	if (!IsLoading())
		Detail::TDatePickerAccess::Effective(*this);
}

const TClassIdentity& TDateTimePicker::StaticIdentity()
{
	static const TClassIdentity Id("TDateTimePicker", &TWinControl::StaticIdentity(),
		[]
		{
			auto Traits = TWinControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Layout = { 63, true, true, true, false };
			Traits.TabStop = true;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 186, 26 };
			Traits.InputEvents |=
				Dcl::Detail::InputEnter | Dcl::Detail::InputExit | Dcl::Detail::InputKeyDown | Dcl::Detail::InputKeyPress | Dcl::Detail::InputKeyUp;
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TDateTimePicker::GetClassIdentity() const
{
	return StaticIdentity();
}

TDateTimeKind TDateTimePicker::GetKind() const
{
	GetContext().CheckThread();
	return Picker_->Options.Kind;
}

void TDateTimePicker::SetKind(TDateTimeKind V)
{
	Detail::TDatePickerAccess::Set(*this, Detail::PickerKind, static_cast<std::int64_t>(V));
}

TDateFormat TDateTimePicker::GetDateFormat() const
{
	GetContext().CheckThread();
	return Picker_->Options.DateFormat;
}

void TDateTimePicker::SetDateFormat(TDateFormat V)
{
	Detail::TDatePickerAccess::Set(*this, Detail::PickerDateFormat, static_cast<std::int64_t>(V));
}

TDateMode TDateTimePicker::GetDateMode() const
{
	GetContext().CheckThread();
	return Picker_->Options.Mode;
}

void TDateTimePicker::SetDateMode(TDateMode V)
{
	Detail::TDatePickerAccess::Set(*this, Detail::PickerMode, static_cast<std::int64_t>(V));
}

std::wstring TDateTimePicker::GetFormat() const
{
	GetContext().CheckThread();
	return Picker_->Options.Format;
}

void TDateTimePicker::SetFormat(std::wstring_view V)
{
	Detail::TDatePickerAccess::Set(*this, Detail::PickerFormat, std::wstring(V));
}

TCivilDate TDateTimePicker::GetMinDate() const
{
	GetContext().CheckThread();
	return Picker_->Options.Min;
}

void TDateTimePicker::SetMinDate(TCivilDate V)
{
	Detail::TDatePickerAccess::Set(*this, Detail::PickerMin, TCivilPropertyValue{ V });
}

TCivilDate TDateTimePicker::GetMaxDate() const
{
	GetContext().CheckThread();
	return Picker_->Options.Max;
}

void TDateTimePicker::SetMaxDate(TCivilDate V)
{
	Detail::TDatePickerAccess::Set(*this, Detail::PickerMax, TCivilPropertyValue{ V });
}

bool TDateTimePicker::GetShowCheckBox() const
{
	GetContext().CheckThread();
	return Picker_->Options.Show;
}

void TDateTimePicker::SetShowCheckBox(bool V)
{
	Detail::TDatePickerAccess::Set(*this, Detail::PickerShow, V);
}

bool TDateTimePicker::GetParseInput() const
{
	GetContext().CheckThread();
	return Picker_->Options.Parse;
}

void TDateTimePicker::SetParseInput(bool Value)
{
	Detail::TDatePickerAccess::Set(*this, Detail::PickerParse, Value);
}

bool TDateTimePicker::GetChecked() const
{
	GetContext().CheckThread();
	return Picker_->Checked;
}

void TDateTimePicker::SetChecked(bool V)
{
	Detail::TDatePickerAccess::Set(*this, Detail::PickerCheck, V, true);
}

bool TDateTimePicker::GetConfiguredChecked() const
{
	GetContext().CheckThread();
	return Picker_->Options.Checked;
}

bool TDateTimePicker::GetDroppedDown() const
{
	GetContext().CheckThread();
	return Picker_->Dropped;
}

TCivilDateTime TDateTimePicker::GetDateTime() const
{
	GetContext().CheckThread();
	return Detail::TDatePickerAccess::Effective(*this);
}

TDateTimeSetting TDateTimePicker::GetConfiguredDateTime() const
{
	GetContext().CheckThread();
	return Picker_->Options.Value;
}

void TDateTimePicker::SetDateTime(TCivilDateTime V)
{
	Detail::TDatePickerAccess::Set(*this, Detail::PickerValue, TCivilPropertyValue{ V }, true);
}

void TDateTimePicker::ResetDateTime()
{
	Detail::TDatePickerAccess::Set(*this, Detail::PickerValue, TCivilPropertyValue{ TCivilAutomatic{} }, true);
}

void TDateTimePicker::SetRange(TCivilDate Min, TCivilDate Max, TDateTimeSetting Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	auto O = Picker_->Options;
	O.Min = Min;
	O.Max = Max;
	O.Value = Value;
	Detail::TDatePickerAccess::TWrite Write(*this, std::move(O), std::holds_alternative<TCivilDateTime>(Value));
	Detail::TAccessiblePublicationBatch Batch(GetContext());
	Write.Publish();
	Write.Complete();
}

void TDateTimePicker::PresentationChanged(const TPresentationChange& Change)
{
	const TComponentRef<TDateTimePicker> Self(*this);
	TWinControl::PresentationChanged(Change);
	constexpr auto Metrics = TPresentationChangeFlags::Font | TPresentationChangeFlags::Dpi | TPresentationChangeFlags::Theme;
	if (!Self || !HandleAllocated() || (Change.Flags & Metrics) == TPresentationChangeFlags::None)
		return;
	if ((Change.Flags & TPresentationChangeFlags::Theme) != TPresentationChangeFlags::None && Picker_->Options.Format.empty())
	{
		Detail::TDatePickerAccess::RefreshLocale(*this);
	}
	if (Self)
		Detail::TLayoutAccess::RequestProjection(*this, true);
}

TPixelSize TDateTimePicker::GetContentMinimumPixelSize() const
{
	if (!HandleAllocated())
		return {};
	SIZE Size{};
	if (!Detail::CallbackSendMessage(GetHandle(), DTM_GETIDEALSIZE, 0, reinterpret_cast<LPARAM>(&Size)))
		throw std::runtime_error("Could not measure date picker.");
	return { static_cast<int>(Size.cx), static_cast<int>(Size.cy) };
}

namespace Detail
{
	template<std::size_t Field>
	TPropertyDescriptor PickerDescriptor(TValueKind Kind, std::wstring_view Description, std::span<const TPropertyChoice> Choices = {})
	{
		const auto Validate = +[](const TPropertyValue& V)
		{
			TPickerOptions O;
			PickerAssign(O, Field, V);
			if constexpr (Field == PickerFormat)
				PickerFormatFields(O.Format);
		};
		return TPropertyDescriptor(
			PickerFields[Field], Kind,
			+[](const TComponent& C)
			{
				return TDatePickerAccess::Read(DescriptorReceiver<TDateTimePicker>(C), Field);
			},
			+[](TComponent& C, const TPropertyValue& V)
			{
				TDatePickerAccess::Set(DescriptorReceiver<TDateTimePicker>(C), Field, V);
			},
			nullptr, TPropertyRole::PersistentValue, Validate, nullptr,
			+[](TComponent& C)
			{
				(void)DescriptorReceiver<TDateTimePicker>(C);
			},
			Description, Choices, TReferenceLoadPhase::References, nullptr, nullptr,
			Kind == TValueKind::Civil ? StockPropertyPresentation(TStockPropertyPresentation::Civil) : nullptr)
			.WithCategory(TPropertyCategory::Behavior);
	}
} // namespace Detail

const TClassDescriptor& TDateTimePicker::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using namespace Detail;
		const auto Choices = [](const wchar_t* A, const wchar_t* B)
		{
			return std::array{ TPropertyChoice{ std::int64_t{ 0 }, A }, TPropertyChoice{ std::int64_t{ 1 }, B } };
		};
		const std::array Own{ PickerDescriptor<PickerKind>(TValueKind::Integer, L"Selects date or time input.", Choices(L"Date", L"Time")),
			PickerDescriptor<PickerDateFormat>(TValueKind::Integer, L"Locale date format used when Format is empty.", Choices(L"Short", L"Long")),
			PickerDescriptor<PickerFormat>(TValueKind::Utf16String, L"Custom display format. Quote literal words."),
			PickerDescriptor<PickerMode>(TValueKind::Integer, L"Date input uses a calendar or spin buttons.", Choices(L"ComboBox", L"UpDown")),
			PickerDescriptor<PickerMin>(TValueKind::Civil, L"Earliest selectable day, inclusive."),
			PickerDescriptor<PickerMax>(TValueKind::Civil, L"Latest selectable day, inclusive."),
			PickerDescriptor<PickerValue>(TValueKind::Civil, L"Initial local date and time, including milliseconds.")
				.WithCompiledRead("Dcl::TCompiledFormReads::DateTime"),
			PickerDescriptor<PickerShow>(TValueKind::Boolean, L"Show the checkbox that controls value presence."),
			PickerDescriptor<PickerParse>(TValueKind::Boolean, L"Allow free-text date and time input."),
			PickerDescriptor<PickerCheck>(TValueKind::Boolean, L"Initial check state, retained when the checkbox is hidden.")
				.WithCompiledRead("GetConfiguredChecked") };
		const std::array<TPropertyAssignment, 12> Defaults{ { { "TabStop", true }, { "Kind", std::int64_t{ 0 } }, { "DateFormat", std::int64_t{ 0 } },
			{ "Format", std::wstring{} }, { "DateMode", std::int64_t{ 0 } }, { "MinDate", TCivilPropertyValue{ TCivilDate{ 1753, 1, 1 } } },
			{ "MaxDate", TCivilPropertyValue{ TCivilDate{ 9998, 12, 31 } } }, { "DateTime", TCivilPropertyValue{ TCivilAutomatic{} } },
			{ "ShowCheckBox", false }, { "ParseInput", false }, { "Checked", true },
			{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 186, 26 } } } } };
		const std::array Groups{ TPropertyGroupDescriptor(
			"PickerSettings", PickerFields,
			+[](std::span<const TPropertyValue> V)
			{
				(void)PickerOptions(V);
			},
			TDatePickerAccess::Apply,
			+[](TComponent& C)
			{
				(void)DescriptorReceiver<TDateTimePicker>(C);
			},
			+[](std::span<const TPropertyValue>, std::span<TPropertyValue> V, std::span<const std::string_view> Names)
			{
				if (Names.size() == 1 && (Names.front() == "MinDate" || Names.front() == "MaxDate"))
				{
					auto& Config = std::get<TCivilPropertyValue>(V[PickerValue]);
					if (auto* Fixed = std::get_if<TCivilDateTime>(&Config))
						*Fixed = PickerClamp(*Fixed, CivilDateBound(V[PickerMin]), CivilDateBound(V[PickerMax]));
				}
			},
			TPropertyGroupLoadPhase::Ordinary, TDatePickerAccess::Prepare) };
		const std::array Events{ MakeEvent<TDateTimePicker, &TDateTimePicker::GetOnUserInput>("OnUserInput", L"Parse or decline user-entered text.")
									 .WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TDateTimePicker, &TDateTimePicker::GetOnChange>(
				"OnChange", L"After the current selection or check state changes through input.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TDateTimePicker, &TDateTimePicker::GetOnDropDown>("OnDropDown", L"After the calendar opens.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TDateTimePicker, &TDateTimePicker::GetOnCloseUp>("OnCloseUp", L"After the calendar closes.")
				.WithCategory(TPropertyCategory::Behavior) };
		return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), WithLayoutProperties<63>(Own),
			ControlInputEvents<TDateTimePicker, InputEnter | InputExit | InputKeyDown | InputKeyPress | InputKeyUp>(Events),
			TClassConstruction::Concrete, WithLayoutDefaults<63>(Defaults), std::vector(Groups.begin(), Groups.end()),
			TVisualCapabilities{ true, false, false }, nullptr, nullptr, nullptr, {}, OrdinaryLayout);
	}();
	return Type;
}

void TCompiledFormWrites::PickerSettings(TDateTimePicker& Control, std::int64_t Kind, std::int64_t DateFormat, const std::wstring& Format,
	std::int64_t DateMode, const TCivilPropertyValue& MinDate, const TCivilPropertyValue& MaxDate, const TCivilPropertyValue& DateTime,
	bool ShowCheckBox, bool Checked, bool ParseInput)
{
	using namespace Detail;
	const std::array<TPropertyValue, 10> Values{ Kind, DateFormat, Format, DateMode, MinDate, MaxDate, DateTime, ShowCheckBox, Checked, ParseInput };
	TDatePickerAccess::Apply(Control, Values);
}

TCivilPropertyValue TCompiledFormReads::DateTime(const TDateTimePicker& Control)
{
	return Detail::PickerCivil(Control.GetConfiguredDateTime());
}
