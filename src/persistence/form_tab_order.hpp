#pragma once
#include <dcl/persistence.hpp>
#include <algorithm>
#include <map>

namespace Dcl::Detail
{
	inline bool HasTabOrder(const TFormClassCatalog& Catalog, const TFormNode& Node)
	{
		for (auto* Type = Catalog.Find(Node.Class); Type; Type = Type->GetBase())
			if (Type->GetName() == "TWinControl")
				return true;
		return false;
	}

	inline auto& TabOrderField(auto& Node)
	{
		return std::get<std::int64_t>(std::ranges::find(Node.Properties, "TabOrder", &TFormProperty::Name)->Value);
	}

	// Nodes are in ownership (creation) order after normalization. An omitted index takes
	// the next unoccupied slot, so a partially authored list preserves its relative order.
	inline void ResolveTabOrders(TFormDocumentData& Data, const TFormClassCatalog& Catalog)
	{
		std::map<std::string_view, std::vector<TFormNode*>> Families;
		for (auto& Node : Data.Nodes)
		{
			if (!HasTabOrder(Catalog, Node))
				continue;
			if (Node.Parent.Id)
				Families[*Node.Parent.Id].push_back(&Node);
			else
				TabOrderField(Node) = -1;
		}
		for (auto& [Parent, Children] : Families)
		{
			std::vector<TFormNode*> Explicit;
			for (auto* Child : Children)
				if (TabOrderField(*Child) != -1)
					Explicit.push_back(Child);
			std::ranges::stable_sort(Explicit, {},
				[](const TFormNode* Node)
				{
					return TabOrderField(*Node);
				});
			std::vector<bool> Taken(Children.size());
			std::int64_t Lower = 0;
			std::int64_t Upper = static_cast<std::int64_t>(Children.size() - Explicit.size());
			for (auto* Child : Explicit)
			{
				// Leave room for later entries when a fragment or copied node repeats an index.
				auto& Index = TabOrderField(*Child);
				Index = std::clamp(Index, Lower, Upper);
				Taken[Index] = true;
				Lower = Index + 1;
				++Upper;
			}
			std::size_t Next = 0;
			for (auto* Child : Children)
			{
				auto& Index = TabOrderField(*Child);
				if (Index != -1)
					continue;
				while (Taken[Next])
					++Next;
				Index = Next++;
			}
		}
	}
}
