#pragma once
#include <dcl/persistence.hpp>

namespace Dcl::Detail
{
	inline std::string UnavailableEditingReason(const TFormNode& Node, std::string_view Operation)
	{
		return "Cannot " + std::string(Operation) + " for " + Node.Name + " [" + Node.Id + "]: class " + Node.Class + " is unavailable.";
	}

	inline const TClassDescriptor& RequireEditingClass(const TFormClassCatalog& Catalog, const TFormNode& Node, std::string_view Operation)
	{
		const auto* Type = Catalog.Find(Node.Class);
		if (!Type)
			throw std::invalid_argument(UnavailableEditingReason(Node, Operation));
		return *Type;
	}

	// An integer layout value of a node: the authored value, or the class default
	// when the document omits it.
	inline std::int64_t LayoutInteger(const TFormNode& Node, const TClassDescriptor& Type, std::string_view Name)
	{
		const auto Authored = std::ranges::find(Node.Properties, Name, &TFormProperty::Name);
		if (Authored != Node.Properties.end())
			return std::get<std::int64_t>(Authored->Value);
		const auto* Default = Type.FindDefault(Name);
		return Default ? std::get<std::int64_t>(*Default) : 0;
	}
}
