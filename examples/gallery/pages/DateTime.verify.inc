class TDateTimePageCheck final : public TDateTimePage
{
public:
	using TDateTimePage::TDateTimePage;

protected:
	bool OptionApplied() override
	{
		return Demo<TMonthCalendar>("Calendar").WeekNumbers;
	}

	void VerifyExample() override
	{
		const auto expect = [](bool ok, const char* failure)
		{
			if (!ok)
				throw std::logic_error(failure);
		};
		auto& sessionDate = Demo<TDateTimePicker>("SessionDate");
		auto& startTime = Demo<TDateTimePicker>("StartTime");
		auto& calendar = Demo<TMonthCalendar>("Calendar");
		const auto pressUp = [](TWinControl& control)
		{
			SetFocus(control.GetHandle());
			SendMessageW(control.GetHandle(), WM_KEYDOWN, VK_UP, 0);
			SendMessageW(control.GetHandle(), WM_KEYUP, VK_UP, 0xC0000001);
		};

		// The Up key steps the focused field of the session date, and the calendar follows.
		const auto originalDate = sessionDate.DateTime.GetDate();
		pressUp(sessionDate);
		const auto steppedDate = sessionDate.DateTime.GetDate();
		expect(steppedDate != originalDate && calendar.Date == steppedDate, "The calendar did not follow the session date picker");

		// A click on another day of the calendar moves the session date to it.
		const auto cell = [&calendar](int row)
		{
			MCGRIDINFO info{ sizeof(info) };
			info.dwPart = MCGIP_CALENDARCELL;
			info.dwFlags = MCGIF_RECT | MCGIF_DATE;
			info.iRow = row;
			info.iCol = 3;
			if (!SendMessageW(calendar.GetHandle(), MCM_GETCALENDARGRIDINFO, 0, reinterpret_cast<LPARAM>(&info)))
				throw std::logic_error("Calendar did not report its day cells");
			return info;
		};
		const auto date = [](const SYSTEMTIME& day)
		{
			return TCivilDate(day.wYear, day.wMonth, day.wDay);
		};
		auto target = cell(2);
		if (date(target.stStart) == steppedDate)
			target = cell(3);
		const auto centre = MAKELPARAM((target.rc.left + target.rc.right) / 2, (target.rc.top + target.rc.bottom) / 2);
		SendMessageW(calendar.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, centre);
		SendMessageW(calendar.GetHandle(), WM_LBUTTONUP, 0, centre);
		expect(calendar.Date == date(target.stStart) && sessionDate.DateTime.GetDate() == date(target.stStart),
			"The session date did not follow the calendar click");

		// The Up key steps the start time, and the page logs the new time.
		const auto originalTime = startTime.DateTime;
		pressUp(startTime);
		const auto time = startTime.DateTime;
		expect(time.GetHour() != originalTime.GetHour() || time.GetMinute() != originalTime.GetMinute(), "The Up key did not change the start time");
		expect(LoggedDetails == std::format(L"{:02}:{:02}", time.GetHour(), time.GetMinute()), "The start time change was not logged");
	}
};
