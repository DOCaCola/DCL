#pragma once
#include <dcl/metadata.hpp>
#include <cstdint>

namespace Dcl
{
	enum class TMouseButton : std::uint8_t
	{
		Left,
		Right,
		Middle,
		X1,
		X2
	};
	enum class TShiftState : std::uint16_t
	{
		None = 0,
		Shift = 1,
		Control = 2,
		Alt = 4,
		LeftButton = 8,
		RightButton = 16,
		MiddleButton = 32,
		X1Button = 64,
		X2Button = 128,
		Double = 256
	};

	constexpr TShiftState operator|(TShiftState A, TShiftState B) noexcept
	{
		return static_cast<TShiftState>(static_cast<unsigned>(A) | static_cast<unsigned>(B));
	}

	constexpr TShiftState operator&(TShiftState A, TShiftState B) noexcept
	{
		return static_cast<TShiftState>(static_cast<unsigned>(A) & static_cast<unsigned>(B));
	}

	constexpr bool HasShiftState(TShiftState Value, TShiftState Flag) noexcept
	{
		return (Value & Flag) == Flag;
	}

	struct TMouseEventArgs
	{
		const TMouseButton Button;
		const TShiftState Shift;
		const TPixelPoint ClientPosition;
	};

	struct TMouseMoveArgs
	{
		const TShiftState Shift;
		const TPixelPoint ClientPosition;
	};

	struct TMouseWheelArgs
	{
		const TShiftState Shift;
		const TPixelPoint ClientPosition;
		const int Delta;
		const bool Horizontal;
	};

	struct TContextPopupArgs
	{
		const TPixelPoint ClientPosition;
		const bool Keyboard;
	};

	struct TKeyEventArgs
	{
		std::uint16_t Key;
		const TShiftState Shift;
	};

	struct TKeyPressArgs
	{
		wchar_t Character;
	};

#define DCL_INPUT_CPP_TYPE(T)                                                                                                                        \
	template<>                                                                                                                                       \
	struct TEventCppType<T>                                                                                                                          \
	{                                                                                                                                                \
		static constexpr std::string_view Name = "Dcl::" #T, Header = "dcl/windows_input.hpp";                                                       \
	};
	DCL_INPUT_CPP_TYPE(TMouseButton)
	DCL_INPUT_CPP_TYPE(TShiftState)
	DCL_INPUT_CPP_TYPE(TMouseEventArgs)
	DCL_INPUT_CPP_TYPE(TMouseMoveArgs)
	DCL_INPUT_CPP_TYPE(TMouseWheelArgs)
	DCL_INPUT_CPP_TYPE(TContextPopupArgs)
	DCL_INPUT_CPP_TYPE(TKeyEventArgs)
	DCL_INPUT_CPP_TYPE(TKeyPressArgs)
#undef DCL_INPUT_CPP_TYPE

	namespace Detail
	{
		inline constexpr unsigned InputClick = 1, InputDoubleClick = 2, InputMouseDown = 4, InputMouseUp = 8, InputMouseMove = 16,
								  InputMouseEnter = 32, InputMouseLeave = 64;
		inline constexpr unsigned InputEnter = 128, InputExit = 256, InputKeyDown = 512, InputKeyUp = 1024, InputKeyPress = 2048;
		inline constexpr unsigned InputMouseBoundaries = InputMouseEnter | InputMouseLeave;
		inline constexpr unsigned InputMouse = InputMouseDown | InputMouseUp | InputMouseMove | InputMouseBoundaries;
		template<class C, unsigned Mask>
		std::vector<TEventDescriptor> ControlInputEvents(std::span<const TEventDescriptor> Own = {});
	}
}
