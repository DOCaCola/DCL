#pragma once
#include <dcl/civil.hpp>
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <stdexcept>
#include <system_error>

namespace Dcl::Detail::Calendar
{
	inline std::chrono::year_month_day Parts(TCivilDate Date)
	{
		return std::chrono::year(Date.GetYear()) / Date.GetMonth() / Date.GetDay();
	}

	inline TCivilDate Date(std::chrono::year_month_day Parts)
	{
		return { int(Parts.year()), int(unsigned(Parts.month())), int(unsigned(Parts.day())) };
	}

	inline TCivilDate InMonth(int Year, int Month, int Day)
	{
		const auto YM = std::chrono::year(Year) / Month;
		return { Year, Month, std::min(Day, int(unsigned((YM / std::chrono::last).day()))) };
	}

	inline TCivilDate AddMonths(TCivilDate Start, int Delta, int MinYear, int MaxYear)
	{
		const int Index = std::clamp(Start.GetYear() * 12 + Start.GetMonth() - 1 + Delta, MinYear * 12, MaxYear * 12 + 11);
		return InMonth(Index / 12, Index % 12 + 1, Start.GetDay());
	}

	inline TCivilDate AddDays(TCivilDate Start, int Delta, int MinYear, int MaxYear)
	{
		using namespace std::chrono;
		const auto First = sys_days(year(MinYear) / January / 1);
		const auto Last = sys_days(year(MaxYear) / December / 31);
		return Date(year_month_day(std::clamp(sys_days(Parts(Start)) + days(Delta), First, Last)));
	}

	inline int Weekday(TCivilDate Day)
	{
		return std::chrono::weekday(std::chrono::sys_days(Parts(Day))).c_encoding();
	}

	inline int WeekColumn(TCivilDate Day, TCalendarWeekStart First)
	{
		return (Weekday(Day) + 7 - static_cast<int>(First)) % 7;
	}

	inline std::wstring Format(TCivilDateTime Value, bool Time, const std::wstring& Pattern)
	{
		const auto Day = Value.GetDate();
		SYSTEMTIME Native{};
		Native.wYear = static_cast<WORD>(Day.GetYear());
		Native.wMonth = static_cast<WORD>(Day.GetMonth());
		Native.wDay = static_cast<WORD>(Day.GetDay());
		Native.wDayOfWeek = static_cast<WORD>(Weekday(Day));
		Native.wHour = static_cast<WORD>(Value.GetHour());
		Native.wMinute = static_cast<WORD>(Value.GetMinute());
		Native.wSecond = static_cast<WORD>(Value.GetSecond());
		const wchar_t* Mask = Pattern.empty() ? nullptr : Pattern.c_str();
		const auto Write = [&](wchar_t* Buffer, int Capacity)
		{
			if (Time)
				return GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, Mask ? 0 : TIME_NOSECONDS, &Native, Mask, Buffer, Capacity);
			return GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, Mask ? 0 : DATE_SHORTDATE, &Native, Mask, Buffer, Capacity, nullptr);
		};
		const int Length = Write(nullptr, 0);
		if (!Length)
			throw std::system_error(GetLastError(), std::system_category(), "Measure calendar text");
		std::wstring Result(Length, L'\0');
		if (!Write(Result.data(), Length))
			throw std::system_error(GetLastError(), std::system_category(), "Format calendar text");
		Result.pop_back();
		return Result;
	}

	inline std::wstring WeekdayCaption(TCalendarWeekStart First, int Column)
	{
		// January 2, 2000 was a Sunday.
		return Format(TCivilDateTime({ 2000, 1, 2 + (static_cast<int>(First) + Column) % 7 }), false, L"ddd");
	}
} // namespace Dcl::Detail::Calendar
