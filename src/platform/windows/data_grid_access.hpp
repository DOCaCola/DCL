#pragma once
#include <dcl/windows_grids.hpp>

namespace Dcl::Detail
{
	struct TGridPeerAccess
	{
		static std::uint64_t Revision(const TDrawGrid&);
		static void Select(TDrawGrid&, TGridCoord, const TGridSelection&, TAccessibleOperation);
		static std::wstring Text(const TDrawGrid&, TGridCoord);
	};
} // namespace Dcl::Detail
