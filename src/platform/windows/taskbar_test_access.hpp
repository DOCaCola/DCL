#pragma once
#include <dcl/api.hpp>
#include <shobjidl.h>

namespace Dcl::Detail
{
	// Substitute the shell interface on the test UI thread only.
	struct TTaskbarTestAccess
	{
		using TCreate = HRESULT (*)(ITaskbarList3**);
		DCL_API static void SetFactory(TCreate) noexcept;
	};
}
