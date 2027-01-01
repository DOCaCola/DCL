#include <dcl/civil.hpp>
#include <chrono>
#include <stdexcept>

namespace Dcl
{
	TCivilDate::TCivilDate(int Year, int Month, int Day)
		: Year_(Year)
		, Month_(Month)
		, Day_(Day)
	{
		if (Year < 1753 || Year > 9998 || Month < 1 || Month > 12 || Day < 1 || Day > 31 || !(std::chrono::year{ Year } / Month / Day).ok())
			throw std::invalid_argument("Expected a Gregorian date between 1753-01-01 and 9998-12-31.");
	}

	TCivilDateTime::TCivilDateTime(TCivilDate Date, int Hour, int Minute, int Second, int Millisecond)
		: Date_(Date)
		, Hour_(Hour)
		, Minute_(Minute)
		, Second_(Second)
		, Millisecond_(Millisecond)
	{
		if (Hour < 0 || Hour > 23 || Minute < 0 || Minute > 59 || Second < 0 || Second > 59 || Millisecond < 0 || Millisecond > 999)
			throw std::invalid_argument("Invalid civil time of day.");
	}

	TCivilPropertyValue ParseCivilValue(std::string_view Text)
	{
		if (Text == "auto")
			return TCivilAutomatic{};
		if (Text == "start")
			return TCivilSameAsStart{};
		const bool WithTime = Text.size() == 23;
		if ((!WithTime && Text.size() != 10) || Text[4] != '-' || Text[7] != '-' ||
			(WithTime && (Text[10] != 'T' || Text[13] != ':' || Text[16] != ':' || Text[19] != '.')))
			throw std::invalid_argument("Expected YYYY-MM-DD or YYYY-MM-DDTHH:MM:SS.mmm.");
		const auto Digits = [&](unsigned Offset, unsigned Width)
		{
			int Result = 0;
			for (const auto C : Text.substr(Offset, Width))
			{
				if (C < '0' || C > '9')
					throw std::invalid_argument("Expected ASCII digits in civil value.");
				Result = Result * 10 + (C - '0');
			}
			return Result;
		};
		const TCivilDate Date(Digits(0, 4), Digits(5, 2), Digits(8, 2));
		if (!WithTime)
			return Date;
		return TCivilDateTime(Date, Digits(11, 2), Digits(14, 2), Digits(17, 2), Digits(20, 3));
	}

	std::string FormatCivilValue(const TCivilPropertyValue& Value)
	{
		if (std::holds_alternative<TCivilAutomatic>(Value))
			return "auto";
		if (std::holds_alternative<TCivilSameAsStart>(Value))
			return "start";
		const auto* Time = std::get_if<TCivilDateTime>(&Value);
		const auto Date = Time ? Time->GetDate() : std::get<TCivilDate>(Value);
		std::string Result = Time ? "0000-00-00T00:00:00.000" : "0000-00-00";
		const auto Put = [&](unsigned Offset, unsigned Width, int N)
		{
			while (Width)
			{
				Result[Offset + --Width] = static_cast<char>('0' + N % 10);
				N /= 10;
			}
		};
		Put(0, 4, Date.GetYear());
		Put(5, 2, Date.GetMonth());
		Put(8, 2, Date.GetDay());
		if (Time)
		{
			Put(11, 2, Time->GetHour());
			Put(14, 2, Time->GetMinute());
			Put(17, 2, Time->GetSecond());
			Put(20, 3, Time->GetMillisecond());
		}
		return Result;
	}
} // namespace Dcl
