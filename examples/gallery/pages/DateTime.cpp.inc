class TDateTimePage : public TExamplePage
{
public:
	using TExamplePage::TExamplePage;

	DclForm_DateTime::Fields FormFields;

	void Handle_OptionClick(TComponent& sender)
	{
		const bool enabled = OptionChecked();
		Demo<TMonthCalendar>("Calendar").WeekNumbers = enabled;
		Log(sender, L"OnClick", enabled ? L"Week numbers visible" : L"Week numbers hidden");
	}

	// Setting Date or DateTime from code raises neither OnChange nor OnSelect, so the session date picker and the calendar
	// can follow each other without a guard against feedback loops.
	void Handle_SessionDateChanged(TComponent& sender)
	{
		const auto date = Demo<TDateTimePicker>("SessionDate").DateTime.GetDate();
		Demo<TMonthCalendar>("Calendar").Date = date;
		Log(sender, L"OnChange", std::format(L"{:04}-{:02}-{:02}", date.GetYear(), date.GetMonth(), date.GetDay()));
	}

	void Handle_CalendarSelected(TComponent& sender)
	{
		const auto date = Demo<TMonthCalendar>("Calendar").Date;
		Demo<TDateTimePicker>("SessionDate").DateTime = TCivilDateTime(date);
		Log(sender, L"OnSelect", L"Session date updated");
	}

	void Handle_StartTimeChanged(TComponent& sender)
	{
		const auto time = Demo<TDateTimePicker>("StartTime").DateTime;
		Log(sender, L"OnChange", std::format(L"{:02}:{:02}", time.GetHour(), time.GetMinute()));
	}
};
