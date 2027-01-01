#pragma once
#include <dcl/api.hpp>
#include <dcl/persistence.hpp>

namespace Dcl
{
	// A copied reference whose target lies outside the fragment. The copied value is
	// empty, and Path names the target by its owner-qualified name in the source
	// root: the component names from the root down to the target, joined by dots.
	struct TFragmentExternalReference
	{
		bool operator==(const TFragmentExternalReference&) const = default;
		std::string Component;
		std::string Property;
		std::string Path;
	};

	// An ownership root copied through an exclusive reference keeps its owner,
	// named by its owner-qualified path in the source root.
	struct TFragmentLinkedOwner
	{
		bool operator==(const TFragmentLinkedOwner&) const = default;
		std::string Component;
		std::string Owner;
	};

	struct TFormFragment
	{
		bool operator==(const TFormFragment& Other) const
		{
			return Format == Other.Format && Version == Other.Version && Nodes == Other.Nodes && ZOrder == Other.ZOrder &&
				OwnershipRoots == Other.OwnershipRoots && SelectionRoots == Other.SelectionRoots && VisualRoots == Other.VisualRoots &&
				ExternalReferences == Other.ExternalReferences && LinkedOwners == Other.LinkedOwners;
		}

		std::string Format = "DCL.ComponentFragment";
		static constexpr std::int64_t CurrentVersion = 10;
		std::int64_t Version = CurrentVersion;
		std::vector<TFormNode> Nodes;
		std::vector<TFormZOrder> ZOrder;
		std::vector<std::string> OwnershipRoots, SelectionRoots, VisualRoots;
		std::vector<TFragmentExternalReference> ExternalReferences = std::vector<TFragmentExternalReference>(0);
		std::vector<TFragmentLinkedOwner> LinkedOwners = std::vector<TFragmentLinkedOwner>(0);
		std::vector<TFormUnresolvedRule> Unresolved = std::vector<TFormUnresolvedRule>(0);
	};

	DCL_API TFormFragment NormalizeFragment(
		const TFormFragment&, const TFormClassCatalog&, const TFormLimits& = {}, TFormDocumentPolicy = TFormDocumentPolicy::Strict);
	DCL_API TFormFragment ReadFragment(
		std::string_view, const TFormClassCatalog&, const TFormLimits& = {}, TFormDocumentPolicy = TFormDocumentPolicy::Strict);
	DCL_API std::string WriteFragment(
		const TFormFragment&, const TFormClassCatalog&, const TFormLimits& = {}, TFormDocumentPolicy = TFormDocumentPolicy::Strict);
}
