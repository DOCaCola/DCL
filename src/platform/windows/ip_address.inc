namespace Detail
{
	std::array<HWND, 4> AddressFieldWindows(HWND Window)
	{
		std::array<HWND, 4> Fields{};
		HWND Child = nullptr;
		for (auto& Field : Fields)
		{
			Child = FindWindowExW(Window, Child, WC_EDITW, nullptr);
			if (!Child)
				throw std::runtime_error("The native IPv4 control has fewer than four edit fields.");
			Field = Child;
		}
		std::ranges::sort(Fields, {},
			[](HWND Field)
			{
				RECT R{};
				GetWindowRect(Field, &R);
				return R.left;
			});
		return Fields;
	}

	std::array<int, 4> ParseIPAddress(std::wstring_view Text)
	{
		std::array<int, 4> Result{ -1, -1, -1, -1 };
		if (Text.empty())
			return Result;
		for (std::size_t Index = 0; Index < Result.size(); ++Index)
		{
			const auto End = Text.find(L'.');
			const auto Field = Text.substr(0, End);
			if (Field.empty() || Field.size() > 3 || (Field.size() > 1 && Field.front() == L'0') || (End == Text.npos) != (Index == 3))
				throw std::invalid_argument("An IPv4 address requires four decimal octets.");
			int Number = 0;
			for (auto Digit : Field)
			{
				if (Digit < L'0' || Digit > L'9')
					throw std::invalid_argument("An IPv4 octet requires decimal digits.");
				Number = 10 * Number + Digit - L'0';
			}
			if (Number > 255)
				throw std::out_of_range("An IPv4 octet exceeds 255.");
			Result[Index] = Number;
			if (End != Text.npos)
				Text.remove_prefix(End + 1);
		}
		return Result;
	}
}

TIPAddress::TIPAddress(TConstructionKey Key)
	: TWinControl(Key, TNativeKind::IPAddress, TConstructionModes::RuntimeAndDesign)
	, OnChange_(*this)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 140, 24 });
}

int TIPAddress::GetFilledFieldCount() const
{
	GetContext().CheckThread();
	if (!HandleAllocated())
		return static_cast<int>(std::ranges::count_if(Settings_.Fields,
			[](int Field)
			{
				return Field >= 0;
			}));
	DWORD Packed{};
	return static_cast<int>(SendMessageW(GetHandle(), IPM_GETADDRESS, 0, reinterpret_cast<LPARAM>(&Packed)));
}

std::wstring TIPAddress::GetAddress() const
{
	GetContext().CheckThread();
	std::wstring Result;
	for (int Field : Settings_.Fields)
	{
		if (Field < 0)
			return {};
		if (!Result.empty())
			Result += L'.';
		Result += std::to_wstring(Field);
	}
	return Result;
}

void TIPAddress::Validate(const TSettings& S)
{
	for (std::size_t I = 0; I < 4; ++I)
	{
		auto [Min, Max] = S.Ranges[I];
		if (Min < 0 || Max > 255 || Min > Max)
			throw std::out_of_range("IPv4 field limits must satisfy 0 <= minimum <= maximum <= 255.");
		if (S.Fields[I] >= 0 && (S.Fields[I] < Min || S.Fields[I] > Max))
			throw std::out_of_range("The IPv4 address is outside its field range.");
	}
}

void TIPAddress::SetAddress(std::wstring_view Text)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	auto Next = Settings_;
	Next.Fields = Detail::ParseIPAddress(Text);
	Validate(Next);
	if (Next == Settings_ && (!Text.empty() || !GetHandle() || SendMessageW(GetHandle(), IPM_ISBLANK, 0, 0)))
		return;
	Settings_ = Next;
	Project(*this);
	if (IsApplicationReady())
		Detail::ApplicationCallback(
			[&]
			{
				OnChange_.Invoke();
			});
}

bool TIPAddress::GetReadOnly() const
{
	GetContext().CheckThread();
	return ReadOnly_;
}

void TIPAddress::SetReadOnly(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (ReadOnly_ == Value)
		return;
	ReadOnly_ = Value;
	ProjectReadOnly(*this);
}

void TIPAddress::ProjectReadOnly(TComponent& Target)
{
	auto& IP = static_cast<TIPAddress&>(Target);
	if (!IP.HandleAllocated())
		return;
	for (auto Field : Detail::AddressFieldWindows(IP.GetHandle()))
		SendMessageW(Field, EM_SETREADONLY, IP.ReadOnly_, 0);
	RedrawWindow(IP.GetHandle(), nullptr, nullptr, RDW_INVALIDATE | RDW_FRAME | RDW_ERASE | RDW_ALLCHILDREN);
	IP.PublishAccessibilityChanges(std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
}

TIPAddressRange TIPAddress::GetFieldRange(std::size_t Index) const
{
	GetContext().CheckThread();
	return Settings_.Ranges.at(Index);
}

void TIPAddress::SetFieldRange(std::size_t Index, TIPAddressRange Range)
{
	CheckMutable();
	auto Next = Settings_;
	Next.Ranges.at(Index) = Range;
	Validate(Next);
	if (Next == Settings_)
		return;
	Settings_ = Next;
	if (auto Window = GetHandle())
		SendMessageW(Window, IPM_SETRANGE, Index, MAKEIPRANGE(Range.Minimum, Range.Maximum));
}

TEvent<>& TIPAddress::GetOnChange() noexcept
{
	return OnChange_;
}

void TIPAddress::ReadEdits()
{
	if (Projecting_)
		return;
	const auto Fields = Detail::AddressFieldWindows(GetHandle());
	auto Next = Settings_.Fields;
	for (std::size_t I = 0; I < 4; ++I)
	{
		wchar_t Text[4]{};
		const int Length = GetWindowTextW(Fields[I], Text, 4);
		int Number = 0;
		for (int J = 0; J < Length; ++J)
			Number = Number * 10 + (Text[J] - L'0');
		// The native editor accepts an incomplete decimal value until its field is committed.
		Next[I] = Length && Number >= Settings_.Ranges[I].Minimum && Number <= Settings_.Ranges[I].Maximum ? Number : -1;
	}
	if (Next != Settings_.Fields)
	{
		Settings_.Fields = Next;
		Detail::ApplicationCallback(
			[&]
			{
				OnChange_.Invoke();
			});
	}
}

void TIPAddress::FieldChanged(NMIPADDRESS& Change)
{
	if (Projecting_ || Change.iField < 0 || Change.iField >= 4)
		return;
	const auto [Min, Max] = Settings_.Ranges[Change.iField];
	if (Change.iValue != -1)
		Change.iValue = std::clamp(Change.iValue, Min, Max);
	if (std::exchange(Settings_.Fields[Change.iField], Change.iValue) != Change.iValue)
		Detail::ApplicationCallback(
			[&]
			{
				OnChange_.Invoke();
			});
}

void TIPAddress::Project(TComponent& Target)
{
	auto& IP = static_cast<TIPAddress&>(Target);
	auto Window = IP.GetHandle();
	if (!Window)
		return;

	struct TProjection
	{
		bool& Flag;
		bool Before;

		~TProjection()
		{
			Flag = Before;
		}
	} Scope{ IP.Projecting_, std::exchange(IP.Projecting_, true) };

	const auto& S = IP.Settings_;
	for (std::size_t I = 0; I < 4; ++I)
		SendMessageW(Window, IPM_SETRANGE, I, MAKEIPRANGE(S.Ranges[I].Minimum, S.Ranges[I].Maximum));
	if (std::ranges::find(S.Fields, -1) == S.Fields.end())
		SendMessageW(Window, IPM_SETADDRESS, 0, MAKEIPADDRESS(S.Fields[0], S.Fields[1], S.Fields[2], S.Fields[3]));
	else
	{
		SendMessageW(Window, IPM_CLEARADDRESS, 0, 0);
		if (std::ranges::any_of(S.Fields,
				[](int V)
				{
					return V >= 0;
				}))
		{
			// A partly entered address has no packed representation. Restore each native field in screen order.
			const auto Fields = Detail::AddressFieldWindows(Window);
			for (std::size_t I = 0; I < Fields.size(); ++I)
				if (S.Fields[I] >= 0)
					SetWindowTextW(Fields[I], std::to_wstring(S.Fields[I]).c_str());
		}
	}
}

TIPAddress::TSettings TIPAddress::ReadSettings(std::span<const TPropertyValue> V)
{
	TSettings S;
	S.Fields = Detail::ParseIPAddress(std::get<std::wstring>(V[0]));
	for (std::size_t I = 0; I < 4; ++I)
		S.Ranges[I] = { Detail::CheckedIntegerCast<int>(std::get<std::int64_t>(V[1 + 2 * I])),
			Detail::CheckedIntegerCast<int>(std::get<std::int64_t>(V[2 + 2 * I])) };
	Validate(S);
	return S;
}

template<std::size_t Index, bool Maximum>
TPropertyDescriptor TIPAddress::RangeLimit(const char* Name)
{
	return TPropertyDescriptor(
		Name, TValueKind::Integer,
		[](const TComponent& C) -> TPropertyValue
		{
			auto R = Detail::DescriptorReceiver<TIPAddress>(C).GetFieldRange(Index);
			return std::int64_t(Maximum ? R.Maximum : R.Minimum);
		},
		[](TComponent& C, const TPropertyValue& V)
		{
			auto& IP = Detail::DescriptorReceiver<TIPAddress>(C);
			auto R = IP.GetFieldRange(Index);
			(Maximum ? R.Maximum : R.Minimum) = Detail::CheckedIntegerCast<int>(std::get<std::int64_t>(V));
			IP.SetFieldRange(Index, R);
		},
		nullptr, TPropertyRole::PersistentValue, nullptr, nullptr,
		[](TComponent& C)
		{
			(void)Detail::DescriptorReceiver<TIPAddress>(C);
		},
		L"Inclusive octet limit.")
		.WithCompiledRead("Dcl::TCompiledFormReads::" + std::string(Name))
		.WithCategory(TPropertyCategory::Data);
}

const TClassIdentity& TIPAddress::StaticIdentity()
{
	static const TClassIdentity Id("TIPAddress", &TWinControl::StaticIdentity(),
		[]
		{
			auto Traits = TWinControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Layout = { 63, true, true, true, false };
			Traits.TabStop = true;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 140, 24 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TIPAddress::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TIPAddress::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		constexpr auto Data = TPropertyRole::PersistentValue;
		const std::array Own{ MakeProperty<TIPAddress, std::wstring, &TIPAddress::GetAddress, &TIPAddress::SetAddress>(
								  "Address", nullptr, Data, nullptr, L"Four decimal octets, or empty.")
								  .WithCategory(TPropertyCategory::Data),
			RangeLimit<0, false>("Field1Minimum"), RangeLimit<0, true>("Field1Maximum"), RangeLimit<1, false>("Field2Minimum"),
			RangeLimit<1, true>("Field2Maximum"), RangeLimit<2, false>("Field3Minimum"), RangeLimit<2, true>("Field3Maximum"),
			RangeLimit<3, false>("Field4Minimum"), RangeLimit<3, true>("Field4Maximum"),
			MakeProperty<TIPAddress, bool, &TIPAddress::GetReadOnly, &TIPAddress::SetReadOnly>("ReadOnly", nullptr, Data, nullptr,
				L"Prevent editing the address while keeping the fields focusable.", {},
				[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					auto& IP = Detail::DescriptorReceiver<TIPAddress>(C);
					return std::make_unique<Detail::TPreparedStoredField<bool, ProjectReadOnly>>(IP, IP.ReadOnly_, std::get<bool>(V.front()));
				})
				.WithCategory(TPropertyCategory::Behavior) };
		const auto Props = Detail::WithLayoutProperties<63>(Own);
		std::array<std::string_view, 9> Names{};
		std::vector<TPropertyAssignment> Defaults{ { "TabStop", true }, { "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 140, 24 } } },
			{ "Address", std::wstring{} }, { "ReadOnly", false } };
		for (std::size_t I = 0; I < Names.size(); ++I)
		{
			Names[I] = Own[I].GetName();
			if (I)
				Defaults.emplace_back(Names[I], std::int64_t(I % 2 ? 0 : 255));
		}
		const auto Layout = Detail::WithLayoutDefaults<63>(std::array<TPropertyAssignment, 0>{});
		Defaults.insert(Defaults.end(), Layout.begin(), Layout.end());
		const std::array Groups{ TPropertyGroupDescriptor(
			"IPv4Fields", Names,
			[](auto V)
			{
				(void)ReadSettings(V);
			},
			[](TComponent& C, auto V)
			{
				auto& IP = Detail::DescriptorReceiver<TIPAddress>(C);
				IP.Settings_ = ReadSettings(V);
				Project(IP);
			},
			[](TComponent& C)
			{
				(void)Detail::DescriptorReceiver<TIPAddress>(C);
			},
			nullptr, TPropertyGroupLoadPhase::Ordinary,
			[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				auto& IP = Detail::DescriptorReceiver<TIPAddress>(C);
				return std::make_unique<Detail::TPreparedStoredField<TSettings, Project>>(IP, IP.Settings_, ReadSettings(V));
			}) };
		const std::array<std::string_view, 1> Withheld{ "Caption" };
		return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), { Props.begin(), Props.end() },
			{ MakeEvent<TIPAddress, &TIPAddress::GetOnChange>("OnChange", L"After an address field changes.") }, TClassConstruction::Concrete,
			std::move(Defaults), { Groups.begin(), Groups.end() }, {}, nullptr, nullptr, nullptr, Withheld, Detail::OrdinaryLayout);
	}();
	return Type;
}

bool TIPAddress::ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_NOTIFY && reinterpret_cast<NMHDR*>(LParam)->code == IPN_FIELDCHANGED)
	{
		if (NativeNotificationsEnabled() && GetMode() == TCreationMode::Runtime)
			FieldChanged(*reinterpret_cast<NMIPADDRESS*>(LParam));
		Result = 0;
		return true;
	}
	if (Message == WM_COMMAND && HIWORD(WParam) == EN_CHANGE)
	{
		ReadEdits();
		Result = 0;
		return true;
	}
	return TWinControl::ReflectedMessage(Message, WParam, LParam, Result);
}

void TCompiledFormWrites::IPv4Fields(TIPAddress& Control, const std::wstring& Address, std::int64_t Field1Minimum, std::int64_t Field1Maximum,
	std::int64_t Field2Minimum, std::int64_t Field2Maximum, std::int64_t Field3Minimum, std::int64_t Field3Maximum, std::int64_t Field4Minimum,
	std::int64_t Field4Maximum)
{
	using namespace Detail;
	const std::array<TPropertyValue, 9> Values{ Address, Field1Minimum, Field1Maximum, Field2Minimum, Field2Maximum, Field3Minimum, Field3Maximum,
		Field4Minimum, Field4Maximum };
	Control.Settings_ = TIPAddress::ReadSettings(Values);
	TIPAddress::Project(Control);
}

int TCompiledFormReads::Field1Maximum(const TIPAddress& C)
{
	return C.GetFieldRange(0).Maximum;
}

int TCompiledFormReads::Field1Minimum(const TIPAddress& C)
{
	return C.GetFieldRange(0).Minimum;
}

int TCompiledFormReads::Field2Maximum(const TIPAddress& C)
{
	return C.GetFieldRange(1).Maximum;
}

int TCompiledFormReads::Field2Minimum(const TIPAddress& C)
{
	return C.GetFieldRange(1).Minimum;
}

int TCompiledFormReads::Field3Maximum(const TIPAddress& C)
{
	return C.GetFieldRange(2).Maximum;
}

int TCompiledFormReads::Field3Minimum(const TIPAddress& C)
{
	return C.GetFieldRange(2).Minimum;
}

int TCompiledFormReads::Field4Maximum(const TIPAddress& C)
{
	return C.GetFieldRange(3).Maximum;
}

int TCompiledFormReads::Field4Minimum(const TIPAddress& C)
{
	return C.GetFieldRange(3).Minimum;
}
