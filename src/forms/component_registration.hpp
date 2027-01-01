#pragma once
#include <dcl/form_components.hpp>

namespace Dcl::Detail
{
	void ValidateComponentRegistration(const TFormComponentRegistration&);
	const std::shared_ptr<const TFormComponentSet>& RequireFormComponents(const std::shared_ptr<const TFormComponentSet>&);
}
