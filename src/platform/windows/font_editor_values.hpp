#pragma once
#include <dcl/windows_dialogs.hpp>
#include <array>
#include <optional>
#include <string>
#include <string_view>

namespace Dcl::Detail
{
	inline TFontStyleSummary FontStyleSummary(const TFontValue& Value)
	{
		if (const auto* V = std::get_if<TExplicitFont>(&Value))
			return { V->Weight >= 700, V->Italic, V->Underline, V->StrikeOut };
		return {};
	}

	inline TCheckBoxState FontStyleState(std::optional<bool> Value)
	{
		return Value ? (*Value ? TCheckBoxState::Checked : TCheckBoxState::Unchecked) : TCheckBoxState::Grayed;
	}

	inline std::wstring FontPointText(int Points64)
	{
		auto Text = std::to_wstring(Points64 / 64);
		if (const auto Fraction = Points64 % 64)
		{
			auto Decimal = std::to_wstring(1000000 + Fraction * 15625).substr(1);
			while (Decimal.back() == L'0')
				Decimal.pop_back();
			Text += L"." + Decimal;
		}
		return Text;
	}

	struct TFontNumberInput
	{
		std::optional<int> Value;
		std::wstring Error;
	};

	inline std::wstring_view FontInputTrim(std::wstring_view Text)
	{
		while (!Text.empty() && Text.front() == L' ')
			Text.remove_prefix(1);
		while (!Text.empty() && Text.back() == L' ')
			Text.remove_suffix(1);
		return Text;
	}

	inline TFontNumberInput FontPointInput(std::wstring_view Text)
	{
		Text = FontInputTrim(Text);
		const auto Invalid = []() -> TFontNumberInput
		{
			return { {}, L"Enter a representable size of at least one point." };
		};
		const auto Dot = Text.find(L'.');
		auto WholeText = Text.substr(0, Dot);
		auto Fraction = Dot == Text.npos ? std::wstring_view{} : Text.substr(Dot + 1);
		if (WholeText.empty() || (Dot != Text.npos && Fraction.empty()))
			return Invalid();
		if (WholeText.find_first_not_of(L"0123456789") != Text.npos || Fraction.find_first_not_of(L"0123456789") != Text.npos)
			return Invalid();
		int Whole = 0;
		for (const auto C : WholeText)
		{
			Whole = Whole * 10 + C - L'0';
			if (Whole > INT_MAX / 64)
				return Invalid();
		}
		while (!Fraction.empty() && Fraction.back() == L'0')
			Fraction.remove_suffix(1);
		if (Whole < 1)
			return Invalid();
		int Millionths = 0;
		for (std::size_t I = 0; I < 6; ++I)
			Millionths = Millionths * 10 + (I < Fraction.size() ? Fraction[I] - L'0' : 0);
		const auto Below = Whole * 64 + Millionths * 64 / 1000000;
		if (Below == INT_MAX && (Fraction.size() > 6 || Millionths * 64 % 1000000))
			return Invalid();
		if (Fraction.size() > 6 || Millionths * 64 % 1000000)
			return { {},
				L"Point sizes use exact 1/64 pt steps. The nearest values are " + FontPointText(Below) + L" pt below and " +
					FontPointText(Below + 1) + L" pt above." };
		return { Below, {} };
	}

	struct TFontWeightChoice
	{
		int Value;
		std::wstring_view Name, Label;
	};

	inline constexpr std::array<TFontWeightChoice, 9> FontWeightChoices{ { { 100, L"Thin", L"Thin (100)" },
		{ 200, L"ExtraLight", L"ExtraLight (200)" }, { 300, L"Light", L"Light (300)" }, { 400, L"Normal", L"Normal (400)" },
		{ 500, L"Medium", L"Medium (500)" }, { 600, L"SemiBold", L"SemiBold (600)" }, { 700, L"Bold", L"Bold (700)" },
		{ 800, L"ExtraBold", L"ExtraBold (800)" }, { 900, L"Black", L"Black (900)" } } };

	inline std::wstring FontWeightText(int Weight)
	{
		for (const auto& Choice : FontWeightChoices)
			if (Choice.Value == Weight)
				return std::wstring(Choice.Label);
		return std::to_wstring(Weight);
	}

	inline TFontNumberInput FontWeightInput(std::wstring_view Text)
	{
		Text = FontInputTrim(Text);
		for (const auto& Choice : FontWeightChoices)
			if (Text == Choice.Name || Text == Choice.Label)
				return { Choice.Value, {} };
		const auto Invalid = []() -> TFontNumberInput
		{
			return { {}, L"Choose a named weight or enter an integer from 1 to 1000." };
		};
		if (Text.empty() || Text.find_first_not_of(L"0123456789") != Text.npos)
			return Invalid();
		int Weight = 0;
		for (const auto C : Text)
		{
			Weight = Weight * 10 + C - L'0';
			if (Weight > 1000)
				return Invalid();
		}
		return Weight ? TFontNumberInput{ Weight, {} } : Invalid();
	}
}
