# Application color modes

A DCL application can be light, dark, or follow the Windows setting. Set `ColorMode` on the application before the first form is shown, or change it while forms are open.

```cpp
Dcl::TApplication Application(Context);
Application.ColorMode = Dcl::TColorMode::System;
```

- `Light` is the default.
- `Dark` uses the dark colors.
- `System` follows the app color setting of Windows, also when it changes while the program runs.

Dark mode needs Windows 10 version 1809 or later. Earlier versions stay light. Windows high contrast wins over all three modes.

`GetColorMode()` returns the mode you set. `IsDarkModeEnabled()` tells whether the program is dark at the moment. `OnColorModeChanged` runs when either of them changes.

Windows draws the title bars. If the user has turned on accent colors for title bars, they keep those colors in both modes.

## Colors that follow the mode

Use `TSystemColor` roles for [control colors](windows-colors-usage.md). Fixed RGB colors and images stay as they are.

For your own GDI drawing, include `dcl/windows_color_mode.hpp` and call `Dcl::SystemColor(COLOR_WINDOWTEXT)` or `Dcl::SystemColorBrush(COLOR_WINDOW)` instead of the Windows functions. DCL owns the brush, so do not delete it. If you keep colors or brushes of your own, renew them in `PresentationChanged`.

`Dcl::IsDarkModeEnabled()` from the same header gives the same answer without an application object. It is false in high contrast and already has the new value when `PresentationChanged` runs.

When you change the mode, a hidden page or panel that already has windows can wait until it is shown to apply the window theme and receive `PresentationChanged`. Several switches while it is hidden give one notification with the current mode before the first paint. If a font or DPI change requires an earlier notification, DCL first updates the window theme. Color, font and size properties stay current while the page is hidden.

## Theme parts in custom controls

A control that draws Windows theme parts needs another theme class in Dark mode. Choose it with `Dcl::IsDarkModeEnabled()`, for example `DarkMode_Explorer::TreeView` or `Explorer::TreeView`, and open the theme again in `PresentationChanged`. For names of the form `App::Class`, such as `DarkMode_Explorer::TaskDialog`, pass a null window to `OpenThemeData`. With a window, the theme set on that window can win and the function returns null.

## In the designer

**View > Color Mode** sets the mode of the designer and of the form you edit. The choice is a setting of the designer and is not stored in the form. It is saved in `%LOCALAPPDATA%/DCL/Designer/appearance.json`.
