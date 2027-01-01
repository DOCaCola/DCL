#pragma once
#include <dcl/api.hpp>
#include <compare>
#include <string>
#include <string_view>
#include <variant>

namespace Dcl
{
	enum class TCalendarWeekStart
	{
		LocaleDefault,
		Monday,
		Tuesday,
		Wednesday,
		Thursday,
		Friday,
		Saturday,
		Sunday
	};

	class TCivilDate
	{
	public:
		DCL_API TCivilDate(int Year, int Month, int Day);

		int GetYear() const noexcept
		{
			return Year_;
		}

		int GetMonth() const noexcept
		{
			return Month_;
		}

		int GetDay() const noexcept
		{
			return Day_;
		}

		auto operator<=>(const TCivilDate&) const = default;

	private:
		int Year_, Month_, Day_;
	};

	class TCivilDateTime
	{
	public:
		DCL_API TCivilDateTime(TCivilDate Date, int Hour = 0, int Minute = 0, int Second = 0, int Millisecond = 0);

		TCivilDate GetDate() const noexcept
		{
			return Date_;
		}

		int GetHour() const noexcept
		{
			return Hour_;
		}

		int GetMinute() const noexcept
		{
			return Minute_;
		}

		int GetSecond() const noexcept
		{
			return Second_;
		}

		int GetMillisecond() const noexcept
		{
			return Millisecond_;
		}

		auto operator<=>(const TCivilDateTime&) const = default;

	private:
		TCivilDate Date_;
		int Hour_, Minute_, Second_, Millisecond_;
	};

	struct TCivilAutomatic
	{
		bool operator==(const TCivilAutomatic&) const = default;
	};

	struct TCivilSameAsStart
	{
		bool operator==(const TCivilSameAsStart&) const = default;
	};

	using TCivilPropertyValue = std::variant<TCivilAutomatic, TCivilDate, TCivilDateTime, TCivilSameAsStart>;
	DCL_API TCivilPropertyValue ParseCivilValue(std::string_view Text);
	DCL_API std::string FormatCivilValue(const TCivilPropertyValue& Value);
} // namespace Dcl
