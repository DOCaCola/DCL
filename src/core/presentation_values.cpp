#include "presentation_values.hpp"
#include <dcl/paint_values.hpp>
#include <dcl/scroll_bar_value.hpp>
#include <array>
#include <stdexcept>
#include <type_traits>

namespace Dcl::Detail
{
	void ValidateAccessibleText(const TAccessibleText& Value)
	{
		if (std::holds_alternative<TAutomaticAccessibleText>(Value))
			return;
		const auto& Text = std::get<TExplicitAccessibleText>(Value).Text;
		for (std::size_t I = 0; I < Text.size(); ++I)
		{
			const auto C = Text[I];
			if (!C)
				throw std::invalid_argument("Accessible text contains a null character.");
			if (C >= 0xd800 && C <= 0xdbff)
			{
				if (++I == Text.size() || Text[I] < 0xdc00 || Text[I] > 0xdfff)
					throw std::invalid_argument("Accessible text contains invalid Unicode.");
			}
			else if (C >= 0xdc00 && C <= 0xdfff)
				throw std::invalid_argument("Accessible text contains invalid Unicode.");
		}
	}

	std::string_view AccessibleRoleName(TAccessibleRole Value)
	{
		constexpr std::array<std::string_view, 34> Names{ "Auto", "Window", "Pane", "Group", "Text", "Button", "Edit", "ComboBox", "List", "ListItem",
			"Tree", "TreeItem", "Tab", "TabItem", "MenuBar", "Menu", "MenuItem", "ToolBar", "StatusBar", "Separator", "Slider", "ProgressBar",
			"Table", "DataItem", "Header", "HeaderItem", "RadioButton", "CheckBox", "Spinner", "Image", "Calendar", "Link", "DataGrid", "ScrollBar" };
		const auto Index = static_cast<unsigned>(Value);
		if (Index >= Names.size())
			throw std::invalid_argument("Unknown accessible role.");
		return Names[Index];
	}

	void ValidateFontValue(const TFontValue& Value)
	{
		std::visit(
			[](const auto& Font)
			{
				if constexpr (std::is_same_v<std::decay_t<decltype(Font)>, TExplicitFont>)
				{
					if (Font.Family.empty() || Font.Family.size() > 31)
						throw std::invalid_argument("Font family requires 1..31 UTF-16 units.");
					for (std::size_t I = 0; I < Font.Family.size(); ++I)
					{
						const auto C = Font.Family[I];
						if (!C)
							throw std::invalid_argument("Font family contains a null character.");
						if (C >= 0xd800 && C <= 0xdbff)
						{
							if (++I == Font.Family.size() || Font.Family[I] < 0xdc00 || Font.Family[I] > 0xdfff)
								throw std::invalid_argument("Font family contains invalid Unicode.");
						}
						else if (C >= 0xdc00 && C <= 0xdfff)
							throw std::invalid_argument("Font family contains invalid Unicode.");
					}
					if (Font.PointSize64 < 64)
						throw std::out_of_range("A font must be at least one point.");
					if (Font.Weight < 1 || Font.Weight > 1000)
						throw std::out_of_range("Font weight requires 1..1000.");
				}
			},
			Value);
	}

	std::string_view SystemColorName(TSystemColor Value)
	{
		constexpr std::array<std::string_view, 12> Names{ "Window", "WindowText", "ControlFace", "ControlText", "Highlight", "HighlightText",
			"GrayText", "InfoBackground", "InfoText", "HotText", "Shadow", "Light" };
		const auto Index = static_cast<unsigned>(Value);
		if (Index >= Names.size())
			throw std::invalid_argument("Unknown system color role.");
		return Names[Index];
	}

	void ValidateColorValue(const TColorValue& Value)
	{
		std::visit(
			[](const auto& Color)
			{
				if constexpr (std::is_same_v<std::decay_t<decltype(Color)>, TSystemColor>)
					(void)SystemColorName(Color);
			},
			Value);
	}

	std::array<char, 7> RgbColorHex(TRgbColor Value)
	{
		constexpr char Hex[] = "0123456789ABCDEF";
		return { '#', Hex[Value.Red >> 4], Hex[Value.Red & 15], Hex[Value.Green >> 4], Hex[Value.Green & 15], Hex[Value.Blue >> 4],
			Hex[Value.Blue & 15] };
	}
}

namespace Dcl::Detail
{
	void ValidatePenValue(const TPenValue& Value)
	{
		ValidateColorValue(Value.Color);
		if (Value.Width < 0)
			throw std::out_of_range("Pen width must be nonnegative.");
		if (static_cast<unsigned>(Value.Style) > static_cast<unsigned>(TPenStyle::InsideFrame))
			throw std::invalid_argument("Unknown pen style.");
		if (static_cast<unsigned>(Value.Mode) > static_cast<unsigned>(TPenMode::White))
			throw std::invalid_argument("Unknown pen mode.");
	}

	void ValidateBrushValue(const TBrushValue& Value)
	{
		ValidateColorValue(Value.Color);
		if (static_cast<unsigned>(Value.Style) > static_cast<unsigned>(TBrushStyle::DiagCross))
			throw std::invalid_argument("Unknown brush style.");
	}

	void ValidateControlScrollBarValue(const TControlScrollBarValue& Value)
	{
		if (Value.Increment < 1 || Value.Increment > 32767)
			throw std::out_of_range("Scroll bar Increment requires 1..32767.");
		if (Value.Margin < 0 || Value.Margin > 65535)
			throw std::out_of_range("Scroll bar Margin requires 0..65535.");
		if (Value.Range < 0)
			throw std::out_of_range("Scroll bar Range must be nonnegative.");
	}
}
