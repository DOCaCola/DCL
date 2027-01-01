# Custom controls

Derive from `TCustomControl` in `<dcl/windows_custom.hpp>` to write a control that draws itself and handles mouse and keyboard. It has its own window, can take the focus and can contain other controls. For a drawing without focus or keyboard, a control without a window is enough, see [Painted controls](painted-controls.md).

```cpp
#include <algorithm>
#include <dcl/windows_color_mode.hpp>
#include <dcl/windows_custom.hpp>

class TLevelBar : public Dcl::TCustomControl
{
public:
	explicit TLevelBar(Dcl::TConstructionKey Key)
		: TCustomControl(Key)
	{
		SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 180, 24 });
		TabStop = true;
	}

	void SetLevel(int Value)
	{
		Level_ = std::clamp(Value, 0, 100);
		Invalidate();
	}

protected:
	void Paint(HDC Dc, const RECT&) override
	{
		RECT Bar{};
		GetClientRect(GetHandle(), &Bar);
		Bar.right = Bar.right * Level_ / 100;
		FillRect(Dc, &Bar, Dcl::SystemColorBrush(COLOR_HIGHLIGHT));
	}

	bool Input(const Dcl::TCustomInput& Value) override
	{
		if (Value.Kind != Dcl::TCustomInputKind::PointerDown || Value.Button != Dcl::TPointerButton::Left)
			return false;
		SetFocus(GetHandle());
		SetLevel(Level_ + 10);
		return true;
	}

private:
	int Level_ = 40;
};
```

Create it like any other control, with `Form.Create<TLevelBar>()` and a `Parent`. A class that you create only in code needs nothing more. To store it in form files and use it in the designer, describe it as shown under [Form files and the designer](#form-files-and-the-designer). `examples/custom-meter` contains a complete control with properties, an event, colors and accessibility.

## Painting

`Paint` receives a device context that is valid during the call and the rectangle that needs painting. Both use physical pixels. The font, the text color and the text background are already set. DCL fills the background first and shows the finished picture in one step, so the control does not flicker. Printing the window uses the same `Paint`.

Call `Invalidate()` after every change that affects the picture. Never call `Paint` yourself.

Convert your own distances with `LogicalToPixels(Value, GetWindowDpi().value())`, so they follow the display scale. `SystemColorBrush` and the other functions in `<dcl/windows_color_mode.hpp>` return the colors for the light or dark mode. Use them instead of `GetSysColorBrush`.

An exception from `Paint` goes to the [application's error handling](native-controls-usage.md#unhandled-exceptions), and the control shows an error mark.

### Background

By default the background is the `BackgroundColor` of the control or the surface of its parent. Two options change this:

- Override `GetThemeElement()` to let Windows draw the background with a visual style. Return the class name and part, for example `TThemeElement{ L"BUTTON", BP_PUSHBUTTON }`, and return the state from `GetThemeState()`. The state may depend on focus, hover or a pressed button. The element may not depend on the font, the DPI or the window. Call `Invalidate()` after either changes.
- Pass `TCustomPaintStyle::Opaque` to the constructor of `TCustomControl` when `Paint` fills the whole update rectangle itself. DCL then skips the background.

A third constructor argument `TCustomPaintBuffering::Direct` makes DCL paint directly to the window. Use it for controls that already hold a finished picture, such as a `TTrendImage`. Override `ReleaseHiddenPaintResources()` to free such pictures while the control is hidden, see [Retained client images](trend-graphs.md#retained-client-images).

## Mouse and keyboard

`Input` receives the mouse and keyboard input of the control. Return true if you handled it. If you return false for a wheel movement, the parent gets it and can scroll.

| `TCustomInput` | Content |
| --- | --- |
| `Kind` | `PointerDown`, `PointerMove`, `PointerUp`, `KeyDown`, `KeyUp`, `Character`, `Wheel`, `HorizontalWheel` or `Cancel` |
| `ClientPosition` | Mouse position in pixels. While the mouse is captured, it can be outside the control. |
| `Button` | The button that was pressed or released. For a move it is `Left` while the left button is held. |
| `Key` | Virtual key code, or the character for `Character` |
| `WheelDelta` | Wheel movement, 120 for one notch. Positive values scroll up, and right for the horizontal wheel. |
| `Shift`, `Control`, `Alt` | Modifier keys |
| `Repeat` | The key repeats because it is held down |
| `DoubleClick` | The second press of a double-click |

A click neither moves the focus to the control nor captures the mouse. Call `SetFocus(GetHandle())` when a click should focus it. For dragging, call `SetCapture(GetHandle())` on the press and `ReleaseCapture()` on the release.

Override `CancelInteraction()` to end a drag that was interrupted, for example because another window took the mouse. It is called whenever the capture ends, also after your own `ReleaseCapture()`, so it must do nothing when no drag is active. `ReleaseInteraction()` is called once before the window goes away.

Arrow keys, Tab and Enter normally move the focus or press the default button. To receive them, override `GetDialogCode()` and return the flags you need, for example `DLGC_WANTARROWS`. `GetClientCursor()` returns the mouse pointer for the control.

`TCustomControl` publishes `OnEnter`, `OnExit`, the key events and the mouse button, move, enter and leave events, see [Input events](control-input-events.md). `OnClick` and `OnDblClick` are there only if your class publishes them with `using Dcl::TControl::GetOnClick;` and `GetOnDblClick`.

## Size, font and colors

| Override | Use |
| --- | --- |
| `Resize(TPixelSize)` | Called in a running program after the client size changed |
| `GetResizeRedraw()` | Which directions repaint the whole control when the size changes. The default is both. Return false for a direction in which only new area has to be painted. |
| `GetResizeEdgeWidth()` | Width in pixels of a border at the right and bottom that has to be repainted when the size changes |
| `GetAutomaticSize()` | The size the control wants, for `AutoSize` |
| `PresentationChanged(const TPresentationChange&)` | Called after the DPI, font, colors, theme or images changed. `Flags` tells what. Renew what you cached and call `Invalidate()`. Do not change the geometry here. |
| `NativeMessage`, `NativeHandleCreated`, `NativeHandleDestroyed` | Window messages and the lifetime of the window |

In the designer, constructors, setters, `Paint` and `PresentationChanged` run as usual. Input and events do not. Do not start timers, threads or other work from them without checking `GetMode()`.

## Accessibility

A custom control appears to screen readers as a pane with its caption. If it shows a value or can be operated, give it a peer as described in [Accessibility peers](accessibility-peers-usage.md).

## Form files and the designer

Three steps make the class available in form files:

1. Describe the class with `StaticIdentity()` and `StaticClass()`, see [Class metadata](metadata-initialization.md).
2. Add the layout properties. `GetCustomControlLayoutMetadata()` returns the properties, defaults and capabilities for alignment, margins, anchors, minimum size, order and tab order. Add `Properties` and `Defaults` to your lists and pass `Capabilities` to the class descriptor. A class derived from a control that already has them must not add them again.
3. Put the class into a [component package](component-packages-usage.md).

If the control publishes click events, also set `Traits.InputEvents |= Detail::InputClick | Detail::InputDoubleClick` in the identity, and pass your events through `Detail::ControlInputEvents<TMeter, Detail::InputClick | Detail::InputDoubleClick>(Events)`. `BackgroundColor` and `TextColor` are described in [Background and text color](component-packages-usage.md#background-and-text-color).

### Build the classes into your own designer

A package is the usual way, because the installed designer can load it. Inside the DCL build you can also link the classes into a designer of your own. Link `Dcl::Designer`, set `TDesignerHostOptions::Components` and `AdditionalPresentation`, and start it with `DclDesigner::StartDesignerHost` from `<dcl/designer_host.hpp>`. The compile definition `DCL_DESIGNER_EXTRA_RESOURCES` names a resource file with the toolbox icons.

`CreateFullFormComponentSet(Additional)` returns the built-in classes together with yours. List a base class before the classes derived from it. A matching bindings generator links `Dcl::FormBindings` and calls `Dcl::RunFormBindings(Count, Arguments, ComponentsFactory)`. The targets `dcl_custom_designer` and `dcl_custom_form_bindings` in `examples/custom-meter` show both.
