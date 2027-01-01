#pragma once
#include "native_content_colors.hpp"

namespace Dcl::Detail
{
	struct TNativeContentTestAccess
	{
		DCL_API static std::shared_ptr<const TNativeContentColors> View(const TWinControl&);
		DCL_API static unsigned ConsumerCount(const TWinControl&);
		DCL_API static std::unique_ptr<TPreparedPropertyWrite> Prepare(TControl&, bool Text, const TColorValue&);
		DCL_API static std::shared_ptr<const void> PrepareParent(TControl&, TWinControl*);
	};
}
