namespace
{
	std::int64_t StepSpinCoefficient(std::int64_t Value, std::int64_t Low, std::int64_t High, std::int64_t Increment, std::int64_t Direction)
	{
		const auto Bound = Direction > 0 ? High : Low;
		const auto Current = static_cast<std::uint64_t>(Value), Limit = static_cast<std::uint64_t>(Bound);
		const auto Room = Direction > 0 ? Limit - Current : Current - Limit;
		const auto Count = static_cast<std::uint64_t>(Direction > 0 ? Direction : -Direction);
		const auto Step = Increment < 0 ? 0 - static_cast<std::uint64_t>(Increment) : static_cast<std::uint64_t>(Increment);
		const auto Distance = Step > Room / Count ? Room : Step * Count;
		const auto Bits = Direction > 0 ? Current + Distance : Current - Distance;
		return std::bit_cast<std::int64_t>(Bits);
	}
} // namespace

TNumericUpDown::TNumericUpDown(TConstructionKey Key)
	: TCustomEditBox(Key)
	, OnValueChanged_(*this)
{
}

TEvent<>& TNumericUpDown::GetOnValueChanged() noexcept
{
	return OnValueChanged_;
}

unsigned TNumericUpDown::GetDecimalPlaces() const
{
	GetContext().CheckThread();
	return Scale_;
}

TDecimal TNumericUpDown::GetMinimum() const
{
	GetContext().CheckThread();
	return { Min_, Scale_ };
}

TDecimal TNumericUpDown::GetMaximum() const
{
	GetContext().CheckThread();
	return { Max_, Scale_ };
}

TDecimal TNumericUpDown::GetIncrement() const
{
	GetContext().CheckThread();
	return { Increment_, Scale_ };
}

TDecimal TNumericUpDown::GetValue() const
{
	GetContext().CheckThread();
	return { Value_, Scale_ };
}

void TNumericUpDown::SetDecimalPlaces(unsigned Places)
{
	CheckMutable();
	const auto Low = GetMinimum().Rescale(Places), High = GetMaximum().Rescale(Places);
	const auto Step = GetIncrement().Rescale(Places), Next = GetValue().Rescale(Places);
	Min_ = Low.GetCoefficient();
	Max_ = High.GetCoefficient();
	Increment_ = Step.GetCoefficient();
	Value_ = Next.GetCoefficient();
	Scale_ = Places;
	RefreshText();
}

void TNumericUpDown::SetRange(TDecimal Minimum, TDecimal Maximum, TDecimal Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	const auto Low = Minimum.Rescale(Scale_).GetCoefficient(), High = Maximum.Rescale(Scale_).GetCoefficient();
	const auto Next = Value.Rescale(Scale_).GetCoefficient();
	if (Low > High || Next < Low || Next > High)
		throw std::out_of_range("Decimal spin value is outside its range.");
	const bool Changed = Value_ != Next;
	Min_ = Low;
	Max_ = High;
	Value_ = Next;
	RefreshText();
	if (Changed && IsApplicationReady())
		Detail::ApplicationCallback(
			[&]
			{
				GetOnValueChanged().Invoke();
			});
}

void TNumericUpDown::SetMinimum(TDecimal Value)
{
	const auto Low = Value.Rescale(GetDecimalPlaces()).GetCoefficient();
	SetRange(Value, { (std::max)(Max_, Low), Scale_ }, { (std::max)(Value_, Low), Scale_ });
}

void TNumericUpDown::SetMaximum(TDecimal Value)
{
	const auto High = Value.Rescale(GetDecimalPlaces()).GetCoefficient();
	SetRange({ (std::min)(Min_, High), Scale_ }, Value, { (std::min)(Value_, High), Scale_ });
}

void TNumericUpDown::SetValue(TDecimal Value)
{
	SetRange(GetMinimum(), GetMaximum(), Value);
}

void TNumericUpDown::SetIncrement(TDecimal Value)
{
	CheckMutable();
	const auto Step = Value.Rescale(Scale_).GetCoefficient();
	Increment_ = Step;
}

bool TNumericUpDown::GetThousandsSeparator() const
{
	GetContext().CheckThread();
	return ThousandsSeparator_;
}

void TNumericUpDown::SetThousandsSeparator(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Value == ThousandsSeparator_)
		return;
	ThousandsSeparator_ = Value;
	RefreshText();
}

namespace Detail
{
	namespace
	{
		std::wstring LocaleText(LCTYPE Kind)
		{
			const auto Count = GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, Kind, nullptr, 0);
			if (!Count)
				NativeError("GetLocaleInfoEx range formatting");
			std::wstring Text(static_cast<std::size_t>(Count), L'\0');
			if (!GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, Kind, Text.data(), Count))
				NativeError("GetLocaleInfoEx range formatting");
			Text.resize(static_cast<std::size_t>(Count) - 1);
			return Text;
		}

		std::wstring FormatSpinValue(std::wstring Text, unsigned Places, bool Thousands)
		{
			if (!Thousands)
			{
				if (Places)
					Text.replace(Text.find(L'.'), 1, LocaleText(LOCALE_SDECIMAL));
				return Text;
			}
			auto Decimal = LocaleText(LOCALE_SDECIMAL), Separator = LocaleText(LOCALE_STHOUSAND), Group = LocaleText(LOCALE_SGROUPING);
			UINT Grouping = 0;
			for (const auto C : Group)
				if (C >= L'1' && C <= L'9')
					Grouping = Grouping * 10 + static_cast<UINT>(C - L'0');
			if (!Group.empty() && Group.back() != L'0')
				Grouping *= 10;
			NUMBERFMTW Format{ Places, 1, Grouping, Decimal.data(), Separator.data(), 1 };
			const auto Count = GetNumberFormatEx(LOCALE_NAME_USER_DEFAULT, 0, Text.c_str(), &Format, nullptr, 0);
			if (!Count)
				NativeError("GetNumberFormatEx spin value");
			std::wstring Result(static_cast<std::size_t>(Count), L'\0');
			if (!GetNumberFormatEx(LOCALE_NAME_USER_DEFAULT, 0, Text.c_str(), &Format, Result.data(), Count))
				NativeError("GetNumberFormatEx spin value");
			Result.resize(static_cast<std::size_t>(Count) - 1);
			return Result;
		}

		std::optional<std::wstring> SpinIntegerDigits(std::wstring_view Text, std::wstring_view Separator)
		{
			std::wstring Digits;
			Digits.reserve(Text.size());
			std::vector<unsigned> Groups;
			unsigned Width = 0;
			for (std::size_t I = 0; I < Text.size();)
			{
				if (!Separator.empty() && Text.substr(I).starts_with(Separator))
				{
					if (!Width)
						return {};
					Groups.push_back(Width);
					Width = 0;
					I += Separator.size();
					continue;
				}
				const auto C = Text[I++];
				if ((C == L'-' || C == L'+') && Digits.empty() && Groups.empty())
				{
					Digits += C;
					continue;
				}
				if (C < L'0' || C > L'9')
					return {};
				Digits += C;
				++Width;
			}
			if (!Width)
				return {};
			if (!Groups.empty())
			{
				Groups.push_back(Width);
				const auto Pattern = LocaleText(LOCALE_SGROUPING);
				std::vector<unsigned> Sizes;
				for (const auto C : Pattern)
					if (C >= L'1' && C <= L'9')
						Sizes.push_back(static_cast<unsigned>(C - L'0'));
				if (Sizes.empty())
					return {};
				const bool Repeat = !Pattern.empty() && Pattern.back() == L'0';
				std::size_t At = 0;
				for (std::size_t I = Groups.size() - 1; I > 0; --I, ++At)
				{
					if (At >= Sizes.size() && !Repeat)
						return {};
					const auto Required = Sizes[std::min(At, Sizes.size() - 1)];
					if (Groups[I] != Required)
						return {};
				}
				if ((At < Sizes.size() || Repeat) && Groups[0] > Sizes[std::min(At, Sizes.size() - 1)])
					return {};
			}
			return Digits;
		}
	}
}

std::wstring TNumericUpDown::DisplayText() const
{
	return Detail::FormatSpinValue(GetValue().ToString(), Scale_, ThousandsSeparator_);
}

std::optional<TDecimal> Detail::TEditAccess::ReadValue(const TNumericUpDown& C, std::wstring_view Text)
{
	std::int64_t Parsed;
	try
	{
		std::wstring Number(Text);
		const auto Separator = Detail::LocaleText(LOCALE_SDECIMAL);
		if (C.ThousandsSeparator_)
		{
			const auto Group = Detail::LocaleText(LOCALE_STHOUSAND);
			if (!Group.empty() && Number.find(Group) != Number.npos)
			{
				const auto End = std::min(Text.find(Separator), Text.find_first_of(L"eE"));
				const auto Digits = Detail::SpinIntegerDigits(Text.substr(0, End), Group);
				if (!Digits || (End != Text.npos && Text.find(Group, End) != Text.npos))
					return {};
				Number.replace(0, End, *Digits);
			}
		}
		if (Separator != L".")
		{
			if (Number.find(L'.') != Number.npos)
				return {};
			const auto Point = Number.find(Separator);
			if (Point != Number.npos)
				Number.replace(Point, Separator.size(), L".");
		}
		Parsed = TDecimal::Parse(Number).Rescale(C.Scale_).GetCoefficient();
	}
	catch (const std::invalid_argument&)
	{
		return {};
	}
	catch (const std::out_of_range&)
	{
		return {};
	}
	return TDecimal{ std::clamp(Parsed, C.Min_, C.Max_), C.Scale_ };
}

bool TNumericUpDown::CommitText(std::wstring_view Text)
{
	const auto Next = Detail::TEditAccess::ReadValue(*this, Text);
	if (!Next)
		return false;
	SetValue(*Next);
	return true;
}

void TNumericUpDown::Step(int Direction)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (!Direction)
		return;
	const TComponentRef<TNumericUpDown> Self(*this);
	CommitText(GetEditText());
	if (!Self)
		return;
	SetValue({ StepSpinCoefficient(Value_, Min_, Max_, Increment_, Increment_ < 0 ? -std::int64_t{ Direction } : Direction), Scale_ });
}

TDomainUpDown::TDomainUpDown(TConstructionKey Key)
	: TCustomEditBox(Key)
{
}

const TStringList& TDomainUpDown::GetItems() const
{
	GetContext().CheckThread();
	return Items_;
}

void TDomainUpDown::SetItems(const TStringList& Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Value.GetCount() > INT_MAX)
		throw std::out_of_range("Too many domain spin items.");
	for (const auto& Item : Value.GetValues())
		if (Item.find_first_of(L"\r\n") != std::wstring::npos || Item.find(L'\0') != std::wstring::npos)
			throw std::invalid_argument("Domain spin items must be single-line strings.");
	const auto Previous = DisplayText();
	Items_ = Value;
	if (Index_ >= static_cast<int>(Items_.GetCount()))
		Index_ = -1;
	RefreshText();
	if (Previous != DisplayText() && IsApplicationReady())
		Detail::ApplicationCallback(
			[&]
			{
				GetOnChange().Invoke();
			});
}

int TDomainUpDown::GetItemIndex() const
{
	GetContext().CheckThread();
	return Index_;
}

void TDomainUpDown::SetItemIndex(int Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Value < -1 || (Value >= 0 && static_cast<std::size_t>(Value) >= Items_.GetCount()))
		throw std::out_of_range("Domain spin index is outside the item list.");
	const bool Changed = Index_ != Value;
	Index_ = Value;
	RefreshText();
	if (Changed && IsApplicationReady())
		Detail::ApplicationCallback(
			[&]
			{
				GetOnChange().Invoke();
			});
}

bool TDomainUpDown::GetWrap() const
{
	GetContext().CheckThread();
	return Wrap_;
}

void TDomainUpDown::SetWrap(bool Value)
{
	CheckMutable();
	Wrap_ = Value;
}

std::wstring TDomainUpDown::DisplayText() const
{
	return Index_ < 0 ? std::wstring{} : std::wstring(Items_.GetItem(Index_));
}

int TDomainUpDown::FindPrefix(std::wstring_view Text, int Start) const
{
	const auto Count = Items_.GetCount();
	if (Text.empty() || !Count)
		return -1;
	const auto First = Start < 0 ? Count - 1 : static_cast<std::size_t>(Start) % Count;
	for (std::size_t Offset = 0; Offset < Count; ++Offset)
	{
		const auto Index = (First + Offset) % Count;
		const auto Item = Items_.GetItem(Index);
		if (Text.size() <= Item.size() &&
			CompareStringOrdinal(Text.data(), static_cast<int>(Text.size()), Item.data(), static_cast<int>(Text.size()), TRUE) == CSTR_EQUAL)
			return static_cast<int>(Index);
	}
	return -1;
}

bool TDomainUpDown::CommitText(std::wstring_view Text)
{
	if (Text == DisplayText())
		return true;
	const auto Index = FindPrefix(Text, Index_);
	if (Index < 0 && !Text.empty())
		return false;
	SetItemIndex(Index);
	return true;
}

void TDomainUpDown::Step(int Direction)
{
	CheckMutable();
	const auto Count = static_cast<std::int64_t>(Items_.GetCount());
	if (!Count || !Direction)
		return;
	const auto Draft = GetEditText();
	if (Draft != DisplayText())
	{
		const auto Match = FindPrefix(Draft, Index_);
		if (Match >= 0)
		{
			SetItemIndex(Match);
			return;
		}
	}
	if (Index_ < 0)
	{
		if (Direction < 0)
			SetItemIndex(0);
		else if (Wrap_)
			SetItemIndex(static_cast<int>(Count) - 1);
		return;
	}
	const auto Offset = static_cast<std::int64_t>(Index_) - Direction;
	const auto Next = Wrap_ ? (Offset % Count + Count) % Count : std::clamp<std::int64_t>(Offset, 0, Count - 1);
	SetItemIndex(static_cast<int>(Next));
}
