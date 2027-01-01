#include <dcl/form_bindings.hpp>
#include <dcl/component_packages.hpp>
#include "../../src/platform/windows/package_options.hpp"
#include "generator.hpp"
#include <algorithm>
#include <array>
#include <iostream>

namespace
{
	std::string Utf8(const std::filesystem::path& Path)
	{
		const auto Text = Path.u8string();
		return { reinterpret_cast<const char*>(Text.data()), Text.size() };
	}
} // namespace

int Dcl::RunFormBindings(int Argc, wchar_t** Argv, TFormComponentSetFactory& CreateComponents)
{
	DclBindings::Paths Paths;
	auto Kind = DclBindings::OutputKind::Header;
	bool CMake = false;

	try
	{
		auto Components = CreateComponents();
		if (!Components)
			throw std::invalid_argument("Component set factory returned an empty set");
		Detail::TPackageOptions PackageOptions;
		std::array<bool, 3> Seen{};
		const std::array Targets{ &Paths.Form, &Paths.Root, &Paths.Output };
		for (int I = 1; I < Argc;)
		{
			if (PackageOptions.Consume(Argc, Argv, I))
				continue;
			const std::wstring_view Option(Argv[I]);
			if (Option == L"--emit-handler-declarations")
			{
				if (Kind != DclBindings::OutputKind::Header)
					throw std::invalid_argument("Conflicting output modes");
				Kind = DclBindings::OutputKind::HandlerDeclarations;
				++I;
				continue;
			}
			if (I + 1 == Argc)
				throw std::invalid_argument("Missing option value");
			const std::wstring_view Flag(Argv[I]);
			if (Flag == L"--cmake")
			{
				if (CMake || std::wstring_view(Argv[I + 1]) != L"x64")
					throw std::invalid_argument("Compiled form libraries require an x64 target");
				CMake = true;
				I += 2;
				continue;
			}
			std::size_t Slot;
			if (Flag == L"--form")
				Slot = 0;
			else if (Flag == L"--output-root")
				Slot = 1;
			else if (Flag == L"--output")
				Slot = 2;
			else
				throw std::invalid_argument("Unknown option");
			if (Seen[Slot])
				throw std::invalid_argument("Duplicate option");
			Seen[Slot] = true;
			*Targets[Slot] = Argv[I + 1];
			I += 2;
		}
		if (!std::all_of(Seen.begin(), Seen.end(),
				[](bool Value)
				{
					return Value;
				}))
			throw std::invalid_argument("Required: --form <file.dclForm> --output-root <directory> --output <file>");
		const auto Selection = PackageOptions.Resolve(false);
		if (!Selection.Paths.empty())
		{
			std::vector<TFormComponentRegistration> Compiled;
			const auto Builtins = GetBuiltinFormComponents();
			for (const auto& B : Components->GetBindings())
				if (!Builtins->GetRegistry().Find(B.Type->GetName()))
					Compiled.push_back({ B.Type, B.CppIdentity, B.CppType, B.Header, Components->GetRegistry().GetFactory(*B.Type), B.DefaultFactory,
						B.FactorySymbol, B.FactoryHeader });
			auto Packages = LoadComponentPackages(Selection.Paths, Compiled, {}, Selection.ExpectedIds);
			Components = Packages.GetComponents();
		}
		if (CMake && Kind != DclBindings::OutputKind::Header)
			throw std::invalid_argument("A compiled form library requires a header");
		DclBindings::Generate(Paths, std::move(Components), Kind, CMake);
		return 0;
	}
	catch (const Dcl::TFormError& Error)
	{
		const auto& D = Error.GetDiagnostic();
		std::cerr << "form code=" << static_cast<int>(D.Code) << " path=" << D.Path << " id=" << D.ComponentId << " class=" << D.ComponentClass
				  << " expected=" << D.Expected << " actual=" << D.Actual;
		if (D.Byte)
			std::cerr << " byte=" << *D.Byte;
		std::cerr << std::endl;
	}
	catch (const std::system_error& Error)
	{
		std::cerr << Error.what() << std::endl;
	}
	catch (const std::exception& Error)
	{
		std::cerr << Error.what() << std::endl;
	}
	catch (...)
	{
		std::cerr << "Unknown bindings generator error" << std::endl;
	}
	try
	{
		std::cerr << "form: " << Utf8(Paths.Form) << std::endl << "output: " << Utf8(Paths.Output) << std::endl;
	}
	catch (const std::system_error& Error)
	{
		std::cerr << "input path diagnostic conversion code=" << Error.code().value() << std::endl;
	}
	return 1;
}
