#pragma once
#include <dcl/events.hpp>

namespace DclTestEvents
{
	enum class TDirection
	{
		None,
		Up,
		Down
	};

	struct TChangingArgs
	{
		int Previous = 0, Proposed = 0;
		TDirection Direction = TDirection::None;
		bool Allow = true;
	};

	struct TKeyArgs
	{
		unsigned Key = 0, Shift = 0;
	};

	struct TKeyPressArgs
	{
		char16_t Character = 0;
	};

	struct TMouseArgs
	{
		unsigned Button = 0, Shift = 0;
		int X = 0, Y = 0;
	};

	struct TCloseQueryArgs
	{
		bool CanClose = true;
	};

	struct TSameLayout
	{
		bool CanClose = true;
	};

	struct TUnpublishedArgs
	{
		int Value = 0;
	};
}

namespace Dcl
{
#define DCL_TEST_EVENT_TYPE(T)                                                                                                                       \
	template<>                                                                                                                                       \
	struct TEventCppType<DclTestEvents::T>                                                                                                           \
	{                                                                                                                                                \
		static constexpr std::string_view Name = "DclTestEvents::" #T, Header = "typed_event_args.hpp";                                              \
	};
	DCL_TEST_EVENT_TYPE(TDirection)
	DCL_TEST_EVENT_TYPE(TChangingArgs)
	DCL_TEST_EVENT_TYPE(TKeyArgs)
	DCL_TEST_EVENT_TYPE(TKeyPressArgs)
	DCL_TEST_EVENT_TYPE(TMouseArgs)
	DCL_TEST_EVENT_TYPE(TCloseQueryArgs)
	DCL_TEST_EVENT_TYPE(TSameLayout)
#undef DCL_TEST_EVENT_TYPE
}
