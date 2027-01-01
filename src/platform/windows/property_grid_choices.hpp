#pragma once
#include <dcl/windows_property_grid.hpp>

namespace Dcl::Detail
{
	struct TPropertyGridChoicesAccess
	{
		using TSource = std::vector<TMetadataChoice> (*)(TComponent&, std::string_view);
		DCL_API static void SetSource(TPropertyGrid&, TComponent&, TSource);
		DCL_API static std::span<const TMetadataChoice> EditingChoices(const TPropertyGrid&);
	};
}
