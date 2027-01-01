#pragma once
#include <dcl/api.hpp>
#include <dcl/windows_tree.hpp>

namespace Dcl::Detail
{
	// Abandoned UI reconciliation batches retain the session reporting route.
	DCL_API void EndTreeUpdateNoThrow(TTreeView& Tree) noexcept;
}
