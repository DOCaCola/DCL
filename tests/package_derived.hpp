#pragma once
#include <dcl_example/meter.hpp>
#include <dcl/accessibility.hpp>
#include "callback_scope_fixture.hpp"
#if defined(DCL_BUILD_DERIVED_PACKAGE)
#define DCL_DERIVED_PACKAGE_API __declspec(dllexport)
#else
#define DCL_DERIVED_PACKAGE_API __declspec(dllimport)
#endif
namespace DclPackageFixture
{
	class TDerivedMeter : public DclExample::TMeter
	{
	public:
		DCL_DERIVED_PACKAGE_API explicit TDerivedMeter(Dcl::TConstructionKey);
		DCL_DERIVED_PACKAGE_API ~TDerivedMeter() noexcept override;
		using TIdentityClass = TDerivedMeter;
		DCL_DERIVED_PACKAGE_API static const Dcl::TClassIdentity& StaticIdentity();
		DCL_DERIVED_PACKAGE_API static const Dcl::TClassDescriptor& StaticClass();
		DCL_DERIVED_PACKAGE_API const Dcl::TClassIdentity& GetClassIdentity() const override;
		std::uint64_t ScopeSequence = 0;
		CallbackScopeFixture::TPaint ScopePaint = CallbackScopeFixture::TPaint::None;

	protected:
		DCL_DERIVED_PACKAGE_API std::unique_ptr<Dcl::TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_DERIVED_PACKAGE_API void Paint(HDC, const RECT&) override;

	private:
		Dcl::TAccessiblePartId AccessibleItem_ = 0;
	};
}
