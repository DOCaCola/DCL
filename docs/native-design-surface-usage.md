# Design surface

`TDesignSurface` in `<dcl/windows_design.hpp>` shows a form for editing. The controls look as in the running program but do not react. Your code receives the mouse and keyboard input and decides what it means. The DCL designer is built on it. Use it to write a form editor of your own. To change the form document behind the view, see [Editing model](designer-editing-usage.md).

```cpp
#include <dcl/windows_design.hpp>

Dcl::TUiContext Context;
Dcl::TApplication Application(Context);

auto Preview = Dcl::MakeComponent<Dcl::TForm>(Dcl::TConstructionContext(Context, Dcl::TConstructionMode::Design()));
auto& Button = Preview->Create<Dcl::TButton>();
Button.Parent = Preview.get();
Button.Caption = L"Design button";

auto Shell = Dcl::MakeComponent<Dcl::TForm>(Dcl::TConstructionContext(Context));
auto& Surface = Shell->Create<Dcl::TDesignSurface>();
Surface.Parent = Shell.get();
Surface.Align = Dcl::TAlign::Client;

Shell->Show();
Surface.Attach(*Preview);
Surface.RefreshView();
Application.Run(*Shell);
Surface.Detach();
```

The surface is a panel of the running program. It is created in code only, not stored in form files and not offered in the toolbox. Do not put other controls on it.

## Show a form

The form must be created in design mode, as in the example. Your program owns it. A form can be on one surface at a time.

| Function | Effect |
| --- | --- |
| `Attach(Form)` | Connects the form. Nothing is visible yet. |
| `RefreshView()` | Shows the form, or updates the view after you added, removed or moved components. The surface needs a window, so show its form first. |
| `SuspendView()` | Removes the view and keeps the connection. `RefreshView()` brings it back. |
| `Detach()` | Ends the connection. |
| `GetAttachedForm()`, `IsViewActive()` | The form, and whether it is visible |

Changes of properties such as a caption or a color appear by themselves. `Show()` throws for an attached form, and closing it suspends the view.

Hidden and disabled controls stay visible, so that they can be edited. Pages of a page control that are not active stay hidden. No events of the form run, and accessibility tools cannot operate its controls.

## Input

Derive from `TDesignSurface` and override `DesignInput`:

```cpp
class TEditorSurface final : public Dcl::TDesignSurface
{
public:
	explicit TEditorSurface(Dcl::TConstructionKey Key)
		: TDesignSurface(Key)
	{
	}

protected:
	void DesignInput(const Dcl::TDesignInput& Input) override
	{
		if (Input.Kind == Dcl::TDesignInputKind::PointerDown && Input.Target)
			SelectControl(*Input.Target.Get());
	}
};
```

| `TDesignInput` | Content |
| --- | --- |
| `Kind` | `PointerDown`, `PointerUp`, `PointerMove`, `PointerWheel`, `KeyDown`, `ContextMenu`, `Cancel`, `MenuSelect` or `ViewChanged` |
| `Target` | The control under the mouse, or the form. For a [painted control](painted-controls.md) it is the parent, so compare `FormPosition` with its position. |
| `HitPart` | The toolbar button that was pressed |
| `MenuItem` | The menu item for `MenuSelect` |
| `SurfacePosition`, `FormPosition` | Position on the surface and on the form in logical units |
| `ScreenPosition` | Position in pixels. For a context menu opened with the keyboard it is (-1, -1). |
| `Button` | The Windows mouse message, for example `WM_LBUTTONDOWN` |
| `Key`, `WheelDelta`, `Shift`, `Control`, `Alt` | Key, wheel movement and modifier keys |
| `Generation` | Changes with each new view, see `GetViewGeneration()` |

A press on the surface gives it the focus. To drag, call `BeginCapture()` on the press and `EndCapture()` on the release. If the capture is lost, you get `Cancel` once. End the drag then. `ViewChanged` arrives after the view was rebuilt or moved, so update everything that depends on positions.

`GetDesignCursor()` returns the mouse pointer. `Target`, `HitPart` and `MenuItem` are references that become empty when the component is deleted.

## Positions

The form starts at `(16, 16)` on the surface. `SetViewOrigin` moves it, for example when you scroll.

| Function | |
| --- | --- |
| `SurfaceToForm`, `FormToSurface` | Convert between surface and form in logical units |
| `SurfacePixelsToLogical`, `SurfaceToPixels` | Convert between pixels and logical units |
| `GetFormClientSize()`, `GetFormClientPixelSize()` | Size of the form area. The size in pixels exists only while the view is active. |

## Grid

`SetGrid(TDesignGrid(true, 8))` in a derived class draws points on the form and its containers every 8 logical units. The spacing can be 1 to 256. The grid is hidden by default and is not stored in the form. It only draws. Aligning controls to it is up to your code.

If the grid should change together with other settings, call `PrepareGrid`. It returns an object that checks the change first. `Apply()` then shows it, and `IsCurrent()` says whether it still fits the view.

## Menus

The menu bar of the form is part of the view. A click on an item opens its submenu as a preview and reports `MenuSelect`. No command runs. Override `CanSelectMenu` to refuse a click, for example while the user is dragging.

`OpenContextMenu(Menu, Position, Selected)` shows a context menu of the form in the same way and `CloseContextMenu()` closes it. `CaptureMenuPreview()` and `RestoreMenuPreview(State)` keep the open menu while you rebuild the view.
