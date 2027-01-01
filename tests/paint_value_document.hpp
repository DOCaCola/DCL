#pragma once
#include <dcl/persistence.hpp>
#include <array>

namespace DclTests::PaintValues
{
	class TPaintData final : public Dcl::TComponent
	{
	public:
		explicit TPaintData(Dcl::TConstructionKey Key)
			: TComponent(Key)
		{
		}

		Dcl::TPenValue GetPen() const
		{
			return Pen_;
		}

		Dcl::TBrushValue GetBrush() const
		{
			return Brush_;
		}

		void SetPen(const Dcl::TPenValue& Value)
		{
			Dcl::Detail::ValidatePenValue(Value);
			Pen_ = Value;
		}

		void SetBrush(const Dcl::TBrushValue& Value)
		{
			Dcl::Detail::ValidateBrushValue(Value);
			Brush_ = Value;
		}

		using TIdentityClass = TPaintData;
		static const Dcl::TClassIdentity& StaticIdentity()
		{
			static const Dcl::TClassIdentity Identity("TPaintData", &TComponent::StaticIdentity());
			return Identity;
		}

		static const Dcl::TClassDescriptor& StaticClass()
		{
			static const Dcl::TClassDescriptor Type = []
			{
				using namespace Dcl;
				const std::array Properties{ MakeProperty<TPaintData, TPenValue, &TPaintData::GetPen, &TPaintData::SetPen>(
												 "Pen", nullptr, TPropertyRole::PersistentValue),
					MakeProperty<TPaintData, TBrushValue, &TPaintData::GetBrush, &TPaintData::SetBrush>(
						"Brush", nullptr, TPropertyRole::PersistentValue) };
				const std::array<TPropertyAssignment, 2> Defaults{ { { "Pen", TPenValue{} }, { "Brush", TBrushValue{} } } };
				return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(), std::vector(Properties.begin(), Properties.end()), {},
					TClassConstruction::Concrete, std::vector(Defaults.begin(), Defaults.end()));
			}();
			return Type;
		}

		const Dcl::TClassIdentity& GetClassIdentity() const override
		{
			return StaticIdentity();
		}

	private:
		Dcl::TPenValue Pen_;
		Dcl::TBrushValue Brush_;
	};
}
