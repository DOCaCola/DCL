#pragma once
#include <dcl/windows.hpp>
#include <dcl/persistence.hpp>
#include <array>

namespace WriterGolden
{
	class TCarrier : public Dcl::TComponent
	{
	public:
		explicit TCarrier(Dcl::TConstructionKey Key)
			: TComponent(Key)
		{
		}

		std::int64_t GetNumber() const
		{
			return 0;
		}

		void SetNumber(std::int64_t)
		{
		}

		bool GetFlag() const
		{
			return false;
		}

		void SetFlag(bool)
		{
		}

		std::string GetText() const
		{
			return {};
		}

		void SetText(std::string_view)
		{
		}

		Dcl::TComponentRef<Dcl::TComponent> GetLink() const
		{
			return {};
		}

		void SetLink(Dcl::TComponentRef<Dcl::TComponent>)
		{
		}

		using TIdentityClass = TCarrier;
		static const Dcl::TClassIdentity& StaticIdentity()
		{
			static const Dcl::TClassIdentity Identity("TWriterCarrier", &TComponent::StaticIdentity());
			return Identity;
		}

		static const Dcl::TClassDescriptor& StaticClass()
		{
			static const Dcl::TClassDescriptor Type = []
			{
				using namespace Dcl;
				constexpr auto P = TPropertyRole::PersistentValue;
				const std::array Properties{ MakeProperty<TCarrier, std::int64_t, &TCarrier::GetNumber, &TCarrier::SetNumber>("Number", nullptr, P),
					MakeProperty<TCarrier, bool, &TCarrier::GetFlag, &TCarrier::SetFlag>("Flag", nullptr, P),
					MakeProperty<TCarrier, std::string, &TCarrier::GetText, &TCarrier::SetText>("Text", nullptr, P),
					MakeProperty<TCarrier, TComponentRef<TComponent>, &TCarrier::GetLink, &TCarrier::SetLink>(
						"Link", &TComponent::StaticIdentity(), P) };
				const std::array<TPropertyAssignment, 4> Defaults{ { { "Number", std::int64_t{ 0 } }, { "Flag", false }, { "Text", std::string{} },
					{ "Link", TComponentRef<TComponent>{} } } };

				return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(), std::vector(Properties.begin(), Properties.end()), {},
					Dcl::TClassConstruction::Concrete, std::vector(Defaults.begin(), Defaults.end()));
			}();
			return Type;
		}
	};
}
