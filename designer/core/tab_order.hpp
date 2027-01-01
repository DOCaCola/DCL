#pragma once
#include "../../src/persistence/form_tab_order.hpp"

namespace Dcl::Detail
{
	inline std::vector<TFormNode*> TabSiblings(
		TFormDocumentData& Data, const TFormClassCatalog& Catalog, std::string_view Parent, const TFormNode* Exclude = nullptr)
	{
		std::vector<TFormNode*> Siblings;
		for (auto& Node : Data.Nodes)
			if (&Node != Exclude && Node.Parent.Id == Parent && HasTabOrder(Catalog, Node))
				Siblings.push_back(&Node);
		std::ranges::sort(Siblings, {},
			[](const TFormNode* Node)
			{
				return TabOrderField(*Node);
			});
		return Siblings;
	}

	inline void NumberTabSiblings(const std::vector<TFormNode*>& Siblings)
	{
		for (std::size_t Index = 0; Index < Siblings.size(); ++Index)
			TabOrderField(*Siblings[Index]) = Index;
	}

	inline void MoveTabEntry(TFormDocumentData& Data, const TFormClassCatalog& Catalog, TFormNode& Target, std::int64_t Position)
	{
		if (!Target.Parent.Id)
		{
			TabOrderField(Target) = -1;
			return;
		}
		auto Siblings = TabSiblings(Data, Catalog, *Target.Parent.Id, &Target);
		const auto Index = std::clamp<std::int64_t>(Position, 0, Siblings.size());
		Siblings.insert(Siblings.begin() + Index, &Target);
		NumberTabSiblings(Siblings);
	}
}
