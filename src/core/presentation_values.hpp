#pragma once
#include <dcl/api.hpp>
#include <dcl/font.hpp>
#include <dcl/color.hpp>
#include <dcl/accessibility.hpp>
#include <string_view>
#include <array>

namespace Dcl::Detail
{
	DCL_API void ValidateFontValue(const TFontValue&);
	DCL_API void ValidateColorValue(const TColorValue&);
	DCL_API std::string_view SystemColorName(TSystemColor);
	DCL_API std::array<char, 7> RgbColorHex(TRgbColor);
	DCL_API void ValidateAccessibleText(const TAccessibleText&);
	DCL_API std::string_view AccessibleRoleName(TAccessibleRole);
}
