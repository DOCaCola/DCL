#pragma once
#include <dcl/windows_scrolling.hpp>

namespace DclTestScrollingPackage
{
	class TScrollingControl final : public Dcl::TScrollBox
	{
	public:
		explicit TScrollingControl(Dcl::TConstructionKey Key)
			: TScrollBox(Key)
		{
		}

		using TIdentityClass = TScrollingControl;
		static const Dcl::TClassIdentity& StaticIdentity()
		{
			static const Dcl::TClassIdentity Identity("TPackageScrollingControl", &Dcl::TScrollBox::StaticIdentity());
			return Identity;
		}

		static const Dcl::TClassDescriptor& StaticClass()
		{
			static const Dcl::TClassDescriptor Type = []
			{
				return Dcl::TClassDescriptor(StaticIdentity(), &Dcl::TScrollBox::StaticClass(), {}, {}, Dcl::TClassConstruction::Concrete);
			}();
			return Type;
		}

		const Dcl::TClassIdentity& GetClassIdentity() const override
		{
			return StaticIdentity();
		}
	};
}
