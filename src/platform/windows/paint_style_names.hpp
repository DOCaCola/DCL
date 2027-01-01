#pragma once
#include <array>
#include <string_view>

namespace Dcl::Detail
{
	inline constexpr std::array<std::wstring_view, 7> PenStyleNames{ L"Solid", L"Dash", L"Dot", L"Dash dot", L"Dash dot dot", L"Clear",
		L"Inside frame" };
	inline constexpr std::array<std::wstring_view, 8> BrushStyleNames{ L"Solid", L"Clear", L"Horizontal", L"Vertical", L"Forward diagonal",
		L"Backward diagonal", L"Cross", L"Diagonal cross" };
	inline constexpr std::array<std::wstring_view, 16> PenModeNames{ L"Black", L"Not merge", L"Mask not pen", L"Not copy", L"Mask pen not", L"Not",
		L"Exclusive or", L"Not mask", L"Mask", L"Not exclusive or", L"No operation", L"Merge not pen", L"Copy", L"Merge pen not", L"Merge",
		L"White" };
}
