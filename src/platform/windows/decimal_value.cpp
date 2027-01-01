#include <dcl/windows_edits.hpp>
#include <limits>
#include <stdexcept>

namespace Dcl
{
	TDecimal::TDecimal(std::int64_t Coefficient, unsigned Scale)
		: Coefficient_(Coefficient)
		, Scale_(Scale)
	{
		if (Scale > 9)
			throw std::out_of_range("Decimal scale must be between zero and nine.");
	}

	TDecimal TDecimal::Parse(std::wstring_view Text)
	{
		const bool Negative = Text.starts_with(L'-');
		if (Negative || Text.starts_with(L'+'))
			Text.remove_prefix(1);
		const auto Limit = static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)()) + Negative;
		std::uint64_t Magnitude = 0;
		std::int64_t Scale = 0;
		if (const auto Marker = Text.find_first_of(L"eE"); Marker != Text.npos)
		{
			auto Exponent = Text.substr(Marker + 1);
			Text = Text.substr(0, Marker);
			const bool NegativeExponent = Exponent.starts_with(L'-');
			if (NegativeExponent || Exponent.starts_with(L'+'))
				Exponent.remove_prefix(1);
			if (Exponent.empty())
				throw std::invalid_argument("Missing decimal exponent.");
			for (const auto C : Exponent)
			{
				if (C < L'0' || C > L'9')
					throw std::invalid_argument("Invalid decimal exponent.");
				if (Scale > (std::numeric_limits<int>::max)() / 10)
					throw std::out_of_range("Decimal exponent exceeds the supported range.");
				Scale = Scale * 10 + (C - L'0');
			}
			if (!NegativeExponent)
				Scale = -Scale;
		}
		bool Fraction = false, Digit = false;
		for (const wchar_t C : Text)
		{
			if (C == L'.' && !Fraction)
			{
				Fraction = true;
				continue;
			}
			if (C < L'0' || C > L'9')
				throw std::invalid_argument("Invalid decimal digit.");
			const auto D = static_cast<unsigned>(C - L'0');
			if (Magnitude > (Limit - D) / 10)
				throw std::out_of_range("Decimal coefficient exceeds int64.");
			Magnitude = Magnitude * 10 + D;
			if (Fraction)
				++Scale;
			Digit = true;
		}
		if (!Digit)
			throw std::invalid_argument("Decimal value requires at least one digit.");
		if (Scale > 9)
			throw std::out_of_range("Too many decimal places.");
		if (!Magnitude && Scale < 0)
			Scale = 0;
		while (Scale < 0)
		{
			if (Magnitude > Limit / 10)
				throw std::out_of_range("Decimal coefficient exceeds int64.");
			Magnitude *= 10;
			++Scale;
		}
		const auto Value = Negative && Magnitude ? -static_cast<std::int64_t>(Magnitude - 1) - 1 : static_cast<std::int64_t>(Magnitude);
		return { Value, static_cast<unsigned>(Scale) };
	}

	std::wstring TDecimal::ToString() const
	{
		const auto Bits = static_cast<std::uint64_t>(Coefficient_);
		auto Digits = std::to_wstring(Coefficient_ < 0 ? std::uint64_t{} - Bits : Bits);
		if (Scale_)
		{
			if (Digits.size() <= Scale_)
				Digits.insert(0, 1 + Scale_ - Digits.size(), L'0');
			Digits.insert(Digits.size() - Scale_, 1, L'.');
		}
		if (Coefficient_ < 0)
			Digits.insert(0, 1, L'-');
		return Digits;
	}

	TDecimal TDecimal::Rescale(unsigned Scale) const
	{
		if (Scale > 9)
			throw std::out_of_range("Decimal scale must be between zero and nine.");
		auto Value = Coefficient_;
		for (auto I = Scale_; I < Scale; ++I)
		{
			if (Value > (std::numeric_limits<std::int64_t>::max)() / 10 || Value < (std::numeric_limits<std::int64_t>::min)() / 10)
				throw std::out_of_range("Decimal coefficient exceeds int64 at the requested scale.");
			Value *= 10;
		}
		for (auto I = Scale; I < Scale_; ++I)
		{
			if (Value % 10)
				throw std::invalid_argument("Requested scale cannot represent the decimal exactly.");
			Value /= 10;
		}
		return { Value, Scale };
	}
} // namespace Dcl
