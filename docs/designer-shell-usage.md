# The form designer

`dcl_designer.exe` creates and edits forms. It saves them as `.dclForm` files, which your program loads or compiles in, see [From the designer to an application](generated-form-example-usage.md).

The window has the form in the middle, the toolbox and the component list on one side and the inspector on the other. Nonvisual components such as timers appear in the tray below the form.

## Files

The **File** menu creates a form (Ctrl+N), a frame or a data module, opens (Ctrl+O) and saves (Ctrl+S, Ctrl+Shift+S for a new name). If there are unsaved changes, New, Open and Exit ask first.

A form with controls from packages that are not loaded still opens. The unknown controls appear as placeholders and keep all their data, see [Forms with unknown classes](unknown-class-preservation.md). **Components > Packages** adds packages, see [Component packages](component-packages-usage.md#use-a-package-in-the-designer), which also lists the options of the command line.

## Add components

Click a component in the toolbox, then click the container on the form that should hold it. Escape puts the component back. Enter or a double-click in the toolbox places it at once in the selected container.

The search field finds components by name, class and related words. All words you type must match. `#Container` finds a tag. Components from packages have their own pages after the built-in ones.

Nonvisual components go to the tray, wherever you click.

**File > New data module** puts the component area in the middle of the window. Choose a nonvisual component from the toolbox and click in that area to add it. To use the saved module in a form, choose **File > Add data module** and select the file. Shared components appear in the inspector under names such as `Shared.Icons`. Add actions and edit menus in the module's component area. In the form choose the shared action or menu in the inspector, for example `Shared.Commands.Apply` under **Action** or `Shared.Popup` under **ContextMenu**. To edit the shared components, choose the module under **File > Open data module**. See [Data modules](data-modules-usage.md).

**Edit > Add DropDown** gives a toolbar button its menu. The menu also has commands to add actions, menu items, check groups and other parts, depending on the selection.

## Select and arrange

| Action | Effect |
| --- | --- |
| Click | Selects a control |
| Ctrl+click or Shift+click in the component list or tray, Ctrl+Space | Selects several components. The last one is the primary component. |
| Escape | Selects the parent, or cancels a drag |
| F6 | Shows the selected component on the form, for example on a page that is not open |
| Drag a selected control | Moves it |
| Drag a grip | Changes the size. The form has grips at the right and bottom. |
| Ctrl+arrow | Moves by 1 logical unit, with Shift by 10 |
| Shift+arrow | Changes the size to the next grid line |
| Right-click, Shift+F10 | Opens the context menu |
| Tab | Leaves the form area |

While you drag, a red frame means that the control cannot go there. In a stack or flow panel, Ctrl+arrow changes the order, and in a grid panel the cell. An aligned control can be resized only at its free side.

A sign in the component list marks components that are hidden or on a page that is not open.

The **Format** menu aligns several controls to the primary one, gives them the same size, centers them in their parent and moves them to the front or back.

### Grid

**View > Snap to Grid** aligns controls while you drag them and is on by default. **Show Grid** displays the grid, and **Grid spacing** sets the distance from 1 to 256 logical units (default 8). The settings apply to all forms and are not stored in them.

### Move to another container

**Edit > Move to parent** opens a list of the containers that accept the selected controls. They keep their size and their place on the form, unless they are aligned. Controls inside a moved control move with it. Dragging always stays inside the same container.

### Pages

Click a tab to edit its page. **Edit > Pages** adds, inserts, deletes and moves pages. **Set as Active Page** decides which page is open when the program starts.

## Copy, paste and delete

Cut, copy and paste work within a form, between forms and between two designer windows. Names stay if they are free, otherwise they get the next number. A reference to a component that was not copied is connected to the component with the same name in the target form. If there is none, it is cleared, and the status bar tells you.

Delete removes a component with everything it owns. If another component needs it, the designer refuses and names the reference.

Every change can be undone with Ctrl+Z and repeated with Ctrl+Y.

## Inspector

The inspector shows the properties and events of the selection. Enter, leaving the field or choosing from a list sets a value as one undo step. Escape restores the old value. If a value is not allowed, the text stays and the reason appears below. Correct it or press Escape before you continue. The keys are the same as in every [property grid](windows-property-grid-usage.md#keyboard).

With several components selected, it shows the properties they have in common. Bold values differ from the default.

Items, columns, images, menus, toolbars and similar lists have their own editors. Open them with the button on the row or from the **Edit** menu. The menu and toolbar editors stay open beside the main window, the others are closed with OK or Cancel.

For an event, enter the name of the handler. The designer does not write C++ code. The generated header of the form requires a function with this name in your program, see [Form bindings](form-bindings-usage.md). Clear the name to remove the handler.

In an embedded frame, **Edit > Revert to inherited value** takes back a change, and **Edit > Edit frame** opens the frame itself.

## View and messages

The panels can be moved, docked at another side and hidden in the **View** menu. **Reset Layout** restores the original arrangement. **Color Mode** switches between light, dark and the system setting.

The status bar shows the file, the selection, its position and size, and messages. Double-click a message, or use **View > Status details**, to read all of it. If a control could not be displayed, correct the cause and choose **View > Retry Preview** (F5). The form itself is not damaged by this.

The designer keeps its settings in `%LOCALAPPDATA%\DCL\Designer`: `layout.json`, `grid.json`, `appearance.json` and `packages.json`. If the layout cannot be read, the designer reports it and starts with the original one.

## Try it with the Component Workbench

`examples/component-workbench` is a larger form with a toolbar, a menu and a control from a package. Build the designer, the package and the example, and start the designer with the package:

```sh
cmake --build --preset msvc-debug --target dcl_designer dcl_meter_package dcl_component_workbench
../build/msvc-x64/Debug/dcl_designer.exe --package ../build/msvc-x64/Debug/dcl_meter_package.dll --form examples/component-workbench/ComponentWorkbench.dclForm
```

Change something, save, build `dcl_component_workbench` again and start it. The build creates the C++ header of the form again. If you entered a new handler name, add the function first.
