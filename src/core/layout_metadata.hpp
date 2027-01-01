#pragma once
#include <dcl/component_graph.hpp>

namespace Dcl::Detail
{
	inline constexpr std::string_view LayoutAlignName = "Align", LayoutVisibleName = "Visible";
	inline constexpr std::int64_t LayoutClientAlignment = 5;

	inline void ValidateLayoutGraph(const TComponentGraphNode& Node, const TComponentGraphView& View)
	{
		const auto Client = [](const TComponentGraphNode& N)
		{
			return N.RequireClass("LayoutGraph").GetLayoutCapabilities().AlignMask &&
				std::get<std::int64_t>(N.GetValue(LayoutAlignName, "LayoutGraph")) == LayoutClientAlignment &&
				std::get<bool>(N.GetValue(LayoutVisibleName, "LayoutGraph"));
		};
		if (!Node.Parent || !Client(Node))
			return;
		const auto& Parent = View.Find(*Node.Parent);
		if (Parent.IsClassAvailable() && Parent.RequireClass("LayoutGraph").GetLayoutCapabilities().ManagesChildren)
			return;
		for (const auto& Other : View.Nodes)
			if (Other.Id != Node.Id && Other.Parent == Node.Parent)
			{
				if (!Other.IsClassAvailable())
				{
					View.Defer(Other, "LayoutGraph");
					continue;
				}
				if (Client(Other))
					throw TComponentGraphError(
						TComponentGraphErrorKind::Property, Node.Id, LayoutAlignName, "A layout parent permits one visible Client child.");
			}
	}
}
