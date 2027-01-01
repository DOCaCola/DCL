#include <dcl_example/meter.hpp>
#include <dcl_example/provider.hpp>

namespace DclExample
{
	std::shared_ptr<const Dcl::TFormComponentSet> MeterComponents()
	{
		static const auto Components = Dcl::CreateFullFormComponentSet(std::array{ Dcl::MakeFormComponentRegistration<TMeter>(
			"DclExample::TMeter", "dcl_example/meter.hpp", &DclExample::CreateMeter, "DclExample::CreateMeter", "dcl_example/meter.hpp") });
		return Components;
	}

	std::span<const DclDesigner::TComponentPresentation> MeterPresentation()
	{
		static const std::array Entries{ DclDesigner::TComponentPresentation{ "TExampleMeter", L"Application Meter", L"Application", 1, "Meter", 1001,
			L"Application meter", true, false, nullptr, { L"Instrumentation" }, { L"gauge", L"measurement" } } };
		return Entries;
	}
}
