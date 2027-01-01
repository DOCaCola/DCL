# Actions and menus

An action describes a command once: its caption, hint, shortcut, picture, whether it is available and what it does. Menu items, toolbar buttons and ordinary buttons link to the action and always show its current state.

Include `dcl/windows_actions.hpp` or `dcl/windows_menus.hpp` and link `Dcl::Windows`. Toolbars and status bars are described in [Toolbars, status bars and command buttons](windows-bars-usage.md).

## Actions and a main menu

```cpp
auto& Actions = Form.Create<Dcl::TActionList>();
auto& Save = Actions.Add();
Save.Caption = L"&Save";
Save.SetShortcut(Dcl::TShortcut{ 'S', true });
Save.GetOnUpdate().BindRuntime(Form,
	[&](Dcl::TComponent&)
	{
		Save.Enabled = DocumentCanSave();
	});
Save.GetOnExecute().BindRuntime(Form,
	[&](Dcl::TComponent&)
	{
		SaveDocument();
	});

auto& Menu = Form.Create<Dcl::TMainMenu>();
auto& File = Menu.AddItem(Dcl::TMenuItemKind::Submenu);
File.Caption = L"&File";
File.AddItem(Dcl::TMenuItemKind::Command).SetAction(Dcl::TComponentRef<Dcl::TAction>(Save));

Form.SetActionList(Dcl::TComponentRef<Dcl::TActionList>(Actions));
Form.SetMainMenu(Dcl::TComponentRef<Dcl::TMainMenu>(Menu));
```

Set the form's action list before its menu. A main menu attaches to one form at a time. An action list owned by a [data module](data-modules-usage.md) can serve several forms. These references do not transfer ownership.

## Actions

`OnUpdate` runs when the application is idle and just before the action executes. Use it to set `Enabled`, `Checked` or `Caption`. `OnExecute` does the work. Both have the action as the sender. During a linked execution, `ActionComponent` gives the invoking control or item. A shortcut through the main menu gives the menu item. Direct calls to `Execute()` and shortcuts from the action list have an empty source. The reference clears when the invoker is destroyed and the previous value is restored when execution ends.

A shared list updates once in each idle pass. All forms use the same action state. For a module list, `GetForm()` and `GetAcceleratorHandle()` always return empty because each form owns its own shortcut table. `RebuildAccelerators()` rebuilds all attached forms' tables.

A command runs in this order, whether it comes from a menu, a button, a shortcut or `Execute()`:

1. A derived action list can refuse the command in `BeforeExecute`, which gets the action's ID. This call also comes for disabled commands.
2. `OnUpdate` runs. If the action is disabled after it, the command stops here.
3. `AutoCheck` changes `Checked`.
4. `TApplicationEvents.OnActionExecute` runs. Setting its `Handled` argument completes the command.
5. `OnExecute` runs.

`Execute()` returns true if a handler ran. An action without a handler for `OnExecute` or `OnActionExecute` does not execute, and neither does an action that is already executing or updating. An action outside a list cannot execute.

`Add()` gives each action a numeric ID that is unique in its list. `Find(Id)` returns the action and `Execute(Id)` runs it. IDs are not stored in the form and can be reused after an action is removed, so keep a reference to the action if the list changes.

### Shortcuts

`TShortcut` takes a virtual key code followed by the Control, Shift and Alt flags. The usable keys are A to Z, 0 to 9, F1 to F24, the digits and operators of the numeric keypad, Backspace, Tab, Enter, Esc, Space, Page Up, Page Down, End, Home, the arrow keys, Insert and Delete.

These are refused with an exception: any other key, Enter, Esc, Tab and F10 without a modifier, Alt+F4, and a shortcut that another action in the list already has.

Menus show the shortcut after the caption, for example `Ctrl+Shift+F5`. The names do not depend on the keyboard layout. The form file and the inspector use the same text with the modifiers in the order Ctrl, Shift, Alt.

A form checks its main menu first and then its assigned action list. If both match, the menu item runs once. While a text field has the focus, its editing keys go to the field first. A menu mnemonic wins over a shortcut with the same Alt key.

If a form switches to other data while keys are still waiting, a shortcut typed before could act on the new data. Call the protected function `InvalidateCommandContext()` in the form class to discard such shortcuts.

### Checked and exclusive actions

Set `AutoCheck` to toggle `Checked` each time the action executes. The default is false. The change happens before `OnExecute`, so leave the toggle out of your handler.

Give actions in one list the same nonzero `GroupIndex` to make them exclusive. Checking one clears the others. With `AutoCheck`, executing the checked action again leaves it checked. If you move a checked action into a group that already has a checked one, the group keeps its previous choice. A form file with two checked actions in one group does not load.

### Pictures

Assign an image list to the action list's `Images` and set `ImageIndex` on each action. -1 means no picture. Every other index must exist in the image list. If you later remove the image list, the indices stay stored.

### Actions in frames

A frame can own an action list. Buttons, check boxes, radio buttons, speed buttons, toolbar buttons and button groups in the form can use its actions, and so can the frame's own context menus. Two instances of the same frame each use their own actions. The frame's action list does not add its own shortcuts to the form.

## Menu items

A menu consists of `TMenuItem` components. `AddItem(Kind)` appends one, `InsertItem(Index, Kind)` inserts one, and `MoveItem(Item, Index)` moves one, also from another submenu. A moved item keeps its identity, action and events. A move that would put an item into itself, or a wrong position, throws an exception and changes nothing.

| Kind | Use |
| --- | --- |
| `Command` | Runs its action or its `OnClick`. It has no child items. |
| `Submenu` | Opens its child items. It has no action and no `OnClick`. |
| `Separator` | A line. It has no caption, action, `OnClick` or child items. |

Before you change `Kind`, remove what the new kind does not allow. `SetLocalPresentation(Kind, Caption, Enabled, Checked)` sets these values together:

```cpp
Item.SetAction({});
Item.GetOnClick().Clear();
Item.SetLocalPresentation(Dcl::TMenuItemKind::Separator, L"", true, false);
```

Other properties:

- `Visible` hides an item together with its child items. It belongs to the item and does not come from the action.
- `Default` shows the item in bold and clears the previous default item at the same level.
- `RadioItem` shows a bullet when the item is checked. Checking an item without an action clears the other radio items of its level that have the same `GroupIndex`, including group 0. For linked items, use the `GroupIndex` of the actions.
- `Hint` is the help text for the status bar. See [Hints and menu help](windows-bars-usage.md#hints-and-menu-help).
- `ImageIndex` selects a picture from the menu's `Images`. An item with an action shows the action's picture from the action list.

The `GroupIndex` of top-level items also controls how the menus of an MDI frame and its documents merge. See [Windows, panels and layout](windows-layout-usage.md).

### Items linked to an action

While an item is linked, `Caption`, `Enabled` and `Checked` return the action's values, and setting them is refused with an exception. The item's own `OnClick` does not run.

The item keeps its own values. Change them with the `SetLocal` methods at any time. They show when you clear the link:

```cpp
Item.SetLocalCaption(L"Local command");
Item.SetLocalEnabled(false);
Item.SetAction(Dcl::TComponentRef<Dcl::TAction>(Save)); // Shows the values of Save.
Item.SetAction({});                                     // Shows "Local command", disabled.
```

If the action is destroyed or leaves its list, the item stays in the menu with its last caption and is disabled. Assign an action again to use it.

The items of a form's main menu use the form's action list. Clear their links or detach the menu before you replace that list.

## Context menus

Create a `TContextMenu` and assign it to a control's `ContextMenu`. Several controls can share one menu. A control without a menu uses the one of its parent. Toolbar and split buttons use `DropDownMenu`.

```cpp
auto& ListMenu = Form.Create<Dcl::TContextMenu>();
auto& Rename = ListMenu.AddItem(Dcl::TMenuItemKind::Command);
Rename.Caption = L"&Rename";
ListMenu.GetOnOpening().BindRuntime(Form,
	[&](Dcl::TComponent&)
	{
		Rename.Enabled = Files.GetSelectedIndex().has_value();
	});
Files.SetContextMenu(Dcl::TComponentRef<Dcl::TContextMenu>(ListMenu));
```

`OnOpening` and `OnClose` have the menu as the sender.

1. `OnOpening` runs before the actions update. `PopupComponent` is the control the user invoked the menu on, also when a parent supplied the menu. For a drop-down it is the button, and for a tray icon the tray icon. `PopupPoint` is the position in screen pixels, also for a menu opened with the keyboard. Call `CancelOpening()` to keep the menu closed.
2. `OnClose` gets the reason: `Selection`, `Cancelled`, or `OwnerDestroyed` when the window or the invoking component went away.
3. The chosen command runs after `OnClose`. `PopupComponent` and `PopupPoint` are still set in its handler.

At other times `PopupComponent` is empty and `PopupPoint` is `{ -1, -1 }`.

`Popup(Form, ScreenPoint)` opens the menu from code and returns when it has closed. It returns false if `OnOpening` cancelled it.

`TMainMenu.OnOpening` runs once each time the user starts using the menu bar.

## Action bars

Action bars are menus and toolbars that DCL draws itself, with their own color schemes. They include menus that can hide rarely used commands. Include `dcl/windows_action_bands.hpp`.

`TActionManager` is an action list that also holds the layout of its bars. Add actions to it directly, or let its `ActionList` refer to an existing list. Assign the list that owns the actions to the form's `ActionList` to get the shortcuts.

```cpp
auto& Manager = Form.Create<Dcl::TActionManager>();
auto& Open = Manager.Add();
Open.Caption = L"&Open...";

auto& Bar = Manager.AddActionBar();
auto& File = Bar.AddItem();
File.Caption = L"&File";
File.AddItem().Action = Dcl::TComponentRef<Dcl::TAction>(Open);

auto& MenuBar = Form.Create<Dcl::TActionMainMenuBar>();
MenuBar.Parent = &Form;
MenuBar.ActionBar = Dcl::TComponentRef<Dcl::TActionBarItem>(Bar);
```

The same tree of items can be shown by a `TActionMainMenuBar`, a `TActionToolBar` or a `TPopupActionBar`, which you assign to a control's `ContextMenu`.

An item takes its caption and picture from its action until you set its own `Caption` or `ImageIndex`. Its own indices refer to the manager's `Images`. `ShowCaption` and `ShowGlyph` select what is drawn, and `Visible` hides the item.

`ColorMap` sets the colors of all bars and menus of the manager. `TStandardColorMap`, `TXPColorMap`, `TTwilightColorMap` and `TFlatLightColorMap` are ready-made schemes.

Alt or F10 selects the main menu. The arrow keys move between headings and items, Enter runs an item and Esc closes the current menu. A form can have one main menu: either its `MainMenu` or one visible `TActionMainMenuBar`.

`TActionMainMenuBar.UseSystemFont` defaults to true. The bar and its menus then use the Windows menu font and follow changes to it. Assigning `Font` sets `UseSystemFont` to false. To use the form's font, set only `UseSystemFont` to false. A `TPopupActionBar` opened on its own uses the system menu font.

The menus of action bars can hide commands the user rarely needs. An arrow at the end of such a menu shows all of them. `PrioritySchedule` on the manager controls this with lines of the form `uses=sessions`, starting at 0. The line `0=3`, the first one by default, hides a command that was never used after three sessions of the program, and the last line also applies to all higher counts. An empty list shows everything. `UsageCount` -1 keeps a single item visible.

The user can rearrange the bars in the window of a `TCustomizeDlg`, which you open with `Show`. `FileName` on the manager names a JSON file that keeps these changes, the usage counts and the number of sessions. Without it, every start of the program begins from zero and no command is hidden.

In the designer, open the Action Manager from the component tree or the tray of nonvisual components. **Add Action** adds a command. **Add Item** adds a bar when the manager is selected, and a child item when a bar or an item is selected. Set the item's `Action` in the inspector.

## What the form stores

A form stores the actions and menu items in their order, the item's own values, and the links to actions, image lists and menus. Command IDs are assigned at runtime and are not stored.

In the designer, menus and actions do nothing: no events run and no shortcuts are active. The form shows a preview of the main menu that you can open with the mouse or the arrow keys.

## Errors while updating menus and buttons

DCL updates menus, toolbars and layout after your code has returned, for example when the application is idle. If such an update fails, there is no caller to receive the exception. Bind `OnDeferredFailure` to handle it:

```cpp
App.GetOnDeferredFailure().BindRuntime(Form,
	[&](std::exception_ptr Error, Dcl::TDeferredFailureSource Source)
	{
		LogFailure(Error, Source);
	});
```

`TDeferredFailureSource` tells which part failed, for example `Menus`, `ToolBars` or `Layout`. Keep the handler simple and do not open a window in it. `GetLastDeferredFailure()` returns the latest failure. Without a handler, the error follows the normal route for [unhandled exceptions](native-controls-usage.md#unhandled-exceptions).

The failed menu, toolbar or button is updated again after the next change. `TActionList::RebuildAccelerators()` and the `Rebuild()` methods of menus and bars repeat the update at once and throw if it fails again.
