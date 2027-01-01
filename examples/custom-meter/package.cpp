#include <array>
#include <vector>
#include <dcl/package_entry.hpp>
#include <dcl_example/meter.hpp>

namespace
{
	void __cdecl Provide(void* Output)
	{
		static const auto Records = []
		{
			return std::vector{ Dcl::MakeFormComponentRegistration<DclExample::TMeter>(
				"DclExample::TMeter", "dcl_example/meter.hpp", &DclExample::CreateMeter, "DclExample::CreateMeter", "dcl_example/meter.hpp") };
		}();
		static const std::array Presentation{ DclDesigner::TComponentPresentation{ "TExampleMeter", L"Application Meter", L"Application", 1, "Meter",
			1001, L"Application meter", true, false, nullptr, { L"Instrumentation" }, { L"gauge", L"measurement" } } };
		*static_cast<Dcl::TComponentPackageRegistration*>(Output) = { Records, Presentation };
	}
}

extern "C" __declspec(dllexport) uint32_t __cdecl DclQueryPackageV1(uint32_t Protocol, TDclPackageQueryResultV1* Result) noexcept
{
	return Dcl::InitializeComponentPackageQuery(Protocol, Result, "dcl.example.meter", "1.0.0", &Provide);
}
