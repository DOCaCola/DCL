#pragma once
#include <dcl/api.hpp>
#include <dcl/windows_pages.hpp>

namespace Dcl::Detail
{
	// Prepare every ancestor choice before publishing inert Design view navigation.
	// This never changes configured ActivePage and invokes no application code.
	DCL_API void PreviewPages(std::span<const TComponentRef<TTabSheet>> Sheets);
}
