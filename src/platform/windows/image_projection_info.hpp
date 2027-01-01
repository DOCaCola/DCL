#pragma once
#include <dcl/geometry.hpp>
#include <dcl/image_collection.hpp>

namespace Dcl::Detail
{
	struct TImageProjectionInfo
	{
		TPixelSize SourcePixels, TargetPixels;
		TImageKind SourceKind;
		std::size_t DestinationDependentPixels;

		bool Resampled() const noexcept
		{
			return SourcePixels != TargetPixels;
		}
	};
}
