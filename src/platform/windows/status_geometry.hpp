#pragma once
#include <dcl/geometry.hpp>
#include <dcl/windows_bars.hpp>

namespace Dcl::Detail
{
	inline void ProjectStatusBarPanelEdges(const TStatusBarPanelCollection& Panels, TDpi Dpi, int ClientWidthPixels, std::span<int> Edges)
	{
		if (Edges.size() != Panels.GetCount())
			throw std::invalid_argument("Status edge storage differs from panel count.");
		int Edge = 0;
		std::size_t I = 0;
		for (const auto& Panel : Panels.GetValues())
		{
			if (Panel.Width == -1)
				Edges[I++] = -1;
			else
			{
				Edge += Panel.Width;
				const auto EdgePixels = LogicalToPixels(TLogicalPoint{ Edge, 0 }, Dpi).X;
				Edges[I++] = std::min(ClientWidthPixels, EdgePixels);
			}
		}
	}

	inline std::vector<int> ProjectStatusBarPanelEdges(const TStatusBarPanelCollection& Panels, TDpi Dpi, int ClientWidthPixels)
	{
		std::vector<int> Edges(Panels.GetCount());
		ProjectStatusBarPanelEdges(Panels, Dpi, ClientWidthPixels, Edges);
		return Edges;
	}
}
