# Month calendar

`TMonthCalendar` (`dcl/windows_month_calendar.hpp`) shows the Windows month calendar inside a form. It selects one day or a range of days. For a calendar that drops down from a field, use a [date picker](date-time-picker.md).

```cpp
auto& Calendar = Form.Create<Dcl::TMonthCalendar>();
Calendar.Parent = &Form;
Calendar.MultiSelect = true;
Calendar.MaxSelectRange = 7;
Calendar.SetSelectionRange(Dcl::TCivilDate{ 2028, 2, 29 }, Dcl::TCivilDate{ 2028, 3, 4 });
```

## Selecting dates

`Date` and `EndDate` are the first and last selected day. With `MultiSelect` off (the default) they are the same day. `MaxSelectRange` limits the number of days, counts both ends and defaults to 31. Reducing it shortens a longer selection at its end. Turning `MultiSelect` off leaves only the start.

A new calendar starts at the current day, and the designer shows January 1, 2000 as a placeholder. A form can store a fixed date or this automatic start. `ResetDate()` returns to the automatic start and `ResetEndDate()` makes the end follow the start. `GetConfiguredDate()` and `GetConfiguredEndDate()` return what the form stores. The user's selection does not change it.

`MinDate` and `MaxDate` limit the calendar and default to 1753-01-01 and 9998-12-31. Changing one of them moves the selection into the range. `SetSelectionRange` sets both ends of the selection, and `SetRange` sets the limits and the selection together. A minimum after the maximum, an end before the start, or a range that is too long throws an exception and changes nothing.

## Display

- `FirstDayOfWeek` is `LocaleDefault` or a weekday.
- `WeekNumbers` (default false) shows the week numbers.
- `ShowToday` (default true) shows today's date below the calendar.
- `ShowTodayCircle` (default true) marks today in the grid.

The default size is 240 x 180 and shows one month. A larger control shows as many months as fit.

## Events

`OnChange` runs when the user changes the selected days, and both ends are already up to date. `OnSelect` runs when the user has finished a selection, also when the same day is clicked again. If both apply, `OnChange` runs first. Changes from code raise no events.

`OnGetMonthBoldInfo` asks which days of a month to show in bold. The mask starts at zero. Set bit 0 for day 1, bit 30 for day 31.

```cpp
Calendar.GetOnGetMonthBoldInfo().BindRuntime(Form,
	[](Dcl::TComponent&, unsigned Year, unsigned Month, std::uint32_t& Days)
	{
		if (Month == 12)
			Days |= 1u << 23; // December 24
	});
Calendar.RefreshBoldDays();
```

`RefreshBoldDays()` asks again for the visible months. Call it when your data changes. The bold days are not stored in the form.

## Calendar views and drop-down calendars

`TCalendarView` and `TCalendarPicker` (`dcl/windows_pickers.hpp`) are drawn by DCL. The view fills its area, and the picker shows the same calendar in a popup.

`FirstDayOfWeek` defaults to `Sunday` and takes any weekday. `LocaleDefault` works only on `TMonthCalendar`. `TCalendarView` also has `SelectionMode` (`None`, `Single` or `Multiple`, read with `GetSelectedDates()`), `DisplayMode` (`Month`, `Year` or `Decade`), `GetDisplayDate()` and `SetDisplayDate()` for the visible period, and `HighlightToday` with `TodayColor`.

`OnChangeView` passes the previous and the new display mode when the user switches between the month, year and decade views. Going to another month is not a view change. `OnChange` reports the selected date. In the picker, a click on a day or Enter accepts the date and Escape keeps the old one.

## Accessibility

The calendar reports its selection and its grid. Days can be selected, and invoking a month or year in a higher view opens it.
