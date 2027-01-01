#pragma once
#include <windows.h>
#include <string>
#include <string_view>
#include <stdexcept>
#include <climits>

namespace Dcl::Detail
{
	inline std::wstring Wide(std::string_view Text)
	{
		if (Text.empty())
		{
			return {};
		}
		if (Text.size() > INT_MAX)
		{
			throw std::invalid_argument("UTF-8 value is too large.");
		}
		const int Count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, Text.data(), static_cast<int>(Text.size()), nullptr, 0);
		if (!Count)
		{
			throw std::invalid_argument("Invalid UTF-8 value.");
		}
		std::wstring Result(static_cast<std::size_t>(Count), L'\0');
		if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, Text.data(), static_cast<int>(Text.size()), Result.data(), Count) != Count)
		{
			throw std::invalid_argument("Invalid UTF-8 value.");
		}
		return Result;
	}

	inline std::string Utf8(std::wstring_view Text)
	{
		if (Text.empty())
		{
			return {};
		}
		if (Text.size() > INT_MAX)
		{
			throw std::invalid_argument("UTF-16 value is too large.");
		}
		const int Count =
			WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, Text.data(), static_cast<int>(Text.size()), nullptr, 0, nullptr, nullptr);
		if (!Count)
		{
			throw std::invalid_argument("Invalid UTF-16 value.");
		}
		std::string Result(static_cast<std::size_t>(Count), '\0');
		if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, Text.data(), static_cast<int>(Text.size()), Result.data(), Count, nullptr, nullptr) !=
			Count)
		{
			throw std::invalid_argument("Invalid UTF-16 value.");
		}
		return Result;
	}
}
