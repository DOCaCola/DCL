#pragma once
#include <dcl/geometry.hpp>
#include <windows.h>

namespace DclTests
{
	template<class T>
	int NativeLength(const T& Control, int Value)
	{
		return Dcl::LogicalToPixels(Dcl::TLogicalPoint{ Value, 0 }, Control.GetWindowDpi().value()).X;
	}

	template<class T>
	Dcl::TPixelBounds NativeBounds(const T& Control, Dcl::TLogicalBounds Value)
	{
		return Dcl::LogicalToPixels(Value, Control.GetWindowDpi().value());
	}

	template<class T>
	POINT NativePoint(const T& Control, Dcl::TLogicalPoint Value)
	{
		const auto P = Dcl::LogicalToPixels(Value, Control.GetWindowDpi().value());
		return { P.X, P.Y };
	}

	template<class T>
	LPARAM NativePointMessage(const T& Control, Dcl::TLogicalPoint Value)
	{
		const auto P = NativePoint(Control, Value);
		return MAKELPARAM(P.x, P.y);
	}
}
