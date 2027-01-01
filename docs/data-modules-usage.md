# Data modules

Use a data module to share image lists, dialogs, actions and menus between forms. The module owns its components and has no window. Place visual controls on forms or frames.

## In the designer

1. Choose **File > New data module**. Select the root in the component list and set its **Name** to `Shared`.
2. Select **Image List** in the toolbox and click in the central component area. Name it `Icons`, add pictures in the image list editor and save the module as `Shared.dclForm`.
3. Open the form and choose **File > Add data module**. Select `Shared.dclForm`. For a tree view, open **Images** in the inspector and choose `Shared.Icons`. The preview uses the pictures from the module.

A module can use another module in the same way. While you edit a module, the toolbox hides groups with no usable components. Visual controls, Action Manager, Popup Action Bar, Taskbar and Application Properties are unavailable.

To edit a linked module, choose its name under **File > Open data module**. The designer offers to save any changes to the current document before opening the module. Reopen the form to see the changes. If you rename a component, update references in the forms that use it. The generator reports missing names when you build.

A form stores an image number for each picture it uses. Moving or removing images in a shared list can change what those numbers mean. The editor updates references in the open module only. Before you choose **OK**, confirm that you will check the image numbers in other forms and modules. To change one picture without renumbering others, use **Replace**.

If the designer cannot read a module, the status bar names the file. You can edit and save the form with its references intact. To repair a link after moving a file, choose **File > Add data module** and select the file in its new location. A module with the same root name replaces the previous link and refreshes the preview. **Save As** adjusts the relative paths when you save the form in a different folder.

To stop using a module, choose its name under **File > Remove data module**. This works even if the file is missing. If the designer lists properties that still refer to the module, clear or change them first. An embedded frame keeps its own links. Undo restores a removed link. Make sure all listed files are available before building.

When you copy a control between forms, its shared reference carries over if the destination uses the same module. Otherwise the designer clears that reference and lists it in the status bar.

## Share commands

Add an **Action List** named `Commands` to the module. Choose **Edit > Add Action**, name the action `Apply` and set its caption and `OnExecute` handler. In a form that uses this module, set a button's **Action** to `Shared.Commands.Apply`. A toolbar button and a menu item on a second form can use the same action. Changing the action updates every link.

Set a form's **ActionList** to `Shared.Commands` to use the list's shortcuts there. A link on a button alone does not import shortcuts. The form checks its main menu first, so an action reached through the menu can have a shortcut even when the form uses another list.

Use the menu editor on the module to create a context menu. Set **ContextMenu** on controls in either form to the same menu, for example `Shared.Popup`. A **MainMenu** can be attached to only one form at a time. A closed form keeps its menu and shows it again when reopened. Detach the menu or destroy its form before attaching it to another. To give several windows their own menu bars, put a main menu on each form and link their items to the shared actions.

Implement the handlers on the module class. The sender is the action. Its `ActionComponent` identifies the invoking button, toolbar button or menu item during execution. See [Commands](windows-commands-usage.md) for updates and shortcut handling.

## Define the module

Save this as `Shared.dclForm`. The module name is the root's `name`. Each child has its own component name.

```json
{
    "version": 10,
    "root": {
        "class": "TDataModule",
        "name": "Shared",
        "components": [
            {"class": "TImageList", "name": "Icons"},
            {"class": "TOpenDialog", "name": "Open"}
        ]
    }
}
```

Add images to `Icons` in the module or populate it from code. The [image list guide](image-sources.md) explains the available formats and DPI variants.

## Use the module in a form

In `Main.dclForm`, declare the module by name and give the path relative to this file. Set the `module` field next to `$ref`. The component path starts at the module's children. A reference without `module` stays local to the document.

```json
{
    "version": 10,
    "modules": {"Shared": "Shared.dclForm"},
    "root": {
        "class": "TForm",
        "name": "Main",
        "components": [
            {
                "class": "TTreeView",
                "name": "Folders",
                "parent": "Main",
                "properties": {"Images": {"$ref": "Icons", "module": "Shared"}}
            }
        ]
    }
}
```

A linked frame declares its own modules. Its paths are relative to the frame file. A form that only hosts the frame does not have to repeat those declarations. If the form sets a reference of its own, declare that module in the form too.

## Build and load

Generate each header once with the [form bindings generator](form-bindings-usage.md).

```cmake
dcl_generate_form_header(my_app FORM Shared.dclForm OUTPUT "generated/$<CONFIG>/Shared.hpp")
dcl_generate_form_header(my_app FORM Main.dclForm OUTPUT "generated/$<CONFIG>/Main.hpp")
target_include_directories(my_app PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>")
```

The generator requires every listed module file, even if the form uses none of its components. It checks module names, component paths and classes. CMake tracks changes to them. Supply the same component packages to the generator for forms that use packaged modules. The module's pictures are compiled once with the module. Each form keeps just its own references. `GetSource()` includes the form and its linked frames. Use the module's own `GetSource()` for the module document.

At run time, load only the modules that properties on the form or its embedded frames refer to. Load their dependencies first, then load the forms in the same UI context. An unused module can stay on the list without being loaded. Keep the results alive for as long as the components are needed. This example assumes that the two headers above are included.

```cpp
Dcl::TUiContext ui;
auto shared = DclForm_Shared::Load(ui);
auto icons = Dcl::GetFormComponent<Dcl::TImageList>(shared.GetModuleRoot(), "Icons");
auto main = DclForm_Main::Load(ui);
```

For JSON, use `Dcl::LoadForm(ui, source)` in the same order. The paths in `modules` are for authoring and building. Loading a form finds the module by name in the context. It never opens a module file or creates a second instance. Destroying the module clears the references. Loading a new module later does not reconnect them.

Only one loaded module of a given name is allowed per context. A module can use other modules. Cycles are invalid. Catch `Dcl::TFormLoadError` and read `what()` for missing modules, missing components and incompatible component classes. Capture preserves the declarations and writes module-qualified references. Assigning a component from an undeclared module causes capture to fail.

## Fields and handlers

A module can use its own class just like a form. For example, add a `TTimer` named `Clock` to `Shared` and set its `OnTimer` event to `Pulse`. Regenerate the header, then use an adapter when loading the module.

```cpp
class TShared : public Dcl::TDataModule
{
public:
    using TDataModule::TDataModule;
    DclForm_Shared::Fields FormFields;

    void Handle_Pulse(Dcl::TComponent& sender)
    {
        // Use FormFields.Field_Icons and FormFields.Field_Open here.
    }
};

const auto adapter = DclForm_Shared::MakeAdapter<TShared>();
Dcl::TCompiledFormLoadOptions options;
options.RuntimeAdapter = &adapter;
auto shared = DclForm_Shared::Load(ui, options);
```

For JSON, set `RuntimeAdapter` on `TFormLoadOptions` and set `Components` to the component set for the module. Hand-written implementations of `TFormRuntimeAdapter` use `TComponent` as the root type for creation, handler registration and field binding.
