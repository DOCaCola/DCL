#pragma once
#include <dcl/persistence.hpp>
#include <array>

namespace DclTests::PresentationValues
{
	using namespace Dcl;
	inline unsigned Constructions = 0;

	class TStyleData final : public TComponent
	{
	public:
		explicit TStyleData(TConstructionKey Key)
			: TComponent(Key)
		{
			++Constructions;
		}

		TFontValue GetTypeface() const
		{
			return Typeface_;
		}

		void SetTypeface(const TFontValue& Value)
		{
			Typeface_ = Value;
		}

		TColorValue GetInk() const
		{
			return Ink_;
		}

		void SetInk(const TColorValue& Value)
		{
			Ink_ = Value;
		}

		const TClassIdentity& GetClassIdentity() const override
		{
			return StaticIdentity();
		}

		using TIdentityClass = TStyleData;
		static const Dcl::TClassIdentity& StaticIdentity()
		{
			static const Dcl::TClassIdentity Identity("TStyleData", &TComponent::StaticIdentity());
			return Identity;
		}

		static const TClassDescriptor& StaticClass()
		{
			static const TClassDescriptor Type = []
			{
				const std::array Properties{ MakeProperty<TStyleData, TFontValue, &TStyleData::GetTypeface, &TStyleData::SetTypeface>(
												 "Typeface", nullptr, TPropertyRole::PersistentValue),
					MakeProperty<TStyleData, TColorValue, &TStyleData::GetInk, &TStyleData::SetInk>("Ink", nullptr, TPropertyRole::PersistentValue) };
				const std::array<TPropertyAssignment, 2> Defaults{ { { "Typeface", TFontValue{ TParentFont{} } },
					{ "Ink", TColorValue{ TParentColor{} } } } };
				return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(), std::vector(Properties.begin(), Properties.end()), {},
					Dcl::TClassConstruction::Concrete, std::vector(Defaults.begin(), Defaults.end()));
			}();
			return Type;
		}

	private:
		TFontValue Typeface_;
		TColorValue Ink_;
	};
}
