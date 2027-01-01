#pragma once
#include <dcl/geometry.hpp>
#include <windows.h>
#include <commctrl.h>
#include <string_view>
#include <algorithm>
#include <span>

namespace Dcl::Detail
{
	inline void SetHintWrapWidth(HWND Window, int Width, TDpi Dpi)
	{
		if (Width <= 0)
			throw std::invalid_argument("Invalid hint width.");
		const auto Pixels = LogicalToPixels(TLogicalSize{ Width, 0 }, Dpi);
		SendMessageW(Window, TTM_SETMAXTIPWIDTH, 0, Pixels.Width);
	}

	// Do not split a surrogate pair at the end of a native text buffer.
	inline void CopyHint(std::span<wchar_t> Buffer, std::wstring_view Text)
	{
		auto Length = (std::min)(Buffer.size() - 1, Text.size());
		if (Length && Length < Text.size() && IS_HIGH_SURROGATE(Text[Length - 1]))
			--Length;
		Text.copy(Buffer.data(), Length);
		Buffer[Length] = 0;
	}

	struct THintText
	{
		std::wstring_view Short, Long;
	};

	constexpr THintText SplitHint(std::wstring_view Text) noexcept
	{
		const auto Separator = Text.find(L'|');
		if (Separator == Text.npos)
			return { Text, Text };
		return { Text.substr(0, Separator), Text.substr(Separator + 1) };
	}
}
