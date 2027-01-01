#pragma once
#include <dcl/gesture_values.hpp>

namespace Dcl::Detail
{
	TGestureDefinitions ReadGestureLibrary(std::string_view Utf8);
	std::string WriteGestureLibrary(const TGestureDefinitions& Definitions);
}
