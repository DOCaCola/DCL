#pragma once
#include <dcl/windows_month_calendar.hpp>
#include <commctrl.h>

namespace Dcl::Detail
{
	struct TCalendarAccess
	{
		struct TWrite;
		static DWORD Style(const TMonthCalendar&);
		static void Project(TMonthCalendar&);
		static bool Notify(TMonthCalendar&, const NMHDR&);
		static void Select(TMonthCalendar&, TCivilDate, TCivilDate, bool Final, bool ProjectNative);
		static std::pair<TCivilDate, TCivilDate> Effective(const TMonthCalendar&);
		static std::uint64_t Period(const TMonthCalendar&);
		static void RefreshLocale(TMonthCalendar&);
		static void Refresh(TMonthCalendar&);
		static TPropertyValue Read(const TMonthCalendar&, std::size_t);
		static void Set(TMonthCalendar&, std::size_t, const TPropertyValue&, bool Reset = false);
		static std::unique_ptr<TPreparedPropertyWrite> Prepare(TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static void Apply(TComponent&, std::span<const TPropertyValue>);
	};
} // namespace Dcl::Detail
