#pragma once
#include <dcl/api.hpp>
#include <windows.h>
#include <array>

namespace Dcl::Detail
{
	// Private read-only observation; it never initializes native classes.
	struct TStartupObservation
	{
		unsigned Calls;
		DWORD Classes;
		bool Succeeded;
		std::array<unsigned, 3> ClassLeases; // Native sessions retaining each custom registration.
	};

	struct TStartupTestAccess
	{
		DCL_API static TStartupObservation Observe();
	};
}
