#pragma once
#include <dcl/windows_gesture_controls.hpp>

namespace Dcl::Detail
{
	// Native readback of the generated keys would require injecting them into the real input queue.
	struct TTouchKeyboardTestAccess
	{
		static void Capture(TTouchKeyboard& Keyboard, void (*Sink)(std::span<const INPUT>, void*), void* Data)
		{
			Keyboard.Sink_ = Sink;
			Keyboard.SinkData_ = Data;
		}
	};
} // namespace Dcl::Detail
