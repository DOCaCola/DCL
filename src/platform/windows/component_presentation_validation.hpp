#pragma once
#include <dcl/component_presentation.hpp>
#include <dcl/metadata.hpp>

namespace Dcl::Detail
{
	DCL_API void ValidateComponentPresentation(const TClassRegistry&, const TClassDescriptor&, const DclDesigner::TComponentPresentation&);
}
