#pragma once
#include "../../src/platform/windows/utf_conversion.hpp"
#include <windows.h>
#include <string>
#include <string_view>
#include <stdexcept>
#include <system_error>
#include "../../src/platform/windows/error_text.hpp"
#include <climits>

namespace DclDesigner
{
	using Dcl::Detail::Wide;
	using Dcl::Detail::Utf8;
	using Dcl::Detail::ErrorText;

	inline std::wstring DisplayWide(std::string_view Text)
	{
		auto End = Text.size() < 1024 ? Text.size() : std::size_t{ 1024 };
		while (End < Text.size() && (static_cast<unsigned char>(Text[End]) & 0xc0) == 0x80)
			--End;
		const auto Source = Wide(Text.substr(0, End));
		std::wstring Result;
		bool Cut = End != Text.size();
		constexpr wchar_t Hex[] = L"0123456789abcdef";
		for (std::size_t I = 0; I < Source.size(); ++I)
		{
			const auto C = Source[I];
			std::wstring Piece;
			if (C < 0x20 || (C >= 0x7f && C <= 0x9f) || C == 0x2028 || C == 0x2029)
			{
				Piece = { wchar_t{ 92 }, L'u', L'0', L'0', L'0', L'0' };
				for (unsigned J = 0; J < 4; ++J)
					Piece[5 - J] = Hex[(C >> (4 * J)) & 15];
			}
			else
			{
				Piece += C;
				if (C >= 0xd800 && C <= 0xdbff)
					Piece += Source[++I];
			}
			if (Result.size() + Piece.size() > 256)
			{
				Cut = true;
				break;
			}
			Result += Piece;
		}
		if (Cut)
			Result += L"…";
		return Result;
	}
}
