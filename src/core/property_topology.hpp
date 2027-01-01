#pragma once
#include <dcl/metadata.hpp>

namespace Dcl::Detail
{
	// A private descriptor annotation uses the existing metadata extension slot.
	// Storage remains PersistentValue and the exported descriptor layout is unchanged.
	struct TLogicalOrderRole final : TPropertyPresentation
	{
		TRole GetRole() const noexcept override
		{
			return TRole::LogicalOrder;
		}
	};

	inline TPropertyDescriptor WithLogicalOrderRole(TPropertyDescriptor Property)
	{
		return Property.WithPresentation(std::make_shared<const TLogicalOrderRole>());
	}

	inline bool IsLogicalOrder(const TPropertyDescriptor& Property)
	{
		const auto* Presentation = Property.GetPresentation();
		return Presentation && Presentation->GetRole() == TPropertyPresentation::TRole::LogicalOrder;
	}

	inline bool IsLogicalTopology(const TClassDescriptor& Type, const TPropertyDescriptor& Property)
	{
		if (IsLogicalOrder(Property))
			return true;
		for (auto* Declaring = &Type; Declaring; Declaring = Declaring->GetBase())
		{
			if (Declaring->GetLogicalParentProperty() == Property.GetName())
				return true;
			if (const auto* Inherited = Declaring->FindProperty(Property.GetName()); Inherited && IsLogicalOrder(*Inherited))
				return true;
		}
		return false;
	}
}
