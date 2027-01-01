#include <dcl/form_bindings.hpp>
#include <dcl_example/provider.hpp>

int wmain(int Count, wchar_t** Arguments)
{
	return Dcl::RunFormBindings(Count, Arguments, DclExample::MeterComponents);
}
