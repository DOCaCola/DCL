# Track bars, progress bars, up-downs and scroll bars

`TTrackBar`, `TProgressBar` and `TUpDown` (`dcl/windows_ranges.hpp`) and `TScrollBar` (`dcl/windows_scrolling.hpp`) are the Windows controls that show or change a number in a range. For scrolling content, use a [scroll box or a scrolling form](scrolling-containers.md).

```cpp
auto& Volume = Form.Create<Dcl::TTrackBar>();
Volume.Parent = &Form;
Volume.SetRange(0, 11, 7);
Volume.GetOnChange().BindRuntime(Form,
	[](Dcl::TComponent& Sender)
	{
		const int level = static_cast<Dcl::TTrackBar&>(Sender).GetPosition();
	});
```

## Range and position

All four controls have `Min` (default 0), `Max` (default 100) and `Position` (default 0) as 32-bit integers. Moving one limit past the other moves the other one too, and the position is moved into the range. `SetRange(Min, Max, Position)` sets all three, throws `std::invalid_argument` if `Min` is above `Max`, and moves the position into the range.

`GetPosition()` is what the user sees. `GetConfiguredPosition()` is the value the form stores. User input changes only the first one, and `SetPosition` sets both. Setting properties from code raises no events.

`Orientation` (`Kind` on the scroll bar) switches between horizontal and vertical and keeps the control's size, so swap width and height yourself.

## Track bar

- `TickStyle` is `Auto` (default), `Manual` or `None`. `Frequency` (default 1) is the distance between automatic ticks. If the ticks would be closer than one pixel, the control draws fewer.
- `SetTick(Position)` adds one tick with the style `Manual`. The control's window must exist (otherwise `std::logic_error`) and the position must be in the range (otherwise `std::out_of_range`). These ticks are not stored, so set them again when the window is recreated.
- `TickMarks` puts the ticks at `BottomRight` (default), `TopLeft` or `Both`.
- `LineSize` (default 1) is the step for the arrow keys. `PageSize` (default 2) is the step for Page Up, Page Down and clicks beside the thumb.
- `SelStart`, `SelEnd` and `ShowSelRange` mark a part of the track.
- `ThumbLength` (default 20) is the size of the thumb in logical pixels. `SliderVisible` hides the thumb.
- `PositionToolTip` shows the value while the thumb is dragged, at `Top`, `Left`, `Bottom` or `Right`. The default is `None`.

`OnChange` runs when the user changes the position. `OnTracking` runs for every scroll message, also when the thumb is released. If both apply, `OnChange` runs first.

## Progress bar

`StepIt()` moves the bar by `Step` (default 10, may be negative) and `StepBy(Delta)` by any amount. Both stop at the ends. `State` is `Normal`, `Error` or `Paused`. `Smooth` draws a continuous bar where the theme supports both looks.

Set `Marquee` when the length of the work is unknown. `MarqueeInterval` (default 10) is the time between animation steps in milliseconds. The position is kept and shows again when you clear `Marquee`.

## Up-down

`TUpDown` is a pair of small arrow buttons. `Associate` connects it to a text edit, which then shows the number.

```cpp
Copies.Associate = Dcl::TComponentRef<Dcl::TTextEdit>(CopiesEdit);
Copies.SetRange(1, 99, 1);
```

The edit must be a single-line `TTextEdit` with the same parent and can belong to only one up-down. Anything else throws `std::invalid_argument`. The up-down does not move next to the edit by itself. The connection is stored in the form and ends when the edit is deleted or moved to another parent.

`Increment` (default 1) is the step. `Wrap` continues at the other end, `ArrowKeys` (default true) lets the arrow keys in the edit change the value, and `Thousands` (default true) shows the group separator of the user's locale.

`OnChanging` runs before a step with `Previous`, `Proposed`, `Direction` and `Allow`. Set `Allow` to false to refuse the step. At the end of the range it runs with the direction `None`. After an accepted step the edit's own change event runs and then `OnClick` with the direction. If the edit contains text that is not a number, the next step starts from the last valid position.

For a complete number field in one control, use `TNumericUpDown` from the [native controls](native-controls-usage.md).

## Scroll bar

`TScrollBar` is a separate scroll bar for content you scroll yourself. `PageSize` is the size of the visible part and sets the length of the thumb. It may be 0 to `Max - Min + 1`, and a larger value is refused. With a page size above 1 the highest position is `Max - PageSize + 1`, which `GetPositionLimit()` returns. `SmallChange` and `LargeChange` (1 to 32767, default 1) are the steps for the arrows and the area beside the thumb.

```cpp
Bar.GetOnScroll().BindRuntime(Form,
	[](Dcl::TComponent&, Dcl::TScrollBarScrollArgs& Args)
	{
		Args.Position -= Args.Position % 10; // stop at multiples of 10
	});
```

`OnScroll` runs before each move with the `Code` (line, page, track, end of scroll and so on), the `Previous` position and the new `Position`, which you can change. Set it to `Previous` to refuse the move. `OnChange` runs after the position has changed.

## Accessibility

Track bars and scroll bars report as sliders, up-downs as spinners and progress bars as read-only. All of them give their range and position as numbers, and a marquee progress bar has no position. A value set by an accessibility client raises `OnChange` on a track bar or scroll bar. It raises no events on an up-down.
