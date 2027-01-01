#pragma once
#include "../tools/form-bindings/load_operations.hpp"
#include <fstream>
#include <set>

namespace DclTests
{
	// Compile the same call expressions as the generator, including properties supplied by a visual parent.
	inline void WriteCompiledLoadChecks(const std::filesystem::path& Path)
	{
		const auto Set = Dcl::GetBuiltinFormComponents();
		std::ofstream Out(Path);
		Out.exceptions(std::ios::badbit | std::ios::failbit);
		Out << "#include <dcl/compiled_forms.hpp>\n";
		std::set<std::string> Headers;
		for (const auto& Binding : Set->GetBindings())
			Headers.emplace(Binding.Header);
		for (const auto& Header : Headers)
			Out << "#include <" << Header << ">\n";
		Out << "namespace {\nusing namespace Dcl;\n";
		const auto Value = [](const Dcl::TPropertyDescriptor& Property)
		{
			return "std::declval<const std::variant_alternative_t<" + std::to_string(static_cast<unsigned>(Property.GetKind())) +
				", TPropertyValue>&>()";
		};
		for (const auto& Binding : Set->GetBindings())
		{
			for (auto* Type : { Binding.Type, Binding.Type->GetChildProperties() })
			{
				if (!Type)
					continue;
				const auto Receiver = Type == Binding.Type ? Binding.CppType : "Dcl::TControl";
				std::set<std::string_view> Grouped;
				for (const auto* Group : Type->GetEffectiveGroups())
				{
					Out << "static_assert(requires(" << Receiver << "& Node) { " << DclBindings::GroupOperation(*Group) << "(Node";
					for (const auto& Member : Group->GetMembers())
					{
						Grouped.insert(Member);
						Out << ", " << Value(*Type->FindProperty(Member));
					}
					Out << "); }, \"" << Type->GetName() << '.' << Group->GetName() << "\");\n";
				}
				for (const auto* Property : Type->GetEffectiveProperties())
				{
					if (Property->GetRole() != Dcl::TPropertyRole::PersistentValue)
						continue;
					const std::string Read = DclBindings::ReadOperation(*Property, "Node");
					const auto Kind = Property->GetKind();
					Out << "static_assert(requires(" << Receiver << "& Node, TCompiledFormInspection& V) { ";
					if (Kind == Dcl::TValueKind::ComponentReference)
						Out << "V.Reference({}, " << Read << ".GetIdentity())";
					else if (Kind == Dcl::TValueKind::Integer || Kind == Dcl::TValueKind::Boolean)
						Out << "V.Number({}, TCompiledFormInspection::Integer(" << Read << "), 0)";
					else if (Kind == Dcl::TValueKind::String || Kind == Dcl::TValueKind::Utf16String)
						Out << "V.Text({}, " << Read << ", " << Value(*Property) << ")";
					else
						Out << "V.Property({}, " << Read << ", " << Value(*Property) << ")";
					Out << "; }, " << '"' << Type->GetName() << '.' << Property->GetName() << '"' << ");" << std::endl;
					if (Grouped.contains(Property->GetName()))
						continue;
					Out << "static_assert(requires(" << Receiver << "& Node";
					std::string Operation;
					if (Property->GetKind() == Dcl::TValueKind::ComponentReference)
					{
						const auto* Target = Property->GetReferenceType();
						if (Property->GetCompiledWrite() == Dcl::TCompiledFormWrite::Setter)
							Out << ", decltype(*Node.Get" << Property->GetName() << "().Get()) Target";
						else
							Out << ", Dcl::" << (Target ? Target->GetName() : "TComponent") << "& Target";
						Out << ", " << Binding.CppType << "& Parent";
						Operation = DclBindings::ReferenceOperation(*Property, "Node", "Target", "Parent");
					}
					else
						Operation = DclBindings::ScalarOperation(*Property, "Node", Value(*Property));
					Out << ") { " << Operation << "; }, \"" << Type->GetName() << '.' << Property->GetName() << "\");\n";
				}
			}
		}
		Out << "}\n";
	}
}
