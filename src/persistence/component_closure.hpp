#pragma once
#include <dcl/persistence.hpp>
#include <algorithm>

namespace Dcl::Detail
{
	// Linked follows exclusive references, whose targets travel with their referrer.
	enum class TClosureRelations : unsigned
	{
		Ownership = 0,
		Visual = 1,
		Logical = 2,
		Linked = 4
	};

	inline TClosureRelations operator|(TClosureRelations A, TClosureRelations B)
	{
		return static_cast<TClosureRelations>(static_cast<unsigned>(A) | static_cast<unsigned>(B));
	}
	enum class TClosureOrder
	{
		OwnedThenRelated,
		Document
	};

	inline const TFormNode& ClosureNode(const TFormDocument& D, std::string_view Id)
	{
		const auto& Nodes = D.GetData().Nodes;
		const auto At = std::find_if(Nodes.begin(), Nodes.end(),
			[&](const auto& N)
			{
				return N.Id == Id;
			});
		if (At == Nodes.end())
			throw std::invalid_argument("Unknown component ID.");
		return *At;
	}

	inline std::optional<std::string_view> LogicalParent(const TFormNode& N, const TFormClassCatalog& Catalog)
	{
		const auto* Type = Catalog.Find(N.Class);
		if (!Type)
			return {};
		const auto Key = Type->GetLogicalParentProperty();
		if (Key.empty())
			return {};
		for (const auto& P : N.Properties)
			if (P.Name == Key)
			{
				const auto& R = std::get<TDocumentReference>(P.Value);
				return R.Id ? std::optional<std::string_view>(*R.Id) : std::nullopt;
			}
		return {};
	}

	// The targets of a node's exclusive references.
	inline std::vector<std::string> ExclusiveTargets(const TFormNode& N, const TFormClassCatalog& Catalog)
	{
		std::vector<std::string> Targets(0);
		const auto* Type = Catalog.Find(N.Class);
		if (!Type)
			return Targets;
		for (const auto& P : N.Properties)
		{
			const auto* Property = Type->FindProperty(P.Name);
			const auto* Reference = std::get_if<TDocumentReference>(&P.Value);
			if (Property && Reference && Reference->Id && Property->GetReferenceLink() == TReferenceLink::Exclusive)
				Targets.push_back(*Reference->Id);
		}
		return Targets;
	}

	inline std::vector<std::string> ComponentClosure(const TFormDocument& D, const TFormClassCatalog& Catalog,
		std::span<const std::string_view> Roots, TClosureRelations Relations, TClosureOrder Order = TClosureOrder::OwnedThenRelated)
	{
		const auto Flags = static_cast<unsigned>(Relations);
		std::vector<std::string> Result;
		Result.reserve(D.GetData().Nodes.size());
		const auto Include = [&](std::string_view Id)
		{
			if (std::find(Result.begin(), Result.end(), Id) == Result.end())
				Result.emplace_back(ClosureNode(D, Id).Id);
		};
		for (const auto Id : Roots)
			Include(Id);
		for (std::size_t I = 0; I < Result.size(); ++I)
		{
			const auto Id = Result[I];
			const auto& N = ClosureNode(D, Id);
			const auto Related = [&](const TFormNode& Child)
			{
				return ((Flags & 1) && Child.Parent.Id == Id) || ((Flags & 2) && LogicalParent(Child, Catalog) == Id);
			};
			if (Order == TClosureOrder::OwnedThenRelated)
			{
				for (const auto& Child : N.Components)
					Include(Child);
				for (const auto& Child : D.GetData().Nodes)
					if (Related(Child))
						Include(Child.Id);
			}
			else
				for (const auto& Child : D.GetData().Nodes)
					if (std::find(N.Components.begin(), N.Components.end(), Child.Id) != N.Components.end() || Related(Child))
						Include(Child.Id);
			if (Flags & 4)
			{
				for (const auto& Target : ExclusiveTargets(N, Catalog))
					Include(Target);
			}
		}
		return Result;
	}
}
