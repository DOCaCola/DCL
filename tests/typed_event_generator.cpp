#include "typed_event_component.hpp"
#include <dcl/form_bindings.hpp>
#include "paint_value_document.hpp"
#include "compiled_load_checks.hpp"

namespace
{
	std::shared_ptr<const Dcl::TFormComponentSet> CreateComponents()
	{
		return Dcl::CreateFullFormComponentSet(std::array{
			Dcl::MakeFormComponentRegistration<DclTestEvents::TEventComponent>("DclTestEvents::TEventComponent", "typed_event_component.hpp"),
			Dcl::MakeFormComponentRegistration<DclTests::PaintValues::TPaintData>("DclTests::PaintValues::TPaintData", "paint_value_document.hpp") });
	}
}

int wmain(int Count, wchar_t** Arguments)
{
	if (Count == 3 && std::wstring_view(Arguments[1]) == L"--check-stock-loads")
	{
		DclTests::WriteCompiledLoadChecks(Arguments[2]);
		return 0;
	}
	return Dcl::RunFormBindings(Count, Arguments, CreateComponents);
}
