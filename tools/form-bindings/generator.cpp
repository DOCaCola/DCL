#include "generator.hpp"
#include "../../src/forms/dock_requirement.hpp"
#include "../../src/forms/cpp_names.hpp"
#include <map>
#include <dcl/windows.hpp>
#include <dcl/windows_widgets.hpp>
#include <dcl/windows_menus.hpp>
#include <dcl/windows_bars.hpp>
#include <dcl/windows_pages.hpp>
#include <dcl/windows_layout.hpp>
#include <dcl/windows_tree.hpp>
#include <dcl/windows_list_view.hpp>
#include <dcl/windows_dialogs.hpp>
#include <dcl/windows_property_grid.hpp>
#include <dcl/package_abi.h>
#include <algorithm>
#include <array>
#include <limits>
#include <set>

namespace DclBindings
{
	Error::Error(std::string_view Phase, std::string_view Path, std::string_view Detail)
		: std::runtime_error(std::string(Phase) + " at " + std::string(Path) + ": " + std::string(Detail))
	{
	}

	namespace
	{
		void Require(bool Yes, std::string_view Path, std::string_view Detail)
		{
			if (!Yes)
			{
				throw Error("bindings", Path, Detail);
			}
		}
	} // namespace

	void CheckIdentifier(std::string_view Name, std::string_view Path)
	{
		constexpr std::string_view Keywords =
			" alignas alignof and and_eq asm auto bitand bitor bool break case catch char char8_t char16_t char32_t "
			"class compl concept const consteval constexpr constinit const_cast continue co_await co_return co_yield "
			"decltype default delete do double dynamic_cast else enum explicit export extern false float for friend "
			"goto if inline int long mutable namespace new noexcept not not_eq nullptr operator or or_eq private "
			"protected public register reinterpret_cast requires return short signed sizeof static static_assert "
			"static_cast struct switch template this thread_local throw true try typedef typeid typename union "
			"unsigned using virtual void volatile wchar_t while xor xor_eq ";
		const auto Letter = [](char C)
		{
			return (C >= 'a' && C <= 'z') || (C >= 'A' && C <= 'Z');
		};
		Require(!Name.empty() && Letter(Name.front()) && Name.find("__") == Name.npos &&
				std::ranges::all_of(Name,
					[&](char C)
					{
						return Letter(C) || (C >= '0' && C <= '9') || C == '_';
					}) &&
				Keywords.find(" " + std::string(Name) + " ") == Keywords.npos,
			Path, "Expected a non-reserved C++ identifier: " + std::string(Name));
	}

	Dcl::TFormClassCatalog Catalog()
	{
		return Dcl::GetBuiltinFormComponents()->GetCatalog();
	}

	std::string Marker(std::string_view Unit)
	{
		return "// dcl_form_bindings format=1 unit=" + std::string(Unit) + "\n";
	}

	namespace
	{
		struct UnsignedLess
		{
			bool operator()(std::string_view A, std::string_view B) const
			{
				return std::lexicographical_compare(A.begin(), A.end(), B.begin(), B.end(),
					[](char X, char Y)
					{
						return static_cast<unsigned char>(X) < static_cast<unsigned char>(Y);
					});
			}
		};

		std::string Hex(std::string_view Bytes)
		{
			constexpr char Digits[] = "0123456789ABCDEF";
			std::string Out;
			Out.reserve(Bytes.size() * 4);
			for (unsigned char C : Bytes)
			{
				Out += R"(\x)";
				Out += Digits[C >> 4];
				Out += Digits[C & 15];
			}
			return Out;
		}

		struct Output
		{
			std::string Bytes;

			void Add(std::string_view Text)
			{
				Bytes.append(Text);
			}
		};
	} // namespace

	// Keep large pictures out of compiler initializer lists. A table of
	// bounded literals also avoids a generated function call per block.
	std::string ByteReader(std::string_view Name, std::string_view Bytes)
	{
		const auto Size = Bytes.size();
		std::string Code = "\n\t\tinline std::string " + std::string(Name) +
			"()\n\t\t{\n"
			"\t\t\tstruct TBlock { const char* Data; std::size_t Size, Count; };\n"
			"\t\t\tstatic constexpr TBlock Blocks[]{\n";
		while (!Bytes.empty())
		{
			// Align blocks to whole BGR, BGRA and Base64 groups.
			const auto Block = Bytes.substr(0, 3072);
			std::size_t Count = 0;
			do
			{
				Bytes.remove_prefix(Block.size());
				++Count;
			}
			while (Bytes.starts_with(Block));
			Code += "\t\t\t\t{\n";
			for (std::size_t I = 0; I < Block.size(); I += 32)
			{
				const auto Line = Block.substr(I, 32);
				const bool Plain = std::ranges::all_of(Line,
					[](unsigned char C)
					{
						return C >= ' ' && C <= '~' && C != '"' && C != '\\' && C != '?';
					});
				Code += "\t\t\t\t\t\"";
				Code += Plain ? std::string(Line) : Hex(Line);
				Code += "\"\n";
			}
			Code += "\t\t\t\t\t, " + std::to_string(Block.size()) + ", " + std::to_string(Count) + "\n\t\t\t\t},\n";
		}
		return Code + "\t\t\t};\n\t\t\tstd::string Bytes;\n\t\t\tBytes.reserve(" + std::to_string(Size) +
			");\n\t\t\tfor (const auto& Block : Blocks)\n\t\t\t\tfor (std::size_t I = 0; I < Block.Count; ++I)\n"
			"\t\t\t\t\tBytes.append(Block.Data, Block.Size);\n\t\t\treturn Bytes;\n\t\t}\n";
	}

	std::string Render(const Dcl::TFormDocument& Document, std::string Unit, const Dcl::TFormComponentSet& Components, OutputKind Kind,
		const Dcl::TEmbeddedForm* Source, std::string* Library)
	{
		CheckIdentifier(Unit, "/output");
		const auto& Types = Components.GetCatalog();
		const auto Normal = Dcl::NormalizeForm(Document, Types, Dcl::Detail::AuthoringLimits);
		const auto& Data = Normal.GetData();
		const auto Root = std::find_if(Data.Nodes.begin(), Data.Nodes.end(),
			[&](const auto& N)
			{
				return N.Id == Data.Root;
			});
		Require(Root->Class == "TForm" || Root->Class == "TFrame" || Root->Class == "TDataModule", "/root",
			"Binding root must be TForm, TFrame or TDataModule");
		std::vector<const Dcl::TFormNode*> Fields;
		std::set<std::string> Names;
		const std::set<std::string> Direct(Root->Components.begin(), Root->Components.end());
		std::map<std::string, Dcl::TEventSignature, UnsignedLess> Signatures;
		std::set<std::string> ArgumentHeaders;
		std::map<std::string, std::string> Paths{ { Root->Id, "/root" } };
		for (const auto& N : Data.Nodes)
		{
			const auto Path = Paths.at(N.Id);
			for (std::size_t I = 0; I < N.Components.size(); ++I)
				Paths.emplace(N.Components[I], Path + "/components/" + std::to_string(I));
			Require(Components.FindClass(N.Class) != nullptr, Path, "Missing C++ class mapping: " + N.Class);
			if (!N.Name.empty())
				CheckIdentifier(N.Name, Path + "/name");
			if (Direct.contains(N.Id) && !N.Name.empty())
			{
				Require(Names.insert(N.Name).second, Path, "Duplicate field: Field_" + N.Name);
				Fields.push_back(&N);
			}
			for (const auto& E : N.Events)
			{
				const auto EventPath = Path + "/events/" + E.Name;
				CheckIdentifier(E.Symbol, EventPath);
				if (!E.ReceiverId.empty())
					continue;
				const auto* Event = Types.Find(N.Class)->FindEvent(E.Name);
				const auto& Signature = Event->GetSignature();
				const auto [It, Inserted] = Signatures.emplace(E.Symbol, Signature);
				Require(Inserted || It->second == Signature, EventPath, "Symbol has incompatible event signatures: " + E.Symbol);
				for (const auto& P : Signature.GetParameters())
				{
					Require(!P.Type.empty(), EventPath, "Missing public C++ argument type recipe: " + E.Symbol);
					std::string_view Base = P.Type;
					if (Base.starts_with("const "))
						Base.remove_prefix(6);
					if (Base.ends_with('&'))
						Base.remove_suffix(1);
					const std::set<std::string_view> Builtins{ "bool", "char", "wchar_t", "char16_t", "char32_t", "signed char", "unsigned char",
						"short", "unsigned short", "int", "unsigned int", "long", "unsigned long", "long long", "unsigned long long", "float",
						"double", "long double" };
					if (!Builtins.contains(Base))
					{
						Dcl::Detail::ValidateCppTypeName(Base);
						Dcl::Detail::ValidateCppHeader(P.Header);
					}
					else
						Require(P.Header.empty(), EventPath, "A built-in argument recipe cannot require a header.");
					if (!P.Header.empty())
						ArgumentHeaders.insert(P.Header);
				}
			}
		}
		const auto SignatureLine =
			[](std::string Prefix, const Dcl::TEventSignature& Signature, std::string_view Suffix, std::string_view Continuation)
		{
			std::size_t Columns = Prefix.size() + 3 * std::ranges::count(Prefix, '\t');
			for (const auto& Parameter : Signature.GetParameters())
			{
				if (Columns + 2 + Parameter.Type.size() + Suffix.size() > 150)
				{
					Prefix += ",\n";
					Prefix += Continuation;
					Columns = Continuation.size() * 4;
				}
				else
				{
					Prefix += ", ";
					Columns += 2;
				}
				Prefix += Parameter.Type;
				Columns += Parameter.Type.size();
			}
			Prefix += Suffix;
			return Prefix;
		};
		std::ranges::sort(Fields, {}, &Dcl::TFormNode::Name);
		if (Kind == OutputKind::HandlerDeclarations)
		{
			Output Declarations;
			Declarations.Add(Marker(Unit));
			Declarations.Add("// Include in the public section of the behavior class.\n");
			for (const auto& [Symbol, Signature] : Signatures)
				Declarations.Add(SignatureLine("void Handle_" + Symbol + "(Dcl::TComponent&", Signature, ");", "\t") + "\n");
			return std::move(Declarations.Bytes);
		}
		const auto Payload = Source ? Source->Bytes : Dcl::WriteForm(Normal, Types, Dcl::Detail::AuthoringLimits);
		Output Out;
		Out.Add(Marker(Unit));
		const auto Abi = std::to_string(DCL_PACKAGE_ABI_REVISION);
		Out.Add("// schema=" + std::to_string(Data.Version) + " package_abi=" + Abi +
			"\n"
			"#pragma once\n#include <dcl/forms.hpp>\n#include <dcl/form_components.hpp>\n#include <dcl/package_abi.h>\n#include <array>\n");
		Out.Add("#include <dcl/compiled_forms.hpp>\n");
		std::set<std::string> Headers{ "dcl/forms.hpp" };
		for (const auto& Binding : Components.GetBindings())
			if (std::any_of(Data.Nodes.begin(), Data.Nodes.end(),
					[&](const auto& Node)
					{
						return Node.Class == Binding.Type->GetName();
					}) &&
				Headers.insert(Binding.Header).second)
				Out.Add("#include <" + Binding.Header + ">\n");
		for (const auto& Node : Data.Nodes)
		{
			const auto& Binding = *Components.FindClass(Node.Class);
			if (!Binding.FactoryHeader.empty())
				ArgumentHeaders.insert(Binding.FactoryHeader);
			if (!Binding.DefaultFactory && Binding.FactorySymbol.empty())
				throw Error("compiled form", Node.Name, "Factory override requires a static construction symbol and header for " + Node.Class);
		}
		for (const auto& Header : ArgumentHeaders)
			if (Headers.insert(Header).second)
				Out.Add("#include <" + Header + ">\n");
		Out.Add("#include <concepts>\n#include <string>\n#include <string_view>\n\n");
		Out.Add("static_assert(DCL_PACKAGE_ABI_REVISION == " + Abi + "u, \"Generated form requires DCL package ABI " + Abi + ".\");\n\n");
		Out.Add("namespace DclForm_" + Unit + "\n{\n\tnamespace Detail\n\t{\n");
		// Keep the compiler's chunk size independent of the width of the generated source.
		const auto EmitLiteral = [&](std::string_view Bytes, std::string_view Indent, std::string_view Prefix, std::string_view Suffix)
		{
			constexpr std::size_t BytesPerLine = 32;
			for (std::size_t I = 0; I < Bytes.size(); I += BytesPerLine)
			{
				Out.Add(Indent);
				Out.Add(Prefix);
				Out.Add("\"" + Hex(Bytes.substr(I, BytesPerLine)) + "\"");
				if (I + BytesPerLine >= Bytes.size())
					Out.Add(Suffix);
				Out.Add("\n");
			}
		};
		std::map<std::filesystem::path, std::string> Frames;
		const auto Collect = [&](auto&& Self, const Dcl::TFormDocument& Host, const std::filesystem::path& Directory) -> void
		{
			for (const auto& Node : Host.GetData().Nodes)
			{
				if (!Node.Frame || !Node.InheritedFrom.empty())
					continue;
				const auto& Frame = *Node.Frame;
				const auto File =
					(Directory / std::filesystem::path(std::u8string_view(reinterpret_cast<const char8_t*>(Frame.File.data()), Frame.File.size())))
						.lexically_normal();
				const auto [At, Inserted] =
					Frames.emplace(File, Source ? Source->ReadFrame(File) : Dcl::WriteForm(*Frame.Definition, Types, Dcl::Detail::AuthoringLimits));
				if (Inserted)
					Self(Self, *Frame.Definition, File.parent_path());
			}
		};
		Collect(Collect, Normal, {});
		// Count the actual typed payloads, including values inherited from embedded frames.
		TFormData Values;
		auto Compiled = RenderCompiled(Normal, Components, &Values);
		auto Size = Payload.size() + Values.Binary.size() + Values.Wide.size();
		for (const auto& Entry : Frames)
			Size += Entry.second.size();
		if (Size > UINT32_MAX)
			throw Error("form data", Unit, "Form data exceeds the 32-bit COFF archive offset range");
		const bool External = Size > 64 * 1024;
		std::string Documents;
		const auto EmitSource = [&](const std::string& Name, std::string_view Bytes)
		{
			const auto Offset = TFormData::Append(Documents, Bytes);
			Out.Add("\n\t\tinline std::string " + Name + "()\n\t\t{\n\t\t\treturn { DocumentData + " + std::to_string(Offset) + ", " +
				std::to_string(Bytes.size()) + " };\n\t\t}\n");
		};
		const auto DeclarationPoint = Out.Bytes.size();
		if (External)
			EmitSource("DocumentBytes", Payload);
		else
		{
			for (std::size_t P = 0, I = 0; P < Payload.size(); P += 1024, ++I)
			{
				const auto Chunk = std::string_view(Payload).substr(P, 1024);
				const auto Declaration = "inline constexpr char Chunk_" + std::to_string(I) + "[] =";
				if (8 + Declaration.size() + 4 + Chunk.size() * 4 <= 150)
				{
					Out.Add("\t\t" + Declaration + " \"" + Hex(Chunk) + "\";\n");
				}
				else
				{
					Out.Add("\t\t" + Declaration + "\n");
					EmitLiteral(Chunk, "\t\t\t", "", ";");
				}
			}
			const auto Chunks = (Payload.size() + 1023) / 1024;
			for (std::size_t G = 0; G < Chunks; G += 64)
			{
				Out.Add("\n\t\tinline void Append_" + std::to_string(G / 64) + "(std::string& Bytes)\n\t\t{\n");
				for (std::size_t I = G; I < (std::min)(G + 64, Chunks); ++I)
				{
					Out.Add("\t\t\tBytes.append(Chunk_" + std::to_string(I) + ", " +
						std::to_string((std::min)(std::size_t{ 1024 }, Payload.size() - I * 1024)) + ");\n");
				}
				Out.Add("\t\t}\n");
			}
			Out.Add("\n\t\tinline std::string DocumentBytes()\n\t\t{\n\t\t\tstd::string Bytes;\n\t\t\tBytes.reserve(" +
				std::to_string(Payload.size()) + ");\n");
			for (std::size_t G = 0; G < Chunks; G += 64)
				Out.Add("\t\t\tAppend_" + std::to_string(G / 64) + "(Bytes);\n");
			Out.Add("\t\t\treturn Bytes;\n\t\t}\n");
		}
		std::size_t Index = 0;
		for (const auto& [File, Bytes] : Frames)
		{
			if (External)
			{
				EmitSource("FrameBytes_" + std::to_string(Index++), Bytes);
				continue;
			}
			Out.Add("\n\t\tinline std::string FrameBytes_" + std::to_string(Index++) + "()\n\t\t{\n\t\t\tstd::string Bytes;\n\t\t\tBytes.reserve(" +
				std::to_string(Bytes.size()) + ");\n");
			for (std::size_t I = 0; I < Bytes.size(); I += 1024)
			{
				const auto Chunk = std::string_view(Bytes).substr(I, 1024);
				Out.Add("\t\t\tBytes.append(\n");
				EmitLiteral(Chunk, "\t\t\t\t", "", ",");
				Out.Add("\t\t\t\t" + std::to_string(Chunk.size()) + ");\n");
			}
			Out.Add("\t\t\treturn Bytes;\n\t\t}\n");
		}
		if (External)
		{
			std::string Declarations = "#if !defined(_M_X64) || defined(_M_ARM64EC)\n#error Compiled form data requires an x64 target.\n#endif\n";
			auto Archive = FormLibrary(Unit, Documents, Values, Declarations);
			if (Library)
				*Library = std::move(Archive);
			Out.Bytes.insert(DeclarationPoint, Declarations);
		}
		else if (!Values.Binary.empty() || !Values.Wide.empty())
			Compiled = RenderCompiled(Normal, Components, nullptr);
		Out.Add("\t}\n\n");
		Out.Add("\tinline std::shared_ptr<const Dcl::TFormComponentSet> MakeComponentSet()\n\t{\n\t\tconst std::array Entries{\n");
		std::vector<const Dcl::TFormComponentBinding*> Registrations;
		for (const auto& Binding : Components.GetBindings())
			if (std::any_of(Data.Nodes.begin(), Data.Nodes.end(),
					[&](const auto& Node)
					{
						return Node.Class == Binding.Type->GetName();
					}))
				Registrations.push_back(&Binding);
		const auto Depth = [](const Dcl::TClassDescriptor* Type)
		{
			std::size_t Count = 0;
			for (; Type; Type = Type->GetBase())
				++Count;
			return Count;
		};
		std::sort(Registrations.begin(), Registrations.end(),
			[&](const auto* A, const auto* B)
			{
				const auto Left = Depth(A->Type), Right = Depth(B->Type);
				return Left != Right ? Left < Right : UnsignedLess{}(A->Type->GetName(), B->Type->GetName());
			});
		for (const auto* Binding : Registrations)
		{
			std::string Factory;
			if (!Binding->FactorySymbol.empty())
				Factory = ", &" + Binding->FactorySymbol + ", \"" + Binding->FactorySymbol + "\", \"" + Binding->FactoryHeader + "\"";
			Out.Add("\t\t\tDcl::MakeFormComponentRegistration<" + Binding->CppType + ">(\"" + Binding->CppType + "\", \"" + Binding->Header + "\"" +
				Factory + "),\n");
		}
		if (std::ranges::any_of(Data.Nodes,
				[&](const auto& Node)
				{
					const auto Requirement = Dcl::Detail::DockRequirement(Node, *Types.Find(Node.Class));
					return !Requirement.empty();
				}))
			Out.Add(
				"\t\t};\n\t\tauto Set = std::make_shared<Dcl::TFormComponentSet>(Dcl::TExactFormComponents{}, Entries);\n\t\tSet->EnableDocking();\n\t\treturn Set;\n\t}\n\n");
		else
			Out.Add("\t\t};\n\t\treturn std::make_shared<const Dcl::TFormComponentSet>(Dcl::TExactFormComponents{}, Entries);\n\t}\n\n");
		Out.Add(Compiled);
		Out.Add("\tinline Dcl::TEmbeddedForm GetSource()\n\t{\n");
		if (Frames.empty())
		{
			Out.Add("\t\treturn { Detail::DocumentBytes(), {} };\n");
		}
		else
		{
			Out.Add("\t\tconst auto Read = [](const std::filesystem::path& File) -> std::string\n\t\t{\n");
			Index = 0;
			for (const auto& [File, Bytes] : Frames)
			{
				const auto Key = File.generic_u8string();
				const std::string_view Text(reinterpret_cast<const char*>(Key.data()), Key.size());
				const auto Condition = "if (File == std::filesystem::path(u8\"" + Hex(Text) + "\"))";
				if (12 + Condition.size() <= 150)
				{
					Out.Add("\t\t\t" + Condition + "\n");
				}
				else
				{
					Out.Add("\t\t\tif (File == std::filesystem::path(\n");
					EmitLiteral(Text, "\t\t\t\t", "u8", "))");
				}
				Out.Add("\t\t\t{\n\t\t\t\treturn Detail::FrameBytes_" + std::to_string(Index++) + "();\n\t\t\t}\n");
			}
			Out.Add("\t\t\tthrow std::invalid_argument(\"Unknown embedded frame.\");\n\t\t};\n\t\treturn { Detail::DocumentBytes(), Read };\n");
		}
		Out.Add("\t}\n\n\tstruct Fields\n\t{\n");
		for (const auto* F : Fields)
			Out.Add("\t\tDcl::TComponentRef<" + Components.FindClass(F->Class)->CppType + "> Field_" + F->Name + ";\n");
		Out.Add("\t};\n\n");
		if (Root->Class == "TFrame")
			Out.Add("\tclass Frame : public Dcl::TFrame\n\t{\n\tpublic:\n\t\tusing Dcl::TFrame::TFrame;\n\t\tFields FormFields;\n\t};\n\n");
		Out.Add("\ttemplate<class T>\n\tvoid Register(T&, Dcl::THandlerTable<T>& Table)\n\t{\n\t\t(void)Table;\n");
		for (const auto& [Symbol, Signature] : Signatures)
		{
			Out.Add("\t\tstatic_assert(\n");
			Out.Add(SignatureLine("\t\t\trequires { requires Dcl::TEventMember<T, &T::Handle_" + Symbol, Signature, ">; },", "\t\t\t\t") + "\n");
			Out.Add("\t\t\t\"Handle_" + Symbol + " must be accessible, unambiguous and match the exact event member signature\");\n");
			Out.Add("\t\tTable.template Register<&T::Handle_" + Symbol + ">(\"" + Symbol + "\");\n");
		}
		Out.Add("\t}\n\n\ttemplate<class T>\n\tvoid BindFields(T& Root, const Dcl::TFormLookup&)\n\t{\n"
				"\t\tstatic_assert(std::same_as<decltype(Root.FormFields), Fields>, \"FormFields must be the generated Fields type\");\n"
				"\t\tFields Candidate;\n");
		for (const auto* F : Fields)
		{
			Out.Add("\t\tCandidate.Field_" + F->Name + " = Dcl::GetFormComponent<" + Components.FindClass(F->Class)->CppType + ">(Root, \"" +
				F->Name + "\");\n");
		}
		Out.Add("\t\tRoot.FormFields = Candidate;\n\t}\n\n\ttemplate<class T>\n\tauto MakeAdapter()\n"
				"\t{\n\t\treturn Dcl::TTypedFormRuntimeAdapter<T>(&Register<T>, &BindFields<T>);\n\t}\n}\n");
		return std::move(Out.Bytes);
	}
} // namespace DclBindings
