#pragma once
#include <dcl/designer_editing.hpp>

namespace DclDesigner
{
	enum class TShellFullReason
	{
		None,
		Initial,
		Topology,
		Opaque,
		Document,
		Namespace,
		Noncontiguous,
		StaleView,
		Recovery,
		Unavailable,
		Provider,
		MissingProvider,
		InPlaceRefused,
		InPlaceCallbackFailure,
		Count
	};

	struct TShellEffectPlan
	{
		TShellFullReason FullReason = TShellFullReason::Initial;
		bool Browser = true, Selector = true, Tray = true, Properties = true, Events = true;
		bool Adornments = true, Accessibility = true;
		std::vector<std::string> Affected;
		bool InPlace = false;
		std::size_t AppliedGroups = 0, Recreations = 0, DeferredGroups = 0, RetryPasses = 0;
		std::string Provider;
	};
}
