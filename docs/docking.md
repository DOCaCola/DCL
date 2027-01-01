# Drag and drop, and docking

This guide covers two things that start with dragging a control. Drag and drop moves data between controls or from another program. Docking moves whole tool panels between the edges of a window, tabs and floating windows.

## Starting a drag

Set `DragMode` to `TDragMode::Automatic` on the source, and a press of the left button followed by a movement starts the drag. With `Manual` (the default), call `BeginDrag()` yourself, usually in `OnMouseDown`.

`BeginDrag(Immediate, Threshold)` waits until the mouse has moved by the system's drag distance. Pass a distance in pixels as the second argument, or true as the first to start at once. `EndDrag(false)` cancels. Escape and losing the mouse capture also cancel.

The source receives `OnStartDrag` and `OnEndDrag` with a `TDragObject&`. In the start event you can set the cursors `DragCursor` and `RejectCursor`. DCL does not take ownership of them. In the end event, `Target` and `Effect` tell what happened. After a cancelled drag `Target` is null and `Effect` is `TDragEffect::None`.

A list box selects the item under the mouse before `OnStartDrag`, so read `GetCurrentIndex()` or `GetCurrentIndices()` there. In a list box with multiple selection, dragging a selected item keeps the selection, and a press with Ctrl or Shift only changes the selection. Dragging a row of a check list does not change its check. A tree starts a drag on the icon or the label of a node.

Drags that start in a DCL control stay inside the program. They offer Copy, Move and Link.

## Receiving data

Set `AllowDrop` (default false) on the target. The control then receives drags from the program itself and from other programs such as Explorer. Windows does not let a normal program drop onto one that runs as administrator.

The innermost enabled control with `AllowDrop` under the mouse gets the events. Children without it pass the drag on to their parent. If a target refuses, its parents are not asked. A rich edit handles text drags itself. Set `AllowDrop` on the rich edit to use your events instead. Changing it at runtime clears the undo history of the editor.

```cpp
Target.AllowDrop = true;
Target.GetOnDragEnter().BindRuntime(Form,
	[](Dcl::TComponent&, Dcl::TDragArgs& E)
	{
		if (E.Data.ContainsFiles())
			E.Effect = E.AllowedEffects & Dcl::TDragEffect::Copy;
	});
Target.GetOnDragDrop().BindRuntime(Form,
	[&](Dcl::TComponent&, Dcl::TDragArgs& E)
	{
		QueueFiles(E.Data.GetFiles());
	});
```

| Event | When | `Effect` at the start |
| --- | --- | --- |
| `OnDragEnter` | The drag reaches the control | `None`. Choose an allowed effect to accept. |
| `OnDragOver` | The mouse moves, or Ctrl, Shift or Alt changes during a drag inside the program | The effect you chose last. Set `None` to refuse this position. |
| `OnDragLeave` | The drag leaves or is cancelled | |
| `OnDragDrop` | The user drops | The accepted effect. Set `None` if the data could not be used. |

`TDragArgs` holds the `Source` control (null for another program), the position in `ScreenPosition` and `ClientPosition` in pixels, the keys and buttons in `Shift`, and the `AllowedEffects`. A [report list](windows-list-view-usage.md) also proposes a `DropPosition`.

**With `Move`, the other program deletes its original.** Use `Copy` when you only open or read files.

`Data` gives access to the content.

- `ContainsFiles()` and `GetFiles()` return file paths, or an empty vector.
- `ContainsText()` and `GetText()` return Unicode text, or an empty string.
- `ContainsFormat(Id)` and `GetData(Id)` return the bytes of any other format, or an empty optional. Custom formats are registered through the [clipboard](application-clipboard-usage.md).
- `GetKeys()` returns the item keys when a list view drags its rows.

The data is valid only inside the event. The other program waits until `OnDragDrop` returns, so copy what you need and start long work or dialogs afterwards. An exception in a handler refuses the drop and is reported like other [unhandled exceptions](native-controls-usage.md#unhandled-exceptions).

## Docking a tool

A tool is any control, usually a `TFrame` or a panel. The place where it docks is a container with `DockSite` set. Forms can contain dock sites but cannot be docked themselves. The tool keeps its owner, its data and its event handlers when it moves.

```cpp
Site.DockSite = true;
Site.UseDockManager = true;
Tool.DragKind = Dcl::TDragKind::Dock;
Tool.DragMode = Dcl::TDragMode::Automatic;
Tool.LRDockWidth = 180;
Tool.ManualDock(Site, Dcl::TAlign::Left);
```

With `UseDockManager` the site arranges its tools in panes, as described below. Without it, the site only takes the tool as a child, and the usual `Align` and position rules apply. Docking works in the running program. In the designer, tools stay where you put them.

`ManualDock(Site, Side)` splits the whole site and puts the tool on that side. Name a tool of the site as the third argument to split only its pane. `TAlign::Client` adds the tool as a tab to that pane, or to the last opened pane if you name none.

`LRDockWidth` and `TBDockHeight` are the preferred width and height of a new pane in logical units. With 0, the space is divided equally. The gap between two panes can be dragged and stops at the minimum sizes of the tools.

`ManualFloat({ { x, y }, { width, height } })` puts the tool into its own floating window. The position is in screen pixels, the client size in logical units. `ManualDock` and `ManualFloat` return false when a site refuses.

### Document area

A visible child of the site with `Align` set to `TAlign::Client` that is not docked itself becomes the document area, for example an editor. Tools dock around it and cannot join it as tabs. Name it as the third argument of `ManualDock` to split the space beside it.

### Panes

Each pane has a caption with a pin and a close button. Several tools in one pane show tabs at the bottom. Dragging the caption or a tab drags that tool. Closing sets the tool's `Visible` to false, and setting it to true shows the tool at its old place. The pane with the keyboard focus has a highlighted caption.

The pin button turns the pane into tabs along the edge of the site. Hovering over such a tab slides the tool out until the mouse leaves. A click keeps it open until you click or focus something else. The pin in the slid-out tool puts the pane back.

Panes, tabs and the search boxes inside them have a flat look with fixed light and dark colors that follow the application's [color mode](dark-mode-usage.md). Floating windows have the normal frame of a tool window.

### Dragging a tool

While the user drags a tool, guides appear on the site. The four at the edges split the whole site. The five over a pane split that pane, and the one in the center adds a tab. An outline shows where the tool will go. Dropping it elsewhere makes it float. Dragging the caption of a floating window docks it again, and closing the window hides the tool.

`UndockWidth` and `UndockHeight` are the client size of a tool that is dragged out. With 0 it keeps its current size. When a floating tool is docked, both properties take its last floating size.

A `TControlBar` moves its bands within its rows. `AutoDrag` lets the user drag a band out of the bar, and `AutoDock` accepts bands that are dropped on it. `TDockTabSet` shows one tab for each docked tool.

### Docking events

- `OnStartDock` and `OnEndDock` run on the tool when the user starts and ends a docking drag.
- `OnGetSiteInfo` runs on the site and decides whether it takes part.
- `OnDockOver` runs on the site while a tool is over it. `DockSide` is the chosen side and `DockRect` the target area in screen pixels.
- `OnDockDrop` runs after a tool has been docked.
- `OnUnDock` runs before a tool leaves and can refuse.

Docking has its own events and does not use `AllowDrop`.

## Saving the layout

```cpp
const std::string layout = Form.SaveDockLayout();
// Next start, after the same components have been created
Form.RestoreDockLayout(layout);
```

The result is JSON in UTF-8. Keep it with the user's settings. It holds the panes and their sizes, the tabs, the pinned and hidden tools and the floating windows. Tools and sites are found by their component names, so give all of them a `Name` and keep the names stable. A layout that names a missing component, or that has another format version, is refused with an exception.

The form file stores only what you set in the designer.

If your own container keeps a position for each child, override `SaveChildPlacement` and `RestoreChildPlacement`. DCL saves these values when a tool docks for the first time and gives them back when it returns to its original parent. Grid cells, relative positions and control bar bands already work this way.
