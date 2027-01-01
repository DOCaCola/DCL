#pragma once
#include <dcl/accessibility.hpp>
#include <windows.h>
#include <ole2.h>
#include <UIAutomation.h>
#include <oleacc.h>

namespace Dcl::Detail
{
	struct TAccessibleProtocolPattern
	{
		PATTERNID Pattern;
		PROPERTYID Available;
	};

	DCL_API const TAccessibleProtocolPattern& AccessibleProtocolPattern(TAccessiblePattern);
	DCL_API std::optional<TAccessiblePattern> AccessiblePatternFromProtocol(PATTERNID);
	std::optional<TAccessiblePattern> AccessiblePatternFromAvailability(PROPERTYID);
	DCL_API CONTROLTYPEID AccessibleControlType(TAccessibleRole);
	DCL_API long AccessibleLegacyRole(TAccessibleRole);
	DCL_API long AccessibleLegacyState(const TAccessibleSnapshot&);
	// Initializes a fresh COM output. Reference-valued properties belong to the binding.
	DCL_API bool ReadAccessibleProperty(const TAccessibleSnapshot&, PROPERTYID, VARIANT&);
}
