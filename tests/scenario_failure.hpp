#pragma once
#include "test_support.hpp"

namespace DclTests
{
	template<class F>
	bool CountScenarioAbort(F&& Function, unsigned& FailureCount)
	{
		const auto Before = FailureCount;
		try
		{
			Function();
		}
		catch (const TScenarioFailure&)
		{
			if (FailureCount == Before)
				++FailureCount;
			return true;
		}
		return false;
	}
}
