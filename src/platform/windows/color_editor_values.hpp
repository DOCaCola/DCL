#pragma once
#include "native_color.hpp"
#include <array>
#include <optional>
#include <string>
#include <string_view>

namespace Dcl::Detail
{
	struct TColorRoleChoice
	{
		TSystemColor Value;
		std::wstring_view Label;
	};

	inline constexpr std::array<TColorRoleChoice, 12> ColorRoleChoices{ { { TSystemColor::Window, L"Window" },
		{ TSystemColor::WindowText, L"Window text" }, { TSystemColor::ControlFace, L"Control face" }, { TSystemColor::ControlText, L"Control text" },
		{ TSystemColor::Highlight, L"Highlight" }, { TSystemColor::HighlightText, L"Highlight text" }, { TSystemColor::GrayText, L"Gray text" },
		{ TSystemColor::InfoBackground, L"Information background" }, { TSystemColor::InfoText, L"Information text" },
		{ TSystemColor::HotText, L"Hot text" }, { TSystemColor::Shadow, L"Shadow" }, { TSystemColor::Light, L"Light" } } };

	inline std::wstring ColorRgbText(TRgbColor Value)
	{
		constexpr wchar_t Hex[] = L"0123456789ABCDEF";
		std::wstring Result = L"#";
		for (const auto Channel : std::array{ Value.Red, Value.Green, Value.Blue })
		{
			Result += Hex[Channel >> 4];
			Result += Hex[Channel & 15];
		}
		return Result;
	}

	inline std::wstring_view ColorInputTrim(std::wstring_view Text)
	{
		while (!Text.empty() && Text.front() == L' ')
			Text.remove_prefix(1);
		while (!Text.empty() && Text.back() == L' ')
			Text.remove_suffix(1);
		return Text;
	}

	inline std::optional<TRgbColor> ColorHexInput(std::wstring_view Text)
	{
		Text = ColorInputTrim(Text);
		if (Text.size() != 7 || Text[0] != L'#')
			return {};
		unsigned Value = 0;
		for (const auto C : Text.substr(1))
		{
			unsigned Digit;
			if (C >= L'0' && C <= L'9')
				Digit = C - L'0';
			else if (C >= L'A' && C <= L'F')
				Digit = C - L'A' + 10;
			else if (C >= L'a' && C <= L'f')
				Digit = C - L'a' + 10;
			else
				return {};
			Value = (Value << 4) | Digit;
		}
		return TRgbColor{ static_cast<std::uint8_t>(Value >> 16), static_cast<std::uint8_t>(Value >> 8), static_cast<std::uint8_t>(Value) };
	}

	inline std::optional<std::uint8_t> ColorByteInput(std::wstring_view Text)
	{
		Text = ColorInputTrim(Text);
		if (Text.empty() || Text.size() > 3)
			return {};
		unsigned Value = 0;
		for (const auto C : Text)
		{
			if (C < L'0' || C > L'9')
				return {};
			Value = Value * 10 + C - L'0';
		}
		if (Value > 255)
			return {};
		return static_cast<std::uint8_t>(Value);
	}

	inline std::wstring ColorValueText(const TColorValue& Value)
	{
		if (std::holds_alternative<TParentColor>(Value))
			return L"Parent";
		if (const auto* Rgb = std::get_if<TRgbColor>(&Value))
			return ColorRgbText(*Rgb);
		const auto Role = std::get<TSystemColor>(Value);
		(void)NativeSystemColorIndex(Role);
		return L"System: " + std::wstring(ColorRoleChoices[static_cast<unsigned>(Role)].Label);
	}

	inline std::optional<COLORREF> ColorEditorPreview(const TColorValue& Value, const std::optional<TColorValue>& Parent,
		const std::optional<TSystemColor>& Semantic, const TNativeColorEnvironment& Environment)
	{
		const auto Resolved = std::holds_alternative<TParentColor>(Value) ? Parent : std::optional(Value);
		if (!Resolved)
			return {};
		if (Environment.HighContrast)
		{
			if (!Semantic)
				return {};
			return ProjectNativeColor(*Resolved, *Semantic, Environment).Color;
		}
		return ResolveNativeColorToken(*Resolved, Environment);
	}
}
