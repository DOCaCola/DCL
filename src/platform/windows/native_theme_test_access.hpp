#pragma once
#include "native_theme_access.hpp"

namespace Dcl::Detail
{
	struct TNativeThemeTestAccess
	{
		DCL_API static std::shared_ptr<const TNativeThemeView> View(const TCustomControl&);
		DCL_API static bool Current(const TCustomControl&, const std::shared_ptr<const TNativeThemeView>&);
	};
}
