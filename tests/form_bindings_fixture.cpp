#include "binding_fixture_document.hpp"
#include "typed_event_document.hpp"
#include "native_range_document.hpp"
#include "control_input_document.hpp"
#include "painted_controls_document.hpp"
#include <iostream>
using namespace BindingFixtures;

int GenerateBindingFixtures(const wchar_t* Directory)
{
	try
	{
		const std::filesystem::path Root(Directory);
		const auto D = Small();
		Write(Root / L"表单.dclForm", Dcl::WriteForm(D, FixtureCatalog()));
		for (const auto& [Name, Size] : { std::pair{ "Large", std::size_t{ 96 * 1024 } }, std::pair{ "Upper", Dcl::TFormLimits{}.InputBytes } })
		{
			const auto Bytes = Dcl::WriteForm(Large(Size), FixtureCatalog());
			if (Bytes.size() != Size)
				throw std::runtime_error("Exact fixture size mismatch");
			Write(Root / (std::string(Name) + ".dclForm"), Bytes);
		}
		const auto Typed = DclTestEvents::Document();
		Write(Root / "TypedEvents.dclForm", Dcl::WriteForm(Typed, DclTestEvents::Components()->GetCatalog()));
		const auto Ranges = DclRangeTests::Document();
		Write(Root / "NativeRanges.dclForm", Dcl::WriteForm(Ranges, Dcl::GetBuiltinFormComponents()->GetCatalog()));
		const auto Input = DclInputTests::Document();
		Write(Root / "ControlInput.dclForm", Dcl::WriteForm(Input, Dcl::GetBuiltinFormComponents()->GetCatalog()));
		const auto Painted = DclPaintedTests::Document();
		Write(Root / "PaintedControls.dclForm", Dcl::WriteForm(Painted, DclPaintedTests::Components()->GetCatalog()));
		return 0;
	}
	catch (const std::exception& E)
	{
		std::cerr << E.what() << '\n';
		return 1;
	}
}
