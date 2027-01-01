# Date and time pickers

`TDateTimePicker` (`dcl/windows_date_time_picker.hpp`) is the Windows date and time field. `TDatePicker`, `TTimePicker` and `TCalendarPicker` (`dcl/windows_pickers.hpp`) are drawn by DCL and open a popup with columns or a calendar.

```cpp
auto& Due = Form.Create<Dcl::TDateTimePicker>();
Due.Parent = &Form;
Due.SetRange({ 2028, 1, 1 }, { 2028, 12, 31 }, Dcl::TCivilDateTime{ { 2028, 2, 29 } });
Due.GetOnChange().BindRuntime(Form,
	[](Dcl::TComponent& Sender)
	{
		const Dcl::TCivilDateTime value = static_cast<Dcl::TDateTimePicker&>(Sender).GetDateTime();
	});
```

## Dates and times

`TCivilDate` and `TCivilDateTime` hold a local calendar date and time without a time zone. The range is 1753-01-01 to 9998-12-31, with milliseconds. Forms store them as `2028-02-29` and `2028-02-29T13:04:05.007`. An invalid day or time is refused.

`DateTime` is the current value. If the form stores no value, the picker starts with the current local date and time, and the designer shows noon on January 1, 2000 as a placeholder. `ResetDateTime()` takes the current time again. `GetConfiguredDateTime()` returns the value the form stores. The user's input does not change it.

`MinDate` and `MaxDate` are both allowed days. Changing one of them moves the value into the range and keeps the time of day. A minimum after the maximum is refused. `SetRange` sets both limits and the value together.

## Appearance

- `Kind` selects `Date` or `Time`. A time field has up and down buttons.
- `DateMode` selects the drop-down calendar (`ComboBox`, the default) or up and down buttons (`UpDown`).
- `DateFormat` selects the user's `Short` (default) or `Long` date format.
- `Format` replaces both with your own pattern. Clear it to return to the user's format.

A pattern uses `d` to `dddd`, `M` to `MMMM`, `yy` and `yyyy` for the date and `h`, `hh`, `H`, `HH`, `m`, `mm`, `s`, `ss`, `t` and `tt` for the time. Date and time can be combined. Put literal words in single quotes. An unknown letter or an unclosed quote throws `std::invalid_argument`.

## Optional values

`ShowCheckBox` (default false) adds a check box in front of the value. `Checked` defaults to true. When the user clears the box there is no value, and the last date is kept for when the box is checked again. Read `GetChecked()` and `GetDateTime()` in `OnChange`.

## Typing a value

With `ParseInput` set (default false), the user can press F2 and type a date in any form that Windows understands for the user's locale. `OnUserInput` receives a `TDateUserInput` with the typed `Text`, the parsed `Value` and `Accept`. Your handler can understand more, for example the word "today", by setting `Value` and `Accept`. A value outside `MinDate` and `MaxDate` is refused.

## Events

`OnChange` runs after the user changed the date, the time or the check box. `OnDropDown` and `OnCloseUp` run when the calendar opens and closes, and `DroppedDown` tells whether it is open. Setting properties from code raises no events, so two controls that show the same date can update each other without a guard.

## Column pickers

`TDatePicker` and `TTimePicker` open a popup with one column for each part of the value. Clicking, dragging or turning the wheel over a column changes a draft. Enter or the check mark accepts it, and Escape or the cross cancels. Leaving the control with the keyboard also cancels.

- `Date` and `Time` are the current values.
- `DateFormat` and `TimeFormat` take the same patterns as above.
- `DropDownCount` is the number of rows, 1 to 4096, default 7. The popup never becomes taller than the screen area.
- `ShowOkCancel` (default true) shows the two buttons. A click outside the popup then cancels. Without the buttons, a click outside accepts.
- `MinuteIncrement` on `TTimePicker` is 1 to 30 minutes, default 1.
- `MinYear` and `MaxYear` limit the years, 1753 to 9998.

`TCalendarPicker` opens a month calendar instead of columns. Its calendar options are described with the [month calendar](month-calendar.md#calendar-views-and-drop-down-calendars).

`OnChange` runs once after an accepted change. `OnCloseUp` runs when the popup closes. `DropDown()` opens the popup and `CloseUp(Accept)` closes it from code. A new `DropDownCount` or `ShowOkCancel` applies the next time the popup opens.

## Accessibility

The field reports its text as the value. It supports Toggle when it has a check box and ExpandCollapse when it has a calendar. The value is empty while the check box is cleared.
