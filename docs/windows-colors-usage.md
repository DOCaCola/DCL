# Control colors

Controls that show content have a `BackgroundColor` and a `TextColor`, among them forms, panels, labels, check boxes, edits, lists, trees and data grids. Buttons, toolbars, status bars, page tabs and splitters always use the system look.

```cpp
Panel.BackgroundColor = Dcl::TRgbColor{ 32, 64, 128 };
Label.BackgroundColor = Dcl::TParentColor{};
Label.TextColor = Dcl::TSystemColor::ControlText;
```

## Color values

A color is one of three things.

- `TParentColor` takes the color of the visual parent. The background and the text color are looked up separately. If no parent has the color, the control uses its default.
- `TSystemColor` is a role such as `Window`, `ControlFace`, `Highlight` or `GrayText`. It follows the Windows settings and the [color mode](dark-mode-usage.md) of the application.
- `TRgbColor` is a fixed color. It does not change in Dark mode.

The getters return the value you set, for example `TParentColor`. The form stores that value too, and leaves out defaults.

Labels, links, group boxes, check boxes and radio buttons take their parent's background by default. Edits, lists, trees and similar controls start with `Window` and `WindowText`, forms with `ControlFace` and `ControlText`. The color of a group box also applies to its interior.

In high contrast every control shows its system colors. The colors you set return when the user turns high contrast off. Selected and disabled text always use system colors.

## Color dialog

`TColorEditorDialog` (`dcl/windows_dialogs.hpp`) is the window the inspector opens for a color. It offers the parent color, the system roles and an RGB value, and has a button for the Windows color picker. `TColorEditorDialogOptions` sets the `Title` and the starting `Value`. `ParentColor` is the color to show as a sample for the parent choice, and `SemanticDefault` the role shown for high contrast. `Accept` can refuse a color with a message.

## Colors in your own controls

A control that draws itself gets the prepared text color, background color and font in the device context that `Paint` receives. Inside a control class, write `::SetTextColor` and `::GetTextColor` for the Windows functions, because `TControl` has methods with the same names.

If the control draws a theme background, draw it only while the color is the default. A color set by the application should win.

To publish the two properties, return the default roles from `GetContentColorDefaults`, and add the result of `MakeContentColorMetadata` (`dcl/windows_colors.hpp`) with the same defaults to the properties, defaults and groups of your class descriptor. [Component packages](component-packages-usage.md) shows a complete class.
