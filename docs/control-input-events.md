# Mouse, keyboard and focus events

Controls report mouse and keyboard input, focus changes, size changes and changes of the display scale. This guide also covers the mouse cursor and hints. The event types are in `dcl/windows_input.hpp`, which `dcl/windows.hpp` includes.

```cpp
Edit.GetOnKeyDown().BindRuntime(Form,
	[&](Dcl::TComponent&, Dcl::TKeyEventArgs& Args)
	{
		if (Args.Key == VK_RETURN && Dcl::HasShiftState(Args.Shift, Dcl::TShiftState::Control))
		{
			Args.Key = 0;
			PrintAgain();
		}
	});
```

[Events](typed-events.md) explains how to connect handlers. Drag and drop events are described in [Docking and drag and drop](docking.md).

## Which control has which event

Every control has `OnMouseWheel`, `OnContextPopup`, `OnResize` and `OnDpiChanged`. The other events depend on the class:

| Events | Controls |
| --- | --- |
| `OnClick`, `OnDblClick` | Most controls. Push buttons and check boxes have only `OnClick`. |
| `OnMouseDown`, `OnMouseMove`, `OnMouseUp`, `OnMouseEnter`, `OnMouseLeave` | Forms, panels, labels, images, buttons, edits, lists, trees and most other controls. Not track bars, scroll bars, date pickers and calendars. |
| `OnKeyDown`, `OnKeyPress`, `OnKeyUp` | Forms and controls that take keyboard input. |
| `OnEnter`, `OnExit` | Windowed controls, also containers such as panels. Not forms. |

The inspector lists the events of a class. In C++, connecting an event that the class does not have is a compile error.

A few classes use the name `OnClick` for their own event, such as `TUpDown`, whose handler also receives the direction.

Controls in the designer do not raise these events.

## Mouse buttons and movement

`OnMouseDown` and `OnMouseUp` receive a `TMouseEventArgs`, `OnMouseMove` a `TMouseMoveArgs`:

| Member | Meaning |
| --- | --- |
| `Button` | `Left`, `Right`, `Middle`, `X1` or `X2`. Only for down and up. |
| `Shift` | The modifier keys and mouse buttons that are held down. `Double` marks the second press of a double-click. |
| `ClientPosition` | The pointer in pixels, relative to the control's content. It can be negative or outside while the mouse is captured. |

Test a flag with `HasShiftState(Args.Shift, TShiftState::Control)`.

The control handles the mouse message first and raises the event afterwards. So a list has already selected the row, and an edit already has the focus, when `OnMouseDown` runs. In list boxes and combo boxes, `OnSelectionChange` runs before `OnClick`.

A click raises `OnMouseDown`, `OnClick` and `OnMouseUp`. A double-click raises these three, followed by `OnDblClick`, `OnMouseDown` with `Double` and `OnMouseUp`. There is no second `OnClick`. Releasing the button outside the control raises no `OnClick`. Neither does a press during which the control is hidden or disabled, or loses the mouse capture.

Selecting an item from code does not raise `OnClick`.

## Mouse wheel

`OnMouseWheel` runs before the control scrolls. It receives a `TMouseWheelArgs` and `bool& Handled`:

```cpp
Panel.GetOnMouseWheel().BindRuntime(Form,
	[&](Dcl::TComponent&, const Dcl::TMouseWheelArgs& Args, bool& Handled)
	{
		if (Dcl::HasShiftState(Args.Shift, Dcl::TShiftState::Control))
		{
			Zoom(Args.Delta);
			Handled = true;
		}
	});
```

`Delta` is the value from Windows: 120 for one notch away from the user, and smaller steps from precise wheels and touchpads. `Horizontal` is true for a horizontal wheel. Without `Handled` the control scrolls. If it cannot, its scrolling parent does.

## Context menu requests

`OnContextPopup` runs when the user asks for a context menu, before the control's `ContextMenu` opens. It is raised on the control the user pointed at, even if the menu belongs to a parent. `TContextPopupArgs` contains the `ClientPosition` in pixels. For Shift+F10 or the menu key, `Keyboard` is true and the position is `{-1, -1}`. Set `Handled` to true to show no menu, or your own.

## Keyboard

`OnKeyDown` and `OnKeyUp` report keys as `VK_` codes, `OnKeyPress` reports typed characters. All three run before the control uses the key.

- Set `Args.Key` or `Args.Character` to 0 to keep the key from the control. You can also change it to another key or character.
- `OnKeyDown` and `OnKeyPress` are independent. Clearing the key in `OnKeyDown` still leaves `OnKeyPress` for the same key. To suppress a typed character, clear it in `OnKeyPress`.

A key press goes through these steps until one of them uses it:

1. `OnMessage` and `OnShortCut` of the [application events](application-events-usage.md), then menu and action shortcuts.
2. Dialog keys. Tab and Shift+Tab move to the next control. Enter clicks the focused button or the form's `DefaultButton`, and Esc the `CancelButton`. A control can keep these keys for itself, as a multiline edit does with Enter.
3. The form's key events, if `KeyPreview` is true.
4. The key events of the focused control, then the control itself.

`TForm.KeyPreview` is false by default. With it the form's `OnKeyDown`, `OnKeyPress` and `OnKeyUp` see every key first, for keys that should work anywhere in the form:

```cpp
Form.KeyPreview = true;
Form.GetOnKeyDown().BindRuntime(Form,
	[&](Dcl::TComponent&, Dcl::TKeyEventArgs& Args)
	{
		if (Args.Key == VK_F5)
		{
			Args.Key = 0;
			Reload();
		}
	});
```

If the form clears the key, the control's event does not run. For commands that are also in a menu or toolbar, use an [action with a shortcut](windows-commands-usage.md) instead.

Ctrl+Tab does not move the focus. [Page controls](native-collections-usage.md) use it to change pages, and otherwise it reaches your key events.

## Focus

`OnEnter` runs when a control or one of its children gets the keyboard focus, `OnExit` when the focus moves out of it. When the focus moves between two groups of controls, the events run from the inside out for the group it leaves, then from the outside in for the group it enters. A parent that contains both controls raises nothing.

The events describe the focus within one form. When the user switches to another window or program, no `OnExit` is raised, and no `OnEnter` when the user comes back to the same control. Use the form's `OnActivate` and `OnDeactivate` for that.

## Size and display scale

`OnResize` runs after the size of a control's content has changed, whether by the user, by code or by layout. Moving the control does not raise it.

`OnDpiChanged` receives the old and the new `TDpi` after a window has moved to a monitor with another scale. The layout, fonts and icons are already updated. Use it to pick another animation or to rebuild a drawing cache. Child controls receive it before their form. It is not raised when a control is created.

`TForm.OnBeforeDpiChange` has the same arguments and runs before the form takes its new size. See [Geometry and DPI](geometry-dpi.md).

## Cursors and hints

`Cursor` sets the mouse pointer over a control. `TCursor::Default` leaves the choice to the control, for example the text cursor in an edit. `Application.Screen.Cursor` overrides all controls, for example with `TCursor::Wait` during long work. Set it back to `Default` afterwards.

```cpp
Edit.Hint = L"Search|Searches all open documents";
Edit.ShowHint = true;
```

`Hint` can have two parts, separated by a vertical bar. The first is shown next to the pointer. The second is in `Application.Hint` while the pointer is over the control, for example to show it in a status bar from `OnHint`. A text without a bar serves both purposes.

`ShowHint` turns the hint on. While `ParentShowHint` is true, the control takes the setting from its parent. Setting `ShowHint` turns `ParentShowHint` off. A button with an action shows the hint of the action, followed by its shortcut in parentheses. Turn the shortcut off with `Application.HintShortCuts`.

| Property of `TApplication` | Default | Meaning |
| --- | --- | --- |
| `HintPause` | 500 ms | Time before the first hint appears. |
| `HintShortPause` | 0 ms | Time before the next hint when the pointer moves directly to another control with a hint. |
| `HintHidePause` | 2500 ms | Time until the hint disappears. |

A click, a key press, or leaving the program hides the hint. `OnShowHint` runs before a hint appears. The handler can change the text or set the second argument to false to show nothing.

### Hints for parts of a control

A custom control can show different hints for its items. Override `GetHintAt(TPixelPoint)` and return a `TControlHint` for the item under the pointer:

| Member | Meaning |
| --- | --- |
| `Text` | The hint, with an optional second part after a bar. |
| `ClientBounds` | The area of the item in pixels. The hint stays while the pointer is inside. |
| `ScreenPosition` | Upper-left corner of the hint in screen pixels. Without it the hint appears near the pointer. |
| `MaxWidth` | Width at which the text wraps, in logical units. The default is 400. |
| `Key` | A number that identifies the item. |

Return `std::nullopt` to use the hint of the parent. The default implementation returns `Hint` for the whole control.

Call `RefreshHint()` after scrolling or changing the items, so that the hint is checked again without a mouse movement. If the item is the same, the text is updated in place and the time until it disappears does not start again. If items can change places under the pointer, set `Key`, so that another item in the same place counts as new.
