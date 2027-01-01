#pragma once
#include <dcl/windows_metadata_rows.hpp>

namespace Dcl::Detail
{
	std::shared_ptr<const TPropertyPresentation> IntegerRangePresentation(std::string_view Min, std::string_view Max, std::string_view Step = {});
	std::shared_ptr<const TPropertyPresentation> CheckedItemsPresentation();
	std::shared_ptr<const TPropertyPresentation> CheckedIndicesPresentation();
	std::shared_ptr<const TPropertyPresentation> SystemHeadingFontPresentation();
	std::shared_ptr<const TPropertyPresentation> ContentColorPresentation(TSystemColor SemanticDefault);
} // namespace Dcl::Detail
