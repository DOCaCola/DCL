namespace
{
	int DefaultNumberDecimals()
	{
		DWORD Digits{};
		if (!GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_ICURRDIGITS | LOCALE_RETURN_NUMBER, reinterpret_cast<wchar_t*>(&Digits),
				sizeof(Digits) / sizeof(wchar_t)))
			throw std::system_error(GetLastError(), std::system_category(), "Read currency decimal places");
		return static_cast<int>(Digits);
	}
} // namespace

TNumberBox::TNumberBox(TConstructionKey Key)
	: TCustomEditBox(Key)
	, OnChangeValue_(*this)
	, Decimal_(DefaultNumberDecimals())
{
}

TNumberBoxMode TNumberBox::GetNumberMode() const
{
	GetContext().CheckThread();
	return Mode_;
}

double TNumberBox::GetMinValue() const
{
	GetContext().CheckThread();
	return MinValue_;
}

double TNumberBox::GetMaxValue() const
{
	GetContext().CheckThread();
	return MaxValue_;
}

double TNumberBox::GetValue() const
{
	GetContext().CheckThread();
	return Value_;
}

double TNumberBox::GetSmallStep() const
{
	GetContext().CheckThread();
	return SmallStep_;
}

double TNumberBox::GetLargeStep() const
{
	GetContext().CheckThread();
	return LargeStep_;
}

int TNumberBox::GetDecimal() const
{
	GetContext().CheckThread();
	return Decimal_;
}

TNumberSpinPlacement TNumberBox::GetSpinButtonPlacement() const
{
	GetContext().CheckThread();
	return SpinButtonPlacement_;
}

bool TNumberBox::GetUseUpDownKeys() const
{
	GetContext().CheckThread();
	return UseUpDownKeys_;
}

void TNumberBox::SetUseUpDownKeys(bool Value)
{
	CheckMutable();
	UseUpDownKeys_ = Value;
}

bool TNumberBox::GetUseMouseWheel() const
{
	GetContext().CheckThread();
	return UseMouseWheel_;
}

void TNumberBox::SetUseMouseWheel(bool Value)
{
	CheckMutable();
	if (Value != UseMouseWheel_)
	{
		UseMouseWheel_ = Value;
		WheelResidual_ = 0;
	}
}

bool TNumberBox::GetAcceptExpressions() const
{
	GetContext().CheckThread();
	return AcceptExpressions_;
}

const std::wstring& TNumberBox::GetDisplayFormat() const
{
	GetContext().CheckThread();
	return DisplayFormat_;
}

namespace
{
	std::wstring NumberText(double Value)
	{
		char Text[64];
		const auto End = std::to_chars(std::begin(Text), std::end(Text), Value);
		if (End.ec != std::errc{})
			throw std::range_error("Cannot represent number box value.");
		return std::wstring(Text, End.ptr);
	}

	double ParseNumber(std::wstring_view Text)
	{
		if (Text.starts_with(L'+'))
			Text.remove_prefix(1);
		if (Text.find_first_not_of(L"0123456789.eE+-") != Text.npos)
			throw std::invalid_argument("Invalid numeric value.");
		std::string Bytes;
		Bytes.reserve(Text.size());
		for (const wchar_t Character : Text)
			Bytes.push_back(static_cast<char>(Character));
		double Value;
		const auto End = std::from_chars(Bytes.data(), Bytes.data() + Bytes.size(), Value);
		if (End.ec != std::errc{} || End.ptr != Bytes.data() + Bytes.size() || !std::isfinite(Value))
			throw std::invalid_argument("Invalid numeric value.");
		return Value;
	}

	wchar_t NumberSeparator()
	{
		wchar_t Decimal[8]{};
		if (!GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SDECIMAL, Decimal, static_cast<int>(std::size(Decimal))))
			throw std::system_error(GetLastError(), std::system_category(), "Read decimal separator");
		return Decimal[0];
	}

	class TNumberExpression
	{
	public:
		explicit TNumberExpression(std::wstring_view Text)
			: Text_(Text)
		{
		}

		double Evaluate()
		{
			const double Result = Sum(0);
			if (!Text_.empty() || !std::isfinite(Result))
				throw std::invalid_argument("Invalid number box expression.");
			return Result;
		}

	private:
		std::wstring_view Text_;

		bool Take(wchar_t Token)
		{
			const auto First = Text_.find_first_not_of(L" \t");
			Text_.remove_prefix(std::min(First, Text_.size()));
			if (!Text_.starts_with(Token))
				return false;
			Text_.remove_prefix(1);
			return true;
		}

		double Sum(unsigned Depth)
		{
			double Value = Product(Depth);
			for (;;)
			{
				if (Take(L'+'))
					Value += Product(Depth);
				else if (Take(L'-'))
					Value -= Product(Depth);
				else
					return Value;
			}
		}

		double Product(unsigned Depth)
		{
			double Value = Atom(Depth);
			for (;;)
			{
				if (Take(L'*'))
					Value *= Atom(Depth);
				else if (Take(L'/'))
				{
					const double Divisor = Atom(Depth);
					if (Divisor == 0)
						throw std::invalid_argument("Division by zero.");
					Value /= Divisor;
				}
				else
					return Value;
			}
		}

		double Atom(unsigned Depth)
		{
			if (Depth >= 64)
				throw std::invalid_argument("Number box expression is too deeply nested.");
			if (Take(L'-'))
				return -Atom(Depth + 1);
			if (Take(L'+'))
				return Atom(Depth + 1);
			if (Take(L'('))
			{
				const auto Value = Sum(Depth + 1);
				if (!Take(L')'))
					throw std::invalid_argument("Missing closing parenthesis.");
				return Value;
			}
			auto End = std::min(Text_.find_first_not_of(L"0123456789."), Text_.size());
			if (End < Text_.size() && (Text_[End] == L'e' || Text_[End] == L'E'))
			{
				++End;
				if (End < Text_.size() && (Text_[End] == L'-' || Text_[End] == L'+'))
					++End;
				while (End < Text_.size() && Text_[End] >= L'0' && Text_[End] <= L'9')
					++End;
			}
			const double Result = ParseNumber(Text_.substr(0, End));
			Text_.remove_prefix(End);
			return Result;
		}
	};

	double AdjustNumber(double Value, TNumberBoxMode Mode, double Min, double Max)
	{
		if (!std::isfinite(Value))
			throw std::invalid_argument("Number must be finite.");
		if (Min != Max)
			Value = std::clamp(Value, Min, Max);
		if (Mode == TNumberBoxMode::Integer)
		{
			double Low = -2147483647.0, High = 2147483647.0;
			if (Min != Max)
			{
				Low = std::max(Low, std::ceil(Min));
				High = std::min(High, std::floor(Max));
				if (Low > High)
					throw std::out_of_range("Number box range contains no integer.");
			}
			return std::nearbyint(std::clamp(Value, Low, High));
		}
		if (Mode == TNumberBoxMode::Currency)
		{
			CY Amount{};
			if (FAILED(VarCyFromR8(Value, &Amount)))
				throw std::out_of_range("Value exceeds the currency range.");
			VarR8FromCy(Amount, &Value);
		}
		return Value;
	}

	void ValidateStep(double Value)
	{
		if (!std::isfinite(Value) || Value <= 0)
			throw std::invalid_argument("A number box step must be positive and finite.");
	}
} // namespace

void TNumberBox::SetMode(TNumberBoxMode Value)
{
	CheckMutable();
	Detail::ModernInteger<0, 2>(static_cast<std::int64_t>(Value));
	const auto Next = AdjustNumber(Value_, Value, MinValue_, MaxValue_);
	Mode_ = Value;
	SetValue(Next);
}

void TNumberBox::SetMinValue(double Value)
{
	CheckMutable();
	if (!std::isfinite(Value))
		throw std::invalid_argument("Invalid minimum.");
	const auto Max = std::max(MaxValue_, Value);
	const auto Next = AdjustNumber(Value_, Mode_, Value, Max);
	MinValue_ = Value;
	MaxValue_ = Max;
	SetValue(Next);
}

void TNumberBox::SetMaxValue(double Value)
{
	CheckMutable();
	if (!std::isfinite(Value))
		throw std::invalid_argument("Invalid maximum.");
	const auto Min = std::min(MinValue_, Value);
	const auto Next = AdjustNumber(Value_, Mode_, Min, Value);
	MinValue_ = Min;
	MaxValue_ = Value;
	SetValue(Next);
}

void TNumberBox::SetValue(double Value)
{
	CheckMutable();
	const auto Next = AdjustNumber(Value, Mode_, MinValue_, MaxValue_);
	const bool Changed = Next != Value_;
	Value_ = Next;
	RefreshText();
	if (Changed && IsApplicationReady() && GetMode() == TCreationMode::Runtime)
	{
		const TComponentRef<TNumberBox> Self(*this);
		Detail::ApplicationCallback(
			[&]
			{
				OnChangeValue_.Invoke();
			});
		if (Self)
			Detail::ApplicationCallback(
				[&]
				{
					GetOnChange().Invoke();
				});
	}
}

void TNumberBox::SetSmallStep(double Value)
{
	CheckMutable();
	ValidateStep(Value);
	SmallStep_ = Value;
}

void TNumberBox::SetLargeStep(double Value)
{
	CheckMutable();
	ValidateStep(Value);
	LargeStep_ = Value;
}

void TNumberBox::SetDecimal(int Value)
{
	CheckMutable();
	Detail::ModernInteger<0, 15>(static_cast<std::int64_t>(Value));
	Decimal_ = Value;
	RefreshText();
}

void TNumberBox::SetSpinButtonPlacement(TNumberSpinPlacement Value)
{
	CheckMutable();
	Detail::ModernInteger<0, 2>(static_cast<std::int64_t>(Value));
	SpinButtonPlacement_ = Value;
	RefreshParts();
}

void TNumberBox::SetAcceptExpressions(bool Value)
{
	CheckMutable();
	AcceptExpressions_ = Value;
}

void TNumberBox::SetDisplayFormat(const std::wstring& Value)
{
	CheckMutable();
	DisplayFormat_ = Value;
	RefreshText();
}

void TNumberBox::Refresh()
{
	RefreshParts();
	RefreshText();
}

void TNumberBox::Step(int Direction, bool Large)
{
	CheckMutable();
	if (!Direction || GetReadOnly())
		return;
	if (const auto Draft = ReadValue(GetEditText()))
		SetValue(*Draft + Direction * (Large ? LargeStep_ : SmallStep_));
}

std::wstring TNumberBox::EditableText() const
{
	auto Text = NumberText(Value_);
	std::ranges::replace(Text, L'.', NumberSeparator());
	return Text;
}

std::wstring TNumberBox::DisplayText() const
{
	if (Detail::TControlAccess::IsCellEditor(*this) || (HandleAllocated() && GetFocus() == GetDlgItem(GetHandle(), 1)))
		return EditableText();
	VARIANT Number{};
	Number.vt = VT_R8;
	Number.dblVal = Value_;
	BSTR Formatted = nullptr;
	HRESULT Result;
	if (!DisplayFormat_.empty())
		Result = VarFormat(&Number, const_cast<wchar_t*>(DisplayFormat_.c_str()), 0, 0, 0, &Formatted);
	else if (Mode_ == TNumberBoxMode::Currency)
		Result = VarFormatCurrency(&Number, Decimal_, -1, -2, -2, 0, &Formatted);
	else
		Result = VarFormatNumber(&Number, Mode_ == TNumberBoxMode::Integer ? 0 : Decimal_, -1, 0, -2, 0, &Formatted);
	if (FAILED(Result))
		throw std::invalid_argument("Invalid number box display format.");

	struct TFreeString
	{
		BSTR Value;

		~TFreeString()
		{
			SysFreeString(Value);
		}
	} Free{ Formatted };

	return std::wstring(Formatted, SysStringLen(Formatted));
}

std::optional<double> TNumberBox::ReadValue(std::wstring_view Text) const
{
	if (Text == DisplayText())
		return Value_;
	auto Input = std::wstring(Text);
	std::ranges::replace(Input, NumberSeparator(), L'.');
	double Next;
	try
	{
		Next = Input.empty() ? 0 : AcceptExpressions_ ? TNumberExpression(Input).Evaluate() : ParseNumber(Input);
		return AdjustNumber(Next, Mode_, MinValue_, MaxValue_);
	}
	catch (const std::invalid_argument&)
	{
		return {};
	}
	catch (const std::out_of_range&)
	{
		return {};
	}
}

bool TNumberBox::CommitText(std::wstring_view Text)
{
	const auto Next = ReadValue(Text);
	if (!Next)
		return false;
	SetValue(*Next);
	return true;
}

struct TNumberBox::TNumberWrite final : TPreparedPropertyWrite
{
	struct TValues
	{
		TNumberBoxMode Mode;
		double Min, Max, Value, Small, Large;
		bool operator==(const TValues&) const = default;

		explicit TValues(const TNumberBox& C)
			: Mode(C.Mode_)
			, Min(C.MinValue_)
			, Max(C.MaxValue_)
			, Value(C.Value_)
			, Small(C.SmallStep_)
			, Large(C.LargeStep_)
		{
		}

		explicit TValues(std::span<const TPropertyValue> V)
			: Mode(static_cast<TNumberBoxMode>(std::get<std::int64_t>(V[0])))
		{
			Detail::ModernInteger<0, 2>(V[0]);
			const auto Read = [&](int I)
			{
				return ParseNumber(std::get<std::wstring>(V[I]));
			};
			Min = Read(1);
			Max = Read(2);
			Value = Read(3);
			Small = Read(4);
			Large = Read(5);
			ValidateStep(Small);
			ValidateStep(Large);
			if (Min > Max || AdjustNumber(Value, Mode, Min, Max) != Value)
				throw std::invalid_argument("Number box value is outside its mode or limits.");
		}
	};

	TComponentRef<TNumberBox> Owner;
	TValues Before, After;

	TNumberWrite(TNumberBox& C, std::span<const TPropertyValue> V)
		: Owner(C)
		, Before(C)
		, After(V)
	{
	}

	bool IsCurrent() const override
	{
		return Owner && TValues(*Owner.Get()) == Before;
	}

	void Publish() noexcept override
	{
		auto& C = *Owner.Get();
		C.Mode_ = After.Mode;
		C.MinValue_ = After.Min;
		C.MaxValue_ = After.Max;
		C.Value_ = After.Value;
		C.SmallStep_ = After.Small;
		C.LargeStep_ = After.Large;
	}

	void Complete() override
	{
		if (Owner)
			Owner.Get()->RefreshText();
	}

	static void Patch(std::span<const TPropertyValue>, std::span<TPropertyValue> V, std::span<const std::string_view> Keys)
	{
		auto Min = ParseNumber(std::get<std::wstring>(V[1]));
		auto Max = ParseNumber(std::get<std::wstring>(V[2]));
		if (Min > Max)
		{
			const auto Has = [&](std::string_view K)
			{
				return std::ranges::find(Keys, K) != Keys.end();
			};
			if (Has("MinValue") && !Has("MaxValue"))
				Max = Min;
			else if (Has("MaxValue") && !Has("MinValue"))
				Min = Max;
			else
				throw std::invalid_argument("Minimum exceeds maximum.");
		}
		V[1] = NumberText(Min);
		V[2] = NumberText(Max);
		V[3] =
			NumberText(AdjustNumber(ParseNumber(std::get<std::wstring>(V[3])), static_cast<TNumberBoxMode>(std::get<std::int64_t>(V[0])), Min, Max));
	}
};

const TClassIdentity& TNumberBox::StaticIdentity()
{
	static const TClassIdentity Id("TNumberBox", &TCustomEditBox::StaticIdentity(),
		[]
		{
			auto Traits = TCustomEditBox::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TNumberBox::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TNumberBox::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TNumberBox;
		using A = Detail::TModernControlAccess;
		const auto Number = []<auto Get, auto Set>(std::string_view Name, std::wstring_view Description)
		{
			return TPropertyDescriptor(
				Name, TValueKind::Utf16String,
				[](const TComponent& O) -> TPropertyValue
				{
					return NumberText((Detail::DescriptorReceiver<C>(O).*Get)());
				},
				[](TComponent& O, const TPropertyValue& V)
				{
					(Detail::DescriptorReceiver<C>(O).*Set)(ParseNumber(std::get<std::wstring>(V)));
				},
				nullptr, TPropertyRole::PersistentValue, nullptr, nullptr,
				[](TComponent& O)
				{
					(void)Detail::DescriptorReceiver<C>(O);
				},
				Description)
				.WithCompiledRead("Dcl::TCompiledFormReads::" + std::string(Name))
				.WithWireFormat(TPropertyWireFormat::Number)
				.WithCategory(TPropertyCategory::Behavior);
		};
		const std::array<std::string_view, 6> Members{ "Mode", "MinValue", "MaxValue", "Value", "SmallStep", "LargeStep" };
		return TClassDescriptor(StaticIdentity(), &TCustomEditBox::StaticClass(),
			{ A::Property<C, &C::Mode_, &C::SetMode>("Mode", L"Type of numeric input.", Detail::ModernInteger<0, 2>,
				  std::array{ TPropertyChoice{ std::int64_t{ 0 }, L"Integer" }, TPropertyChoice{ std::int64_t{ 1 }, L"Float" },
					  TPropertyChoice{ std::int64_t{ 2 }, L"Currency" } })
					.WithCompiledRead("GetNumberMode"),
				Number.template operator()<&C::GetMinValue, &C::SetMinValue>("MinValue", L"Lower bound. Equal bounds disable the limit."),
				Number.template operator()<&C::GetMaxValue, &C::SetMaxValue>("MaxValue", L"Upper bound. Equal bounds disable the limit."),
				Number.template operator()<&C::GetValue, &C::SetValue>("Value", L"Current number.")
					.WithPresentation(Detail::IntegerRangePresentation("MinValue", "MaxValue", "SmallStep")),
				Number.template operator()<&C::GetSmallStep, &C::SetSmallStep>("SmallStep", L"Arrow and button increment."),
				Number.template operator()<&C::GetLargeStep, &C::SetLargeStep>("LargeStep", L"Page key increment."),
				A::Property<C, &C::Decimal_, &C::SetDecimal>("Decimal", L"Displayed decimal places.", Detail::ModernInteger<0, 15>, {}),
				A::Property<C, &C::SpinButtonPlacement_, &C::SetSpinButtonPlacement>("SpinButtonPlacement", L"Position of the step buttons.",
					Detail::ModernInteger<0, 2>,
					std::array{ TPropertyChoice{ std::int64_t{ 0 }, L"None" }, TPropertyChoice{ std::int64_t{ 1 }, L"Compact" },
						TPropertyChoice{ std::int64_t{ 2 }, L"Inline" } }),
				MakeProperty<C, bool, &C::GetUseUpDownKeys, &C::SetUseUpDownKeys>("UseUpDownKeys", nullptr, TPropertyRole::PersistentValue, nullptr,
					L"Step with arrow and page keys.", {},
					[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
					{
						auto& Box = Detail::DescriptorReceiver<C>(O);
						return std::make_unique<Detail::TPreparedStoredField<bool>>(Box, Box.UseUpDownKeys_, std::get<bool>(V.front()));
					})
					.WithCompiledWrite(TCompiledFormWrite::Setter)
					.WithCategory(TPropertyCategory::Behavior),
				MakeProperty<C, bool, &C::GetUseMouseWheel, &C::SetUseMouseWheel>("UseMouseWheel", nullptr, TPropertyRole::PersistentValue, nullptr,
					L"Step with the mouse wheel.", {},
					[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
					{
						auto& Box = Detail::DescriptorReceiver<C>(O);
						constexpr auto ResetWheel = +[](TComponent& Target)
						{
							Detail::DescriptorReceiver<C>(Target).WheelResidual_ = 0;
						};
						return std::make_unique<Detail::TPreparedStoredField<bool, ResetWheel>>(Box, Box.UseMouseWheel_, std::get<bool>(V.front()));
					})
					.WithCompiledWrite(TCompiledFormWrite::Setter)
					.WithCategory(TPropertyCategory::Behavior),
				A::Property<C, &C::AcceptExpressions_, &C::SetAcceptExpressions>("AcceptExpressions", L"Evaluate arithmetic on commit.", nullptr, {}),
				A::Property<C, &C::DisplayFormat_, &C::SetDisplayFormat>("DisplayFormat", L"Numeric format used outside editing.", nullptr, {}) },
			{ MakeEvent<C, &C::GetOnChangeValue>("OnChangeValue", L"After the numeric value changes.").WithCategory(TPropertyCategory::Behavior) },
			TClassConstruction::Concrete,
			{ { "Mode", std::int64_t{ 0 } }, { "MinValue", std::wstring(L"0") }, { "MaxValue", std::wstring(L"0") }, { "Value", std::wstring(L"0") },
				{ "SmallStep", std::wstring(L"1") }, { "LargeStep", std::wstring(L"10") }, { "Decimal", std::int64_t{ DefaultNumberDecimals() } },
				{ "SpinButtonPlacement", std::int64_t{ 0 } }, { "UseMouseWheel", false }, { "UseUpDownKeys", true }, { "AcceptExpressions", false },
				{ "DisplayFormat", std::wstring{} } },
			{ Detail::PreparedControlGroup<TNumberWrite, C>(
				"NumberRange", Members,
				[](std::span<const TPropertyValue> V)
				{
					(void)TNumberWrite::TValues(V);
				},
				TNumberWrite::Patch) },
			{}, nullptr, nullptr, nullptr, std::array<std::string_view, 1>{ "Caption" });
	}();
	return Type;
}

void TCompiledFormWrites::NumberRange(TNumberBox& Control, std::int64_t Mode, const std::wstring& MinValue, const std::wstring& MaxValue,
	const std::wstring& Value, const std::wstring& SmallStep, const std::wstring& LargeStep)
{
	using namespace Detail;
	const std::array<TPropertyValue, 6> Values{ Mode, MinValue, MaxValue, Value, SmallStep, LargeStep };
	TNumberBox::TNumberWrite Write(Control, Values);
	Write.Publish();
	Write.Complete();
}

std::wstring TCompiledFormReads::MinValue(const TNumberBox& C)
{
	return NumberText(C.GetMinValue());
}

std::wstring TCompiledFormReads::MaxValue(const TNumberBox& C)
{
	return NumberText(C.GetMaxValue());
}

std::wstring TCompiledFormReads::SmallStep(const TNumberBox& C)
{
	return NumberText(C.GetSmallStep());
}

std::wstring TCompiledFormReads::LargeStep(const TNumberBox& C)
{
	return NumberText(C.GetLargeStep());
}

std::wstring TCompiledFormReads::Value(const TNumberBox& C)
{
	return NumberText(C.GetValue());
}
