#pragma once
#include <dcl/persistence.hpp>
#include <dcl/windows.hpp>
#include <algorithm>

namespace Dcl::Detail
{
	// Normalized frame instances include their inherited values and local overrides.
	inline std::string_view DockRequirement(const TFormNode& Node, const TClassDescriptor& Type)
	{
		if (!Type.IsA(TControl::StaticIdentity()))
			return {};
		constexpr std::string_view Fields[]{ "DragKind", "DragMode", "DockSite", "UseDockManager", "UndockWidth", "UndockHeight", "LRDockWidth",
			"TBDockHeight" };
		for (auto Name : Fields)
		{
			if (!Type.FindProperty(Name))
				continue;
			const auto Found = std::ranges::find(Node.Properties, Name, &TFormProperty::Name);
			const auto Enabled = [](const auto& Value)
			{
				if (const auto* Flag = std::get_if<bool>(&Value))
					return *Flag;
				const auto* Number = std::get_if<std::int64_t>(&Value);
				return Number && *Number != 0;
			};
			if (Found != Node.Properties.end())
			{
				if (Enabled(Found->Value))
					return Name;
			}
			else if (const auto* Default = Type.FindDefault(Name); Default && Enabled(*Default))
				return Name;
		}
		return {};
	}
}
