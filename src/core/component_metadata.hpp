#pragma once
#include <dcl/metadata.hpp>

namespace Dcl::Detail
{
	inline bool HasConfiguredPosition(const TClassDescriptor& Type)
	{
		if (!Type.FindProperty("Geometry"))
			return false;
		const auto* Value = Type.FindDefault("Geometry");
		return Value && std::holds_alternative<TChildGeometry>(std::get<TControlGeometry>(*Value));
	}

	inline bool HasConfiguredGeometry(const TClassDescriptor& Type)
	{
		return Type.FindProperty("Geometry") != nullptr;
	}

	// Exposed visibility remains an authoring property. Withheld visibility is
	// assigned by the containing control and governs its Design projection.
	inline bool DesignProjectionVisible(const TClassIdentity& Type, bool Assigned) noexcept
	{
		return Type.GetTraits().PublishesVisible || Assigned;
	}
}
