#pragma once
#include <dcl/windows_graphics.hpp>

namespace DclTestPaintedPackage
{
	class TPaintedControl final : public Dcl::TPaintBox
	{
	public:
		explicit TPaintedControl(Dcl::TConstructionKey Key)
			: TPaintBox(Key)
		{
		}

		using TIdentityClass = TPaintedControl;
		static const Dcl::TClassIdentity& StaticIdentity()
		{
			static const Dcl::TClassIdentity Identity("TPackagePaintedControl", &Dcl::TPaintBox::StaticIdentity());
			return Identity;
		}

		static const Dcl::TClassDescriptor& StaticClass()
		{
			static const Dcl::TClassDescriptor Type = []
			{
				return Dcl::TClassDescriptor(StaticIdentity(), &Dcl::TPaintBox::StaticClass(), {}, {}, Dcl::TClassConstruction::Concrete);
			}();
			return Type;
		}

		const Dcl::TClassIdentity& GetClassIdentity() const override
		{
			return StaticIdentity();
		}

	protected:
		void Paint(Dcl::TPaintCanvas& Canvas) override
		{
			Canvas.Rectangle(Canvas.GetBounds(), Dcl::TPenValue{ Dcl::TRgbColor{ 0, 0, 0 }, 0, Dcl::TPenStyle::Clear, Dcl::TPenMode::Copy },
				Dcl::TBrushValue{ Dcl::TRgbColor{ 12, 87, 154 }, Dcl::TBrushStyle::Solid });
			TPaintBox::Paint(Canvas);
		}
	};
}
