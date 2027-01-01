# Geometry and DPI

Positions and sizes in DCL are in logical units of 1/96 inch. A button with a width of 80 is 80 pixels wide at 100 percent scale and 120 pixels at 150 percent. DCL converts the values for the monitor and adapts the form when it moves to a monitor with another scale.

A few values are in physical pixels, because they come from Windows: the position of a form on the desktop, mouse positions and measured sizes. They have their own types, so the two cannot be mixed up. Include `dcl/geometry.hpp` for the types. `dcl/windows.hpp` includes it.

## Position and size of a control

```cpp
Edit.SetGeometry(Dcl::TChildGeometry{ { 12, 40 }, 200, 24 });
Form.SetGeometry(Dcl::TFormGeometry{ { 200, 120 }, { 640, 400 } });
```

`TChildGeometry` has the position relative to the content area of the parent, the width and the height. Width and height are optional. Leave out a dimension that the control determines itself, such as the height of a combo box. Setting one that the class does not support, or leaving out one it needs, throws an exception.

`TFormGeometry` has the `DesktopPosition` in physical pixels and the `ClientSize` in logical units. The client size is the area inside the frame, title bar and menu.

`GetGeometry()` returns a `TControlGeometry`, a variant of the two types and `TManagedGeometry`. The last one stands for controls whose place is set by their parent, such as tab sheets.

`GetGeometry()` returns what you set. The size on the screen can differ when the control is [aligned or anchored](windows-layout-usage.md) or limited by a minimum size. Rounding never changes the stored values, however often the scale changes.

`Padding`, `Margins`, minimum and maximum sizes, column widths, toolbar and status panel widths and grid row heights are logical units too. Font sizes are in points, see [Fonts and colors](font-color-values.md). Pictures keep their own pixels, see [Image sources](image-sources.md).

### Where a form appears

If the stored position is outside all monitors, the form opens on the nearest one. A form that is larger than the monitor keeps its size and starts at the upper-left corner of the work area. A centered form is reduced to fit. None of this changes the stored geometry.

## Convert between units and pixels

Your own drawing and hit testing works in pixels. Convert with the scale of the window:

```cpp
#include <dcl/windows.hpp>

void DrawFrame(Dcl::TWinControl& Control, HDC Dc)
{
	const auto Dpi = Control.GetWindowDpi().value();
	const auto Box = Dcl::LogicalToPixels(Dcl::TLogicalBounds{ 4, 4, 120, 24 }, Dpi);
	::Rectangle(Dc, Box.Left, Box.Top, Box.Left + Box.Width, Box.Top + Box.Height);
}
```

`LogicalToPixels` and `PixelsToLogical` take a point, a size or bounds and return the matching type:

| Logical units | Pixels |
| --- | --- |
| `TLogicalPoint` | `TPixelPoint` |
| `TLogicalSize` | `TPixelSize` |
| `TLogicalBounds` | `TPixelBounds` |

Values are rounded to the nearest whole number. Bounds are converted by their edges, so rectangles that touch still touch afterwards. The width can therefore differ by one pixel from the same width converted on its own. Convert bounds as a whole when you draw areas side by side. Converting to pixels and back does not always give the original value.

`TDpi` holds a scale from 1 to 9600, where 96 is 100 percent. It has no default, and other values throw `std::out_of_range`. Negative sizes and results that are too large throw as well.

The functions only scale. They do not convert between screen and client coordinates.

Text heights, theme parts and results of Windows functions are already in pixels. Do not convert them again.

## Measured values

These functions report what is on the screen. They return an empty `std::optional` until the control's window exists, and do not create it.

| Function | Result |
| --- | --- |
| `GetWindowDpi()` | The scale of the window. Two forms on different monitors can differ. |
| `GetNativeBounds()` | The rectangle in pixels: for a form on the desktop, for a child relative to its parent. |
| `GetMinimumClientPixelSize()` | The smallest content size the layout needs. |
| `TToolBar::GetItemRect`, `TStatusBar::GetPanelRect`, `TListView::GetItemRect`, `TPropertyGrid::GetRowRect` | The rectangle of an item in pixels. |

Mouse events and `TListView::HitTest` also use pixels. `TContextMenu::Popup` takes a position in screen pixels.

## When the scale changes

Windows reports a new scale when the user moves a form to another monitor or changes the setting. DCL then renews fonts, icons and theme parts, converts the layout again and keeps the logical size of the form. A minimized or maximized form keeps its state.

`TForm.OnBeforeDpiChange` runs before the form changes and `OnDpiChanged` of each control afterwards, see [Size and display scale](control-input-events.md#size-and-display-scale). A custom control overrides `PresentationChanged` to renew its own fonts, brushes or pictures. `Change.Flags` says what has changed: `Dpi`, `Font`, `Colors`, `Theme` or `Images`. `Change.Dpi` is the current scale.

## Requirements

DCL programs need Windows 10 version 1703 or later and per-monitor DPI awareness (PerMonitorV2). The CMake targets of the SDK add a manifest that sets it. A program that uses DCL without these targets has to declare PerMonitorV2 in its own manifest. DCL does not change the setting. In a process or thread without it, creating a window throws `TWindowHostingError`, whose `GetActualContext()` returns the setting that was found.

Forms and documents can be loaded and edited without any window, so tools that show nothing need no manifest.

## Documents and packages

A form file stores the `Geometry` of a form as `x` and `y` in desktop pixels and `clientWidth` and `clientHeight` in logical units. The `Geometry` of a control has `x`, `y`, `width` and `height` in logical units, relative to its visual parent. Values that match the default of the class are left out.

A class in a [component package](component-packages-usage.md) chooses the kind of geometry it uses and its default size.
