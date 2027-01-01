# Component Workbench

The Workbench is a native application built from `ComponentWorkbench.dclForm`, generated field and event bindings, and C++ handlers. It links DCL and the application-defined Meter component into one executable. Apply raises the meter by five and refreshes its bound inspector. The second grid holds an independent note.

The toolbar and status bar stay pinned to the form as the body scrolls. The checked list and check group include duplicate and empty labels so that selection and check state can be edited independently. The form also contains date and calendar controls, actions, menus, images, application events, timers, notifications, help configuration and a process component.

Build and verify the checked-in example from the repository.

```bash
cmake --build --preset msvc-debug --target dcl_component_workbench
../build/msvc-x64/Debug/dcl_component_workbench.exe --verify
```

Verification loads the form hidden and exercises its generated bindings, native controls, commands and saved geometry. Run the executable without arguments for the interactive application. To edit Meter alongside the stock components, open the form in the designer with the Meter design package loaded. [Form designer](../../docs/designer-shell-usage.md#try-it-with-the-component-workbench)
