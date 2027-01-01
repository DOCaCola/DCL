#pragma once
#include <dcl/form_components.hpp>

namespace Dcl
{
	using TFormComponentSetFactory = std::shared_ptr<const TFormComponentSet>();
	int RunFormBindings(int Count, wchar_t** Arguments, TFormComponentSetFactory& CreateComponents = GetBuiltinFormComponents);
}
