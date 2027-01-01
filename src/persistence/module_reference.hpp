#pragma once
#include <dcl/persistence.hpp>
#include <algorithm>

namespace Dcl::Detail
{
	inline bool RequiresCommandRoot(const TClassDescriptor& Type)
	{
		for (auto* Base = &Type; Base; Base = Base->GetBase())
		{
			const auto Name = Base->GetName();
			if (Name == "TActionManager" || Name == "TPopupActionBar")
				return true;
		}
		return false;
	}

	// An inherited value uses the frame's imports. An override belongs to the host.
	inline bool InheritsReference(
		const TFormDocumentData& Data, const TFormNode& Node, std::string_view Property, const TDocumentReference& Reference)
	{
		const auto Base = InheritedFrameValues(Data, Node);
		if (!Base)
			return false;
		const auto It = std::ranges::find(Base->Properties, Property, &TFormProperty::Name);
		if (It == Base->Properties.end())
			return false;
		const auto* Target = std::get_if<TDocumentReference>(&It->Value);
		return Target && *Target == Reference;
	}
}
