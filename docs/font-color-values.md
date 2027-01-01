# Fonts and colors

Every control has a `Font`, and controls that show content have a `BackgroundColor` and a `TextColor`. This guide describes the values and how they are inherited and stored. [Control colors](windows-colors-usage.md) says which controls use which colors.

## Fonts

```cpp
Form.Font = Dcl::TSystemMessageFont{};
Label.Font = Dcl::TExplicitFont{ L"Segoe UI", 14 * 64, FW_SEMIBOLD };
Edit.Font = Dcl::TParentFont{};
```

A font value (`TFontValue`) is one of three things.

- `TParentFont` takes the font of the visual parent. This is the default of controls. When the parent's font changes, the control follows.
- `TSystemMessageFont` is the font Windows uses for message boxes, normally Segoe UI 9 pt. It follows the Windows settings and is the default of forms.
- `TExplicitFont` is a font of your choice.

Without a font of your own, a whole program uses the system font. That is usually the best choice. For a heading, use the family of the system font with another size or weight.

| Member of `TExplicitFont` | Meaning |
| --- | --- |
| `Family` | The font name, at most 31 characters. Required. |
| `PointSize64` | The size in 1/64 point, from 64 (1 pt) to 32768 (512 pt). 9.5 pt is `608`. |
| `Weight` | 1 to 1000. 400 is normal, 700 is bold. |
| `Italic`, `Underline`, `StrikeOut` | False by default. |

`PointSize64` and `Weight` have no default, so always set them. Values out of range throw. Points are independent of the display scale, and DCL creates the right font for each monitor.

If the font is not installed, Windows picks a similar one. `Font` keeps the name you set.

The font comes from the visual parent, not from the owner. A control without a parent uses the system font for `TParentFont`.

### Fonts set through Windows messages

Other code can send `WM_SETFONT` to a control. The control then shows that font until its window is destroyed or you assign `Font`, which also works with the same value. `ClearNativeFontOverride()` returns to the managed font without changing `Font`. `Font` never reports the foreign font, and child controls do not inherit it. The sender owns the font handle, must keep it while the control uses it and must replace it when the scale changes.

## Colors

A color value (`TColorValue`) is `TParentColor`, a `TSystemColor` or a `TRgbColor`.

The system colors are `Window`, `WindowText`, `ControlFace`, `ControlText`, `Highlight`, `HighlightText`, `GrayText`, `InfoBackground`, `InfoText`, `HotText`, `Shadow` and `Light`. They follow the Windows settings and the [color mode](dark-mode-usage.md) while the program runs. `TRgbColor` has a red, a green and a blue part from 0 to 255 and no transparency.

In high contrast, controls show system colors instead of your colors. The stored values stay and return when high contrast is turned off.

## In a form file

| Value | Stored as |
| --- | --- |
| `TParentFont`, `TParentColor` | `"Parent"` |
| `TSystemMessageFont` | `"SystemMessage"` |
| `TExplicitFont` | A record such as `{"family":"Segoe UI","pointSize":9.5,"weight":700}`. The weight is left out when it is 400, and the styles when they are off. |
| `TSystemColor` | The name, for example `"WindowText"`. |
| `TRgbColor` | `"#204080"` |

A value that is the default of the class is left out. Setting a form to the parent font therefore writes `"Font": "Parent"`, while a button with the parent font writes nothing.

Unknown names, missing members and values out of range are errors when the file is read.

## In the inspector

The `Font` and color rows open a dialog. The font dialog offers **Parent**, **System message** and **Explicit**, searches the installed fonts and shows a preview. The size accepts steps of 1/64 point, and for a value in between the dialog suggests the nearest ones. When several controls are selected and differ, the dialog leaves the differing settings open. **OK** then sets one complete font on all of them, so choose every setting first.

Your own programs can open the dialog with `TFontEditorDialog` from `dcl/windows_dialogs.hpp`. For the ordinary Windows font dialog, use `TFontDialog`, see [Dialogs](windows-dialogs-usage.md).
