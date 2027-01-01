#pragma once
#include "typed_event_args.hpp"
#include <dcl/forms.hpp>

namespace DclTestEvents
{
	class TEventComponent : public Dcl::TComponent
	{
	public:
		explicit TEventComponent(Dcl::TConstructionKey K)
			: TComponent(K)
			, Notify(*this)
			, Changing(*this)
			, Click(*this)
			, Key(*this)
			, Press(*this)
			, Mouse(*this)
			, Close(*this)
			, Pair(*this)
		{
		}

		Dcl::TEvent<> Notify;
		Dcl::TEvent<TChangingArgs&> Changing;
		Dcl::TEvent<TDirection> Click;
		Dcl::TEvent<TKeyArgs&> Key;
		Dcl::TEvent<TKeyPressArgs&> Press;
		Dcl::TEvent<const TMouseArgs&> Mouse;
		Dcl::TEvent<TCloseQueryArgs&> Close;
		Dcl::TEvent<TDirection, TCloseQueryArgs&> Pair;
#define DCL_TEST_EVENT_GET(N)                                                                                                                        \
	auto& Get##N()                                                                                                                                   \
	{                                                                                                                                                \
		return N;                                                                                                                                    \
	}
		DCL_TEST_EVENT_GET(Notify)
		DCL_TEST_EVENT_GET(Changing)
		DCL_TEST_EVENT_GET(Click)
		DCL_TEST_EVENT_GET(Key)
		DCL_TEST_EVENT_GET(Press)
		DCL_TEST_EVENT_GET(Mouse)
		DCL_TEST_EVENT_GET(Close)
		DCL_TEST_EVENT_GET(Pair)
#undef DCL_TEST_EVENT_GET

		using TIdentityClass = TEventComponent;
		static const Dcl::TClassIdentity& StaticIdentity()
		{
			static const Dcl::TClassIdentity I("TTypedEventFixture", &Dcl::TComponent::StaticIdentity());
			return I;
		}

		static const Dcl::TClassDescriptor& StaticClass()
		{
			static const Dcl::TClassDescriptor Type = []
			{
				const std::array Events{ Dcl::MakeEvent<TEventComponent, &TEventComponent::GetNotify>("OnNotify", L"An argument-free event.")
											 .WithCompiledRead("GetNotify"),
					Dcl::MakeEvent<TEventComponent, &TEventComponent::GetChanging>("OnChanging", L"A mutable changing query.")
						.WithCompiledRead("GetChanging"),
					Dcl::MakeEvent<TEventComponent, &TEventComponent::GetClick>("OnClick", L"A direction value.").WithCompiledRead("GetClick"),
					Dcl::MakeEvent<TEventComponent, &TEventComponent::GetKey>("OnKey", L"A mutable key and shift state.").WithCompiledRead("GetKey"),
					Dcl::MakeEvent<TEventComponent, &TEventComponent::GetPress>("OnPress", L"A mutable character.").WithCompiledRead("GetPress"),
					Dcl::MakeEvent<TEventComponent, &TEventComponent::GetMouse>("OnMouse", L"An immutable mouse value.").WithCompiledRead("GetMouse"),
					Dcl::MakeEvent<TEventComponent, &TEventComponent::GetClose>("OnClose", L"A mutable close query.").WithCompiledRead("GetClose"),
					Dcl::MakeEvent<TEventComponent, &TEventComponent::GetPair>("OnPair", L"An open two-argument signature.")
						.WithCompiledRead("GetPair") };
				return Dcl::TClassDescriptor(StaticIdentity(), &Dcl::TComponent::StaticClass(), {}, std::vector(Events.begin(), Events.end()),
					Dcl::TClassConstruction::Concrete);
			}();
			return Type;
		}

		const Dcl::TClassIdentity& GetClassIdentity() const override
		{
			return StaticIdentity();
		}
	};

	inline auto Components()
	{
		return Dcl::CreateFullFormComponentSet(
			std::array{ Dcl::MakeFormComponentRegistration<TEventComponent>("DclTestEvents::TEventComponent", "typed_event_component.hpp") });
	}
}
