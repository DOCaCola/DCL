#pragma once
#include <dcl/persistence.hpp>

namespace Dcl::Detail
{
	// Form authoring tools read explicitly chosen files, including large inline pictures.
	inline constexpr TFormLimits AuthoringLimits{ .InputBytes = SIZE_MAX };
}
