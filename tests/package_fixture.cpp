#include <array>
#include <vector>
#include <dcl/package_entry.hpp>
#include <dcl/windows_custom.hpp>
#if DCL_PACKAGE_FIXTURE_KIND == 15
#include "scrolling_package_component.hpp"
#endif
#if DCL_PACKAGE_FIXTURE_KIND == 14
#include "painted_package_component.hpp"
#endif
#if DCL_PACKAGE_FIXTURE_KIND == 13
#include "typed_event_component.hpp"
#endif
#if DCL_PACKAGE_FIXTURE_KIND == 11
#include <dcl_example/meter.hpp>
#endif
#if DCL_PACKAGE_FIXTURE_KIND == 9
extern "C" __declspec(dllimport) int __cdecl DclNativePackageDependency();
#endif
namespace
{
	unsigned Queries = 0, Providers = 0;
}
#if DCL_PACKAGE_FIXTURE_KIND != 1
namespace
{
#if DCL_PACKAGE_FIXTURE_KIND == 3
	const void* __cdecl OtherRuntime()
	{
		static const unsigned char Identity = 0;
		return &Identity;
	}
#endif
#if DCL_PACKAGE_FIXTURE_KIND == 12
	class TFixtureBase : public Dcl::TCustomControl
	{
	public:
		explicit TFixtureBase(Dcl::TConstructionKey Key)
			: TCustomControl(Key)
		{
		}

		using TIdentityClass = TFixtureBase;
		static const Dcl::TClassIdentity& StaticIdentity()
		{
			static const Dcl::TClassIdentity Identity("TPackageFixtureBase", &Dcl::TCustomControl::StaticIdentity());
			return Identity;
		}

		static const Dcl::TClassDescriptor& StaticClass()
		{
			static const Dcl::TClassDescriptor Type = []
			{
				return Dcl::TClassDescriptor(StaticIdentity(), &Dcl::TCustomControl::StaticClass(), {}, {}, Dcl::TClassConstruction::Abstract);
			}();
			return Type;
		}

		const Dcl::TClassIdentity& GetClassIdentity() const override
		{
			return StaticIdentity();
		}
	};

	using TFixtureAncestor = TFixtureBase;
#else
	using TFixtureAncestor = Dcl::TCustomControl;
#endif
#if DCL_PACKAGE_FIXTURE_KIND == 8 || DCL_PACKAGE_FIXTURE_KIND == 12
	class TFixtureControl : public TFixtureAncestor
	{
	public:
		explicit TFixtureControl(Dcl::TConstructionKey Key)
			: TFixtureAncestor(Key)
		{
		}

		const Dcl::TClassIdentity& GetClassIdentity() const override
		{
			return StaticIdentity();
		}

		using TIdentityClass = TFixtureControl;
		static const Dcl::TClassIdentity& StaticIdentity()
		{
			static const Dcl::TClassIdentity Identity("TPackageFixtureControl", &TFixtureAncestor::StaticIdentity(),
				[]
				{
					auto Traits = TFixtureAncestor::StaticIdentity().GetTraits();
					Traits.Construction = Dcl::TClassConstruction::Concrete;
					return Traits;
				}());
			return Identity;
		}

		static const Dcl::TClassDescriptor& StaticClass()
		{
			static const Dcl::TClassDescriptor Type = []
			{
				return Dcl::TClassDescriptor(StaticIdentity(), &TFixtureAncestor::StaticClass(), {}, {}, Dcl::TClassConstruction::Concrete);
			}();
			return Type;
		}
	};
#endif
	void __cdecl Provide(void* Output)
	{
		++Providers;
#if DCL_PACKAGE_FIXTURE_KIND == 5
		(void)Output;
		throw std::logic_error("Fixture provider registration failure.");
#elif DCL_PACKAGE_FIXTURE_KIND == 6
		static const auto Records = []
		{
			return std::vector{ Dcl::MakeFormComponentRegistration<Dcl::TButton>("Dcl::TButton", "dcl/windows.hpp") };
		}();
		*static_cast<Dcl::TComponentPackageRegistration*>(Output) = { Records, {} };
#elif DCL_PACKAGE_FIXTURE_KIND == 7
		static const std::array<Dcl::TFormComponentRegistration, 1> Records{ { { nullptr, nullptr, {}, {} } } };
		*static_cast<Dcl::TComponentPackageRegistration*>(Output) = { Records, {} };
#elif DCL_PACKAGE_FIXTURE_KIND == 8
		static const auto Records = []
		{
			return std::vector{ Dcl::MakeFormComponentRegistration<TFixtureControl>("PackageFixture::TControl", "package_fixture.hpp") };
		}();
		static const std::array Presentation{ DclDesigner::TComponentPresentation{
			"TPackageFixtureControl", L"Fixture", L"Packages", 3, "Fixture", 65000, L"Fixture", true, false } };
		*static_cast<Dcl::TComponentPackageRegistration*>(Output) = { Records, Presentation };
#elif DCL_PACKAGE_FIXTURE_KIND == 12
		static const auto Records = []
		{
			return std::vector{ Dcl::MakeFormComponentRegistration<TFixtureControl>("PackageFixture::TControl", "package_fixture.hpp") };
		}();
		*static_cast<Dcl::TComponentPackageRegistration*>(Output) = { Records, {} };
#elif DCL_PACKAGE_FIXTURE_KIND == 15
		static const auto Records = std::array{ Dcl::MakeFormComponentRegistration<DclTestScrollingPackage::TScrollingControl>(
			"DclTestScrollingPackage::TScrollingControl", "scrolling_package_component.hpp") };
		static const std::array Presentation{ DclDesigner::TComponentPresentation{
			"TPackageScrollingControl", L"Package Scrolling Control", L"Packages", 3, "PackageScrolling", 1001, L"", true, false } };
		*static_cast<Dcl::TComponentPackageRegistration*>(Output) = { Records, Presentation };
#elif DCL_PACKAGE_FIXTURE_KIND == 14
		static const auto Records = std::array{ Dcl::MakeFormComponentRegistration<DclTestPaintedPackage::TPaintedControl>(
			"DclTestPaintedPackage::TPaintedControl", "painted_package_component.hpp") };
		static const std::array Presentation{ DclDesigner::TComponentPresentation{
			"TPackagePaintedControl", L"Package Painted Control", L"Packages", 3, "PackagePainted", 1001, L"", true, false } };
		*static_cast<Dcl::TComponentPackageRegistration*>(Output) = { Records, Presentation };
#elif DCL_PACKAGE_FIXTURE_KIND == 13
		static const auto Records = std::array{ Dcl::MakeFormComponentRegistration<DclTestEvents::TEventComponent>(
			"DclTestEvents::TEventComponent", "typed_event_component.hpp") };
		*static_cast<Dcl::TComponentPackageRegistration*>(Output) = { Records, {} };
#elif DCL_PACKAGE_FIXTURE_KIND == 9
		if (DclNativePackageDependency() != 7)
			throw std::logic_error("Native dependency value.");
		*static_cast<Dcl::TComponentPackageRegistration*>(Output) = {};
#elif DCL_PACKAGE_FIXTURE_KIND == 11
		static const auto Records = []
		{
			return std::vector{ Dcl::MakeFormComponentRegistration<DclExample::TMeter>("DclExample::TMeter", "dcl_example/meter.hpp") };
		}();
		*static_cast<Dcl::TComponentPackageRegistration*>(Output) = { Records, {} };
#else
		*static_cast<Dcl::TComponentPackageRegistration*>(Output) = {};
#endif
	}
}

extern "C" __declspec(dllexport) uint32_t __cdecl DclQueryPackageV1(uint32_t Protocol, TDclPackageQueryResultV1* Result) noexcept
{
	++Queries;
	const auto Status = Dcl::InitializeComponentPackageQuery(Protocol, Result, DCL_PACKAGE_FIXTURE_ID, "1.0.0", &Provide);
	if (Status)
		return Status;
	uint32_t Outcome = 0;
#if DCL_PACKAGE_FIXTURE_KIND == 2
	Outcome = 17;
#elif DCL_PACKAGE_FIXTURE_KIND == 3
	Result->RuntimeIdentity = &OtherRuntime;
#elif DCL_PACKAGE_FIXTURE_KIND == 4
	Result->Size = 1;
#elif DCL_PACKAGE_FIXTURE_KIND == 10
	Result->Abi.CompilerFull += 1;
#endif
	return Outcome;
}
#endif
extern "C" __declspec(dllexport) void __cdecl DclPackageFixtureCounts(unsigned* Query, unsigned* Provider) noexcept
{
	*Query = Queries;
	*Provider = Providers;
}
