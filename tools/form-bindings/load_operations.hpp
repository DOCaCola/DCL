#pragma once
#include "generator.hpp"

namespace DclBindings
{
	inline std::string ReadOperation(const Dcl::TPropertyDescriptor& Property, const std::string& Node)
	{
		const std::string Getter(Property.GetCompiledRead());
		switch (Property.GetCompiledWrite())
		{
			case Dcl::TCompiledFormWrite::RelativeEdge:
				return "Dcl::TCompiledFormReads::RelativeEdge(" + Node + ", " + std::to_string(Property.GetCompiledArgument()) + ")";
			case Dcl::TCompiledFormWrite::RelativeRelation:
				return "Dcl::TCompiledFormReads::RelativeRelation(" + Node + ", " + std::to_string(Property.GetCompiledArgument()) + ")";
			default:
				if (Getter.empty())
					return Node + ".Get" + std::string(Property.GetName()) + "()";
				if (Getter.find("::") != std::string::npos)
					return Getter + "(" + Node + ")";
				return Node + "." + Getter + "()";
		}
	}

	inline std::string GroupOperation(const Dcl::TPropertyGroupDescriptor& Group)
	{
		return "Dcl::TCompiledFormWrites::" + std::string(Group.GetName());
	}

	inline std::string ScalarOperation(const Dcl::TPropertyDescriptor& Property, const std::string& Node, const std::string& Value)
	{
		const std::string Name(Property.GetName());
		switch (Property.GetCompiledWrite())
		{
			case Dcl::TCompiledFormWrite::RelativeEdge:
				return "Dcl::TCompiledFormWrites::RelativeEdge(" + Node + ", " + std::to_string(Property.GetCompiledArgument()) + ", " + Value + ")";
			case Dcl::TCompiledFormWrite::Operation:
				return "Dcl::TCompiledFormWrites::" + Name + "(" + Node + ", " + Value + ")";
			case Dcl::TCompiledFormWrite::Setter:
			{
				const auto Argument =
					Property.GetKind() == Dcl::TValueKind::Integer ? "static_cast<decltype(" + Node + ".Get" + Name + "())>(" + Value + ")" : Value;
				return Node + ".Set" + Name + "(" + Argument + ")";
			}
			default:
				throw Error("compiled form", Name, "Missing scalar load operation");
		}
	}

	inline std::string ReferenceOperation(
		const Dcl::TPropertyDescriptor& Property, const std::string& Node, const std::string& Target, const std::string& Parent)
	{
		const std::string Name(Property.GetName());
		if (Property.GetCompiledWrite() == Dcl::TCompiledFormWrite::RelativeRelation)
			return Parent + ".SetRelation(" + Node + ", static_cast<Dcl::TRelativeRelation>(" + std::to_string(Property.GetCompiledArgument()) +
				"), &" + Target + ")";
		if (Property.GetCompiledWrite() == Dcl::TCompiledFormWrite::Operation)
			return "Dcl::TCompiledFormWrites::" + Name + "(" + Node + ", " + Target + ")";
		return Node + ".Set" + Name + "(decltype(" + Node + ".Get" + Name + "())(" + Target + "))";
	}
}
