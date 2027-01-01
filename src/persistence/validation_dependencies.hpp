#pragma once
#include <dcl/persistence.hpp>

namespace Dcl::Detail
{
	struct TFormValidationDependency
	{
		std::string Consumer = "", Dependency = "", Rule = "";
		TFormValidationDependency() = default;

		TFormValidationDependency(std::string_view Consumer, std::string_view Dependency, std::string_view Rule)
			: Consumer(Consumer)
			, Dependency(Dependency)
			, Rule(Rule)
		{
		}

		TFormValidationDependency(const TFormValidationDependency&) = default;
		bool operator==(const TFormValidationDependency&) const = default;
	};

	struct TFormValidationResult
	{
		TFormDocument Document;
		std::vector<TFormValidationDependency> Dependencies;
	};

	// The same normalization driver records which consumer requested each missing
	// dependency. The designer uses this data before publishing its private preview.
	DCL_API TFormValidationResult NormalizePreservedWithDependencies(const TFormDocument&, const TFormClassCatalog&, const TFormLimits&);
}
