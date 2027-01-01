#pragma once
#include <dcl/windows_metadata_rows.hpp>

namespace Dcl
{
	struct TContentColorMetadata
	{
		std::vector<TPropertyDescriptor> Properties;
		std::vector<TPropertyAssignment> Defaults;
		std::vector<TPropertyGroupDescriptor> Groups;
	};

	DCL_API TContentColorMetadata MakeContentColorMetadata(std::optional<TContentColorDefaults>);
}
