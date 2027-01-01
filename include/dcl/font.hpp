#pragma once
#include <string>
#include <variant>

namespace Dcl
{
	struct TParentFont
	{
		bool operator==(const TParentFont&) const = default;
	};

	struct TSystemMessageFont
	{
		bool operator==(const TSystemMessageFont&) const = default;
	};

	struct TExplicitFont
	{
		std::wstring Family;
		int PointSize64 = 0, Weight = 0;
		bool Italic = false, Underline = false, StrikeOut = false;
		bool operator==(const TExplicitFont&) const = default;
	};

	using TFontValue = std::variant<TParentFont, TSystemMessageFont, TExplicitFont>;
}
