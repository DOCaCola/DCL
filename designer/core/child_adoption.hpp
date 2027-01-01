#pragma once
#include <dcl/designer_editing.hpp>
#include <span>

namespace Dcl::Detail
{
	// Completes a Design placement, paste or move inside its own transaction. An
	// adoption reference whose target is no longer its direct visual child is
	// cleared, and an empty adoption reference of an arrived component's new
	// visual parent is set to that component when the result stays valid.
	void AdoptChildren(TDocumentEdit& Edit, const TFormClassCatalog& Catalog, std::span<const std::string> Arrived);
}
