#pragma once
#include <dcl/list_view_data.hpp>
#include <algorithm>
#include <set>

namespace Dcl
{
	struct TGesturePoint
	{
		int X = 0;
		int Y = 0;
		bool operator==(const TGesturePoint&) const = default;
	};

	struct TGestureDefinition
	{
		int GestureID = -1;
		std::wstring Name;
		int Deviation = 20;
		int ErrorMargin = 20;
		std::vector<TGesturePoint> Points;
		bool operator==(const TGestureDefinition&) const = default;
	};

	using TGestureDefinitions = Detail::TListRecords<TGestureDefinition>;

	inline void ValidateGestureDefinitions(const TGestureDefinitions& Definitions)
	{
		std::set<int> Ids;
		std::set<std::wstring_view> Names;
		for (const auto& G : Definitions.GetValues())
		{
			if (G.GestureID < -512 || G.GestureID >= 0 || !Ids.insert(G.GestureID).second)
				throw std::invalid_argument("Custom gesture IDs must be unique and between -512 and -1.");
			if (G.Name.empty() || G.Name.find(L'\0') != G.Name.npos || !Names.insert(G.Name).second)
				throw std::invalid_argument("A custom gesture requires a unique name.");
			if (G.Deviation < 0 || G.Deviation > 100 || G.ErrorMargin < 0 || G.ErrorMargin > 100)
				throw std::invalid_argument("Gesture tolerances must be percentages.");
			if (G.Points.empty() ||
				std::ranges::all_of(G.Points,
					[&](auto P)
					{
						return P == G.Points.front();
					}))
				throw std::invalid_argument("A gesture path requires two distinct points.");
		}
	}
} // namespace Dcl
