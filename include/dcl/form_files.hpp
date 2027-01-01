#pragma once
#include <dcl/api.hpp>
#include <dcl/persistence.hpp>
#include <filesystem>

namespace Dcl
{
	DCL_API void SaveFormFile(const std::filesystem::path& Path, const TFormDocument& Document, const TFormClassCatalog& Catalog,
		const TFormLimits& Limits = {}, TFormDocumentPolicy Policy = TFormDocumentPolicy::Strict);
	DCL_API TFormDocument ReadFormFile(const std::filesystem::path& Path, const TFormClassCatalog& Catalog, const TFormLimits& Limits = {},
		TFormDocumentPolicy Policy = TFormDocumentPolicy::Strict);
}
