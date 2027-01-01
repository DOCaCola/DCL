# Toolbars, status bars and command buttons

`TToolBar` shows a row of commands, usually at the top of a form. `TStatusBar` shows short state texts at the bottom. This guide also covers bars with movable toolbars, and how a `TButton` takes its texts from an action or becomes a command link or split button.

Include `dcl/windows_bars.hpp` and link `Dcl::Windows`. Commands and menus are described in [Actions and menus](windows-commands-usage.md), pictures in [Image sources](image-sources.md).

## A toolbar with a drop-down button

```cpp
auto& Actions = Form.Create<Dcl::TActionList>();
auto& Save = Actions.Add();
Save.Caption = L"&Save";
Save.Hint = L"Save the document";
Save.SetShortcut(Dcl::TShortcut{ 'S', true });
Save.GetOnExecute().BindRuntime(Form,
	[&](Dcl::TComponent&)
	{
		SaveDocument();
	});
Form.SetActionList(Dcl::TComponentRef<Dcl::TActionList>(Actions));

auto& Popup = Form.Create<Dcl::TContextMenu>();
Popup.AddItem(Dcl::TMenuItemKind::Command).SetAction(Dcl::TComponentRef<Dcl::TAction>(Save));

auto& Toolbar = Form.Create<Dcl::TToolBar>();
Toolbar.Parent = &Form;
Toolbar.ShowCaptions = true;
auto& Button = Toolbar.AddItem(Dcl::TToolBarButtonStyle::DropDown);
Button.SetAction(Dcl::TComponentRef<Dcl::TAction>(Save));
Button.SetDropDownMenu(Dcl::TComponentRef<Dcl::TContextMenu>(Popup));
```

The toolbar owns its `TToolBarButton` components and shows them in the order in which it owns them. `AddItem` takes the style:

| Style | Behavior |
| --- | --- |
| `Push` | A plain button. |
| `Check` | Shows `Checked` as a pressed button. |
| `CheckGroup` | Like `Check`. Neighboring `CheckGroup` buttons form one group, and at most one of them can be checked. Any other style ends the group. |
| `DropDown` | A button with an arrow that opens `DropDownMenu`. A click on the button itself runs the normal command. |
| `Separator` | A gap between buttons. It has no caption, action, menu or `OnClick` handler. |

`DropDownMenu` is valid only for `DropDown` buttons.

### Captions, pictures and hints

A button linked to an action takes its caption, hint, picture, enabled and checked state from the action. Without an action it uses its own values and raises its own `OnClick`, with the button as the sender.

A linked button keeps its own values in the background. Read them with `GetLocalCaption`, `GetLocalHint`, `GetLocalEnabled` and `GetLocalChecked`, and set all of them at once with `SetLocalPresentation`. They show again when you clear the link. If the action is destroyed, the button stays disabled. It does not fall back to its own `OnClick`.

`ShowCaptions` defaults to false, so a toolbar shows pictures only. A shown caption is drawn without its mnemonic marker. With captions on, Alt plus the mnemonic character clicks the first enabled button that has it. Case does not matter, and `&&` shows an ampersand. For a `DropDown` button, the mnemonic runs the command and leaves the menu closed.

`Images` refers to a `TImageList`. `ImageIndex` is -1 for no picture. With an image list assigned, every other index must exist in it.

The tooltip shows the hint followed by the shortcut of the linked action. See [Hints and menu help](#hints-and-menu-help) for hints with a short and a long part.

### Checked buttons

A click does not change `Checked` by itself. Set the new value in the handler, or set `AutoCheck` on the linked action:

```cpp
WordWrap.AutoCheck = true;
WordWrapButton.SetAction(Dcl::TComponentRef<Dcl::TAction>(WordWrap));
```

Checking a second button in a `CheckGroup` run throws an exception. Clear the first one before you check the other, or give the actions the same `GroupIndex`, which does this for you.

### Placement and size

A new toolbar has the bounds 0, 0, 200, 34 and is aligned to the top.

- `Top`, `Bottom` and `None` show one row. The bar is as high as its `Height` or as its buttons need, whichever is larger.
- `Left` and `Right` show one button per row at the configured width. Separators run across the bar.
- `Client` fills the remaining area and wraps the buttons into as many rows as the width needs.

The size that the buttons need never changes the stored bounds. `GetGeometry()` returns what you configured, and `GetNativeBounds()` returns the actual rectangle in pixels when the window exists. `AutoSize()` measures the buttons again.

`GetItemRect(Index)` returns the rectangle of a button in client pixels, or an empty optional while the toolbar has no window.

`DrawingStyle` selects between the system look (`Normal`) and the command bar colors of the dock color scheme (`Flat`).

### Keyboard and hot button

Tab skips a toolbar by default. Set `TabStop` to true to let users tab into the bar and move between the buttons with the arrow keys. The form file stores this choice.

`GetHotItem()` returns the index of the button under the pointer or keyboard highlight. `OnHotItemChange` reports a change, with the toolbar as the sender, and `GetHotItem()` already returns the new index in the handler.

### Commands and the form

A linked button runs its action through the action list, exactly like a menu item or a shortcut. The action can belong to the form's action list, a frame in that form, or a shared data module. Detaching the form's list disables buttons linked to that list if it belongs to the form. Attaching it again enables them.

`GetNativeCommandId()` returns the current Windows command ID of a button, or zero without a window. IDs can be reused, so identify a command by its component.

If building the native buttons fails, the toolbar's window is destroyed and the error is reported. Your settings stay as they are. `Rebuild()` creates the native buttons again.

## Status bars

```cpp
auto& Status = Form.Create<Dcl::TStatusBar>();
Status.Parent = &Form;
const std::array Panels{ Dcl::TStatusBarPanel{ L"Document", 240 }, Dcl::TStatusBarPanel{ L"Selection", 220 }, Dcl::TStatusBarPanel{ L"Ready", -1 } };
Status.SetPanels(Panels);
Status.SetPanelText(2, L"Saved");
```

A status bar has 1 to 255 panels. A `TStatusBarPanel` has these fields:

- `Text` is a single line.
- `Width` is in logical units. The last panel can use -1 to take the remaining width.
- `Kind` adds an icon: `Normal` has none, and `Information`, `Warning` and `Error` show the matching system icon.
- `Bevel` is `Lowered` (default), `None` or `Raised`.
- `Control` names a control to show in the panel.

`SetPanels` copies the panels. Use `SetPanel`, `SetPanelText`, `SetPanelKind` or `SetPanelWidth` to change one of them. `GetPanel` returns a copy, so changing the result has no effect on the bar. Changing panels raises no event.

`GetPanelRect(Index)` returns the panel's rectangle in client pixels, or an empty optional while the bar has no window. When the bar is narrower than its panels, they are cut off at its right edge and keep their configured widths.

`OnPanelDoubleClick` reports a double-click, and `GetClickedPanel()` tells which panel it was.

`SizeGrip` defaults to true. The grip shows when the bar is at the bottom right of a sizable form.

### Controls in a panel

Make the control a child of the status bar and name it in the panel:

```cpp
auto& Progress = Form.Create<Dcl::TProgressBar>();
Progress.Parent = &Status;
auto Panel = Status.GetPanel(1);
Panel.Control = Dcl::TComponentRef<Dcl::TWinControl>(Progress);
Status.SetPanel(1, Panel);
```

The bar fits the control into the panel and leaves room for the size grip. `AutoSize()` makes the bar high enough for the tallest hosted control. Hosted controls take part in the form's tab order when their `TabStop` is set. In the designer, drop the control on the bar and choose its panel in the Panels editor.

### Simple mode

Set `SimplePanel` to show `SimpleText` across the whole bar with `SimpleBevel`. Hosted controls are hidden meanwhile. Clearing `SimplePanel` shows the panels again.

## Cool bars and control bars

A `TCoolBar` (`dcl/windows_band_controls.hpp`) holds several toolbars or other controls in bands. The user can move the bands and change their width with the grips.

```cpp
auto& Bar = Form.Create<Dcl::TCoolBar>();
Bar.Parent = &Form;
Bar.ShowChevron = true;

auto& Tools = Form.Create<Dcl::TToolBar>();
Tools.Parent = &Bar;
auto& Band = Bar.AddBand();
Band.Control = Dcl::TComponentRef<Dcl::TWinControl>(Tools);
Band.Text = L"Format";
Band.Width = 240;
Band.MinWidth = 60;
```

The control of a band must be a child of the cool bar. A new band is 40 wide and at least 25 high, and starts a new row. Set `Break` to false to put it beside the previous one. `FixedSize` removes the grip of a band, and `FixedOrder` on the bar keeps the bands in their order. `Vertical` turns the bar. `OnChange` reports changes by the user and calls of `MoveBand`.

With `ShowChevron` (default false), a toolbar that is narrower than its buttons gets an arrow. Its menu contains the buttons that do not fit completely, with their pictures, checks and drop-down menus, and runs the same commands. The user opens it with a click, or with F4 or Alt+Down while the toolbar has the focus. Set `MinWidth` low enough that the toolbar can shrink, and `TabStop` on the toolbar to make it reachable with Tab.

`TControlBar` in the same header lets the user drag its child controls freely in rows of the height `RowSize` (26). `RowSnap` keeps them on the rows. With `AutoDrag` the user can pull a control out of the bar, and with `AutoDock` dock it there again. All three are on by default. `OnBandMove` can change the new position, `OnBandInfo` the space a control gets, and `OnBandPaint` the drawing of the grip.

## Hints and menu help

A hint can have two parts, `short|long`. The tooltip shows the short part, and `Application.Hint` holds the long part. Without a separator both use the same text. Pointing at a control or toolbar button sets `Application.Hint`. While a menu is open, the highlighted item sets it, with the hint of the item or of its action. Leaving the menu clears it.

To show menu help in the status bar:

1. Set `SimplePanel` to true in the form's `OnMenuStart`.
2. Copy `Application.Hint` to `SimpleText` in the application's `OnHint`.
3. Set `SimplePanel` to false in the form's `OnMenuComplete`.

## Buttons linked to an action

`TButton::SetAction` takes the caption, hint, enabled state and picture from the action. The picture comes from the action list's `Images`. A button without an action shows text only.

While a button is linked, setting its caption, hint or enabled state directly is refused with an exception, and its own `OnClick` does not run. `GetLocalCaption`, `GetLocalEnabled` and `GetLocalHint` return the button's own values, and the matching `SetLocal` methods change them. They show again when you clear the link.

A button never stays pressed, even if the action is checked. Default and cancel buttons run their action in the same way as a click.

## Command links and the elevation shield

Set `TButton.Style` to `TButtonStyle::CommandLink` to show the caption as a large command with `CommandLinkHint` below it. Make the button high enough for the note. Screen readers use the caption as the name and the note as the description. Default, cancel and modal behavior are the same as for a push button, and another style keeps the note for later.

`ElevationRequired` shows the Windows shield instead of the action's picture. It is only a visual cue. The click handler has to start the elevated operation itself.

## Split buttons

With `TButtonStyle::SplitButton` a button has a separate arrow. The main part runs the usual command. The arrow raises `OnDropDownClick` and then opens `DropDownMenu` below the button.

## In the designer

Select a toolbar or one of its buttons and choose **Edit > Toolbar Editor**. The editor adds, moves and deletes buttons, assigns drop-down menus and shows a preview. It works on the open document, so its changes appear in the inspector at once and can be undone there. Status bar panels have their own editor, which opens from `Panels` in the inspector.

The form stores a control's own values, also while it is linked to an action. The inspector shows the values in effect beside them.
