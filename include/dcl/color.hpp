#pragma once
#include <cstdint>
#include <variant>

namespace Dcl
{
	struct TParentColor
	{
		bool operator==(const TParentColor&) const = default;
	};
	enum class TSystemColor
	{
		Window,
		WindowText,
		ControlFace,
		ControlText,
		Highlight,
		HighlightText,
		GrayText,
		InfoBackground,
		InfoText,
		HotText,
		Shadow,
		Light
	};

	struct TContentColorDefaults
	{
		TSystemColor Background = TSystemColor::ControlFace, Text = TSystemColor::ControlText;
		bool operator==(const TContentColorDefaults&) const = default;
	};

	struct TRgbColor
	{
		std::uint8_t Red = 0, Green = 0, Blue = 0;
		bool operator==(const TRgbColor&) const = default;
	};

	using TColorValue = std::variant<TParentColor, TSystemColor, TRgbColor>;
}
