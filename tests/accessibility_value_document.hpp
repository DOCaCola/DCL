#pragma once
#include <dcl/persistence.hpp>
#include <array>

namespace DclTests::AccessibilityValues
{
	using namespace Dcl;

	class TAccessibleData final : public TComponent
	{
	public:
		explicit TAccessibleData(TConstructionKey Key)
			: TComponent(Key)
		{
		}

		TAccessibleText GetText() const
		{
			return Text_;
		}

		void SetText(const TAccessibleText& Value)
		{
			Text_ = Value;
		}

		TAccessibleRole GetRole() const
		{
			return Role_;
		}

		void SetRole(TAccessibleRole Value)
		{
			Role_ = Value;
		}

		const TClassIdentity& GetClassIdentity() const override
		{
			return StaticIdentity();
		}

		using TIdentityClass = TAccessibleData;
		static const Dcl::TClassIdentity& StaticIdentity()
		{
			static const Dcl::TClassIdentity Identity("TAccessibleData", &TComponent::StaticIdentity());
			return Identity;
		}

		static const TClassDescriptor& StaticClass()
		{
			static const TClassDescriptor Type = []
			{
				const std::array Properties{ MakeProperty<TAccessibleData, TAccessibleText, &TAccessibleData::GetText, &TAccessibleData::SetText>(
												 "Text", nullptr, TPropertyRole::PersistentValue),
					MakeProperty<TAccessibleData, TAccessibleRole, &TAccessibleData::GetRole, &TAccessibleData::SetRole>(
						"Role", nullptr, TPropertyRole::PersistentValue) };
				const std::array<TPropertyAssignment, 2> Defaults{ { { "Text", TAccessibleText{ TAutomaticAccessibleText{} } },
					{ "Role", TAccessibleRole::Auto } } };
				return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(), std::vector(Properties.begin(), Properties.end()), {},
					Dcl::TClassConstruction::Concrete, std::vector(Defaults.begin(), Defaults.end()));
			}();
			return Type;
		}

	private:
		TAccessibleText Text_;
		TAccessibleRole Role_ = TAccessibleRole::Auto;
	};
}
