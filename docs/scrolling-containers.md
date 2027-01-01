# Scrolling containers

`TScrollBox` (`dcl/windows_scrolling.hpp`) is a panel that shows scroll bars when its children do not fit. `TForm` can do the same with `AutoScroll`. `TPageScroller` scrolls one child with arrow buttons and suits narrow toolbars.

```cpp
auto& Box = Form.Create<Dcl::TScrollBox>();
Box.Parent = &Form;
Box.Align = Dcl::TAlign::Client;
Notes.Parent = &Box;
Notes.SetGeometry(Dcl::TChildGeometry{ { 8, 8 }, 400, 1200 });
```

## Range

With `AutoScroll` the visible children decide how far the content reaches. It is on by default for `TScrollBox` and off for `TForm`. Hidden children do not count. Children that start left of or above zero are cut off there.

The position of a child is its place in the content. Scrolling does not change it, and the form does not store the scroll position. Aligned children use the area of the content.

## Scrolling from code

- `GetScrollOffset()` is the current position in logical units.
- `SetScrollOffset(Point)` scrolls. A position past the end becomes the end, and a negative one is refused.
- `GetScrollExtent()` is the size of the content.
- `ScrollInView(Control)` scrolls as little as needed to show a child, or a child of a child.

All of them except `GetScrollOffset()` need an existing window. A control that receives the focus is scrolled into view automatically.

The wheel scrolls vertically, or horizontally if the container has no vertical range.

## Scroll bar values

`HorzScrollBar` and `VertScrollBar` are `TControlScrollBarValue` records. Replace the whole record to change a field.

```cpp
Box.VertScrollBar = Dcl::TControlScrollBarValue{ .Increment = 24, .Margin = 8 };
```

| Field | Default | Meaning |
| --- | --- | --- |
| `Increment` | 8 | Distance of one line for the arrows and the wheel, 1 to 32767 |
| `Margin` | 0 | Extra space that `ScrollInView` and focus changes keep around the control, 0 to 65535 |
| `Range` | 0 | Content size while `AutoScroll` is off |
| `Tracking` | true | The content moves while the thumb is dragged. False moves it when the thumb is released. |
| `Visible` | true | False hides the bar and stops scrolling in that direction |

Setting `Range` turns `AutoScroll` off, and turning `AutoScroll` on resets the ranges to 0. A form file with `AutoScroll` on and a range is refused.

## Forms and nested controls

A scrolling form keeps its window size when a bar appears, and the area for the children gets smaller. `ClientSize` includes the scroll bars.

A track bar, scroll bar or list inside a scrolling container handles its own scroll messages. `TScrollBox` has the usual mouse, enter and exit events, and its `BorderStyle` is `Single` (default) or `None`.

## Page scroller

`TPageScroller` shows arrow buttons at both ends when its `Control` is longer than the available space.

```cpp
Scroller.Orientation = Dcl::TRangeOrientation::Horizontal;
Tools.Parent = &Scroller;
Scroller.Control = Dcl::TComponentRef<Dcl::TWinControl>(Tools);
```

`Control` must be a direct child with its own window and `Align` set to `None`. Other children stay where they are. The scroller keeps the length of the control and adjusts the other side to its own size. When the control is moved to another parent or destroyed, `Control` becomes empty. In the designer, putting a control into an empty page scroller also sets `Control`.

- `ButtonSize` is the size of the arrow buttons, at least 12 (default 12).
- `Margin` (default 0) is the space beside the control.
- `AutoScroll` (default false) scrolls while the mouse is over a button.
- `DragScroll` (default true) lets a drag operation scroll by staying over a button.
- `Position` is the current scroll position. It is limited to the possible range and not stored. A negative value throws `std::out_of_range`.

`OnScroll` runs before each step with `Direction`, `Previous` and `Delta`. Change `Delta` to scroll by another amount, or set it to 0 to refuse the step. The page scroller does not scroll to the control that has the focus.

## Accessibility

Scrolling containers support the Scroll pattern, and controls inside them support ScrollItem, so assistive programs can bring them into view.
