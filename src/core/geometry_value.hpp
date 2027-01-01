#pragma once
#include <dcl/geometry.hpp>

namespace Dcl::Detail
{
	DCL_API void ValidateControlGeometryValue(const TControlGeometry&);
	DCL_API void ValidateControlGeometryShape(const TControlGeometry&, const TControlGeometry& ClassDefault);
	DCL_API void ValidatePixelBounds(TPixelBounds);
}
