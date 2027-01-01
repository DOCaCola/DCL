#pragma once
#include <dcl/designer_host.hpp>

namespace DclExample
{
	std::shared_ptr<const Dcl::TFormComponentSet> MeterComponents();
	std::span<const DclDesigner::TComponentPresentation> MeterPresentation();
}
