#pragma once
#include <dcl/metadata.hpp>

namespace Dcl::Detail
{
	// A private descriptor annotation for a component reference that names one
	// direct visual child of its own component. The Design placement, paste and
	// move transactions fill an empty reference with the arriving child; loading
	// never fills it. Storage remains PersistentValue.
	struct TChildAdoptionRole final : TPropertyPresentation
	{
		TRole GetRole() const noexcept override
		{
			return TRole::ChildAdoption;
		}
	};

	inline bool IsChildAdoption(const TPropertyDescriptor& Property)
	{
		const auto* Presentation = Property.GetPresentation();
		return Property.GetKind() == TValueKind::ComponentReference && Presentation &&
			Presentation->GetRole() == TPropertyPresentation::TRole::ChildAdoption;
	}
}
