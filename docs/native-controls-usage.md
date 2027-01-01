# Native controls

This guide shows how a program starts, how DCL controls relate to their windows, and what happens to errors in handlers. It then covers the components that have no guide of their own, from number fields and rich text to the ribbon, the tray icon and embedded browsers. [All components](designer-component-coverage.md) tells you where each of the others is described.

## A first window

```cpp
Dcl::TUiContext Context;
Dcl::TApplication Application(Context);
auto Form = Dcl::MakeComponent<Dcl::TForm>(Dcl::TConstructionContext(Context));
Form->Caption = L"DCL example";
auto& Button = Form->Create<Dcl::TButton>();
Button.Caption = L"Close";
Button.SetGeometry(Dcl::TChildGeometry{ { 24, 24 }, 160, 36 });
Button.Parent = Form.get();
Button.GetOnClick().BindRuntime(*Form,
	[&](Dcl::TComponent&)
	{
		Form->Close();
	});
Form->Show();
int Result = Application.Run(*Form);
```

Include `dcl/windows.hpp` and link the CMake target `Dcl::Windows`. The target sets C++20, Unicode and `NOMINMAX`, links the Windows libraries, and adds the application manifest for the current Windows control styles and for sharp display on every monitor. You do not need an initialization call.

The context must live longer than the application object and all components. `Run` returns when the main form is closed, and the form object still exists then. `Run` throws `std::logic_error` if the message loop is already running, inside a modal dialog, and while Windows waits for the answer to a sent message.

Always use `Run` or `ShowModal` for the message loop. Running DCL windows in the message loop of another framework is not supported.

## Properties of every control

`Caption`, `Font`, `Visible`, `Enabled` and `Parent` work the same on all controls. `Caption` is UTF-16 text. A null character or a broken surrogate pair throws `std::invalid_argument`.

`SetGeometry` takes the position in the parent and the size, both in logical units at 96 DPI. Sizes cannot be negative. Some controls choose one dimension themselves, such as the height of a closed combo box, and take no value for it. A form has a client size in logical units and a position on the desktop in pixels. [Geometry and DPI](geometry-dpi.md) explains the units, [Layout](windows-layout-usage.md) covers alignment and anchors, and [fonts and colors](font-color-values.md) covers inherited fonts.

`ControlId` gives a child window a fixed ID for code that works with dialog IDs. It is 0 (none) by default and accepts 1 to 0x0FFF. Siblings cannot share an ID, and a form cannot have one. The ID is set in code only and is not stored in the form.

## Parent and order

The parent is the container that shows a control. The [owner](component-core-usage.md) deletes it. Often both are the form, but they are independent, and changing the parent does not change the owner. If a parent is deleted, children that belong to another owner stay alive without a parent. They appear again once you give them a new one.

A control moved to a visible parent appears at once. Only containers such as forms, panels and group boxes accept children.

`GetControl(i)` lists the children from back to front. Where controls overlap, the front one covers the others. A new child goes to the front. `ReorderControls` sets a new order and needs every direct child exactly once, otherwise it throws `std::invalid_argument`. This order does not affect the Tab key.

```cpp
const std::array Order{ Dcl::TComponentRef<Dcl::TControl>(Background), Dcl::TComponentRef<Dcl::TControl>(Button) };
Panel.ReorderControls(Order);
```

## The window of a control

A new control has no window yet. `Show` and `Run` create the windows of the form and its visible children. The pages of a notebook or page control follow when they are first shown.

- `GetHandle()` returns the window, or null if there is none. It never creates one.
- `Realize()` creates the window without showing the form, for example to measure something. It creates the parents first, and a child without a parent throws `std::logic_error`.
- `Show(SW_SHOWNOACTIVATE)` shows a form without taking the focus. `Show` accepts the usual `SW_` values, and `Visible` then reflects the result.
- `RecreateHandle()` and `ReleaseHandle()` replace or remove the window. Properties, children and event handlers stay.

Some property changes also create the window again, so do not store the handle. Change text, state and size through DCL. A change made directly on the window handle does not reach the properties. When the user moves or resizes a form, DCL updates its geometry.

You can delete a control in its own event handler. References to it become empty at once, and the memory is released when the handler has returned.

## Unhandled exceptions

If your code calls a DCL function that fails, the exception comes back to your code. If a handler, timer, action or queued function lets an exception out while `Run` or `ShowModal` is active, the message loop deals with it. A connected [`OnException` handler](application-events-usage.md) gets the error. Without one, DCL shows a message with two choices. For `std::system_error`, name the operation when you throw it so the message identifies what failed alongside the error code and its description when available.

- **Continue** (default, also Esc) returns to the program. Open modal dialogs stay open. The failed operation is not undone or repeated, and an enabled timer fires again.
- **Close program** ends all message loops without asking `OnCloseQuery`. `Run` returns 1, and `GetLastException()` returns the error.

Call `Application.Terminate()` in a handler to end the program normally.

An exception in `OnCloseQuery` or `OnClose` cancels closing. A modal dialog stays open and can be closed again. If painting a control fails, the error is reported once, and the control shows an error mark until its window is created again.

For unattended runs set `Application.StopOnException` or the property of the same name on a [`TApplicationProperties`](application-events-usage.md) component in the main form. The default is false. When it is true, the first unhandled error ends the program with result 1 and shows no message.

Some errors always end the program: an error during startup, an error in the `OnException` handler or in the message itself, and an error that leaves a window unusable. No message appears while Windows is shutting down.

After `Run`, check for an error that ended the program. Errors the user continued from do not appear here and do not change the result.

```cpp
const int Result = Application.Run(*Form);
if (const auto Error = Application.GetLastException())
	std::rethrow_exception(Error);
return Result;
```

## Edit fields

Include `dcl/windows_edits.hpp`. `TTextEdit` is described in [text and lists](shell-widgets-usage.md). The fields below add a format, a label or buttons.

They share these properties, and `OnChange` reports every change of the text:

- `TextHint` shows a hint while the field is empty and does not have the focus.
- `MaxLength` limits typing and pasting, 32767 UTF-16 units by default. 0 allows as much as Windows does.
- `CharCase` turns typed text into upper or lower case.
- `ReadOnly` prevents changes by the user. Code can still set the text.

Changing these properties does not change text that is already there. With a mask, the length and the case come from the mask.

**`TMaskEdit`** guides typing with `EditMask`. For example, `L">LL-000;0;_"` shows `AB-123` and stores `AB123`.

| In the mask | Meaning |
| --- | --- |
| `0`, `9`, `#` | Digit. `0` is required, `#` also accepts a sign. |
| `L`, `l` | Letter, `L` is required. |
| `A`, `a` | Letter or digit, `A` is required. |
| `C`, `c` | Any printable character, `C` is required. |
| `>`, `<`, `<>` | Upper case, lower case and unchanged from here on. |
| `\` | The next character is meant literally. |
| `/`, `:` | The user's date and time separators. |

After a semicolon, `1` or `0` says whether the fixed characters are part of `Text`, and after the next one comes the character for empty positions. `MaskCompleted` tells you whether all required positions are filled. The user can leave an incomplete field.

**`TLabeledEdit`** is a masked field with its own label. Set `LabelCaption`, `LabelPosition` (above by default) and `LabelSpacing` (3).

**`TButtonedEdit`** has room for a button on each side. Both are hidden until you set `LeftButtonVisible` or `RightButtonVisible`. A button shows its caption, or a picture from `Images` if you set its image index. A click raises `OnLeftButtonClick` or `OnRightButtonClick`. A button with a `LeftButtonDropDownMenu` or `RightButtonDropDownMenu` opens the menu instead.

**`TPathEdit`** holds the path of a file or folder in `Text`. The user types it, or chooses it in the Windows picker with the … button or F4.

```cpp
BackupFolder.PathKind = Dcl::TPathKind::Folder;
BackupFolder.DialogTitle = L"Choose a backup folder";
BackupFolder.AutoCompleteMode = Dcl::TAutoCompleteMode::SuggestAppend;
```

- `PathKind` is `File` (default) or `Folder`. `File` suggests files and folders and opens a file picker. `Folder` suggests only folders and opens a folder picker.
- `AutoCompleteMode` is `Suggest` (default, a list below the field), `Append` (completes the text while typing), `SuggestAppend` (both) or `None`.
- `DialogTitle` is the title of the picker. While it is empty, Windows uses its own title.
- `Browse()` opens the picker from code and returns true if the user accepts. The control's window must exist.
- `ReadOnly` also turns off the button, F4, `Browse()` and the suggestions.

A path chosen in the picker raises `OnChange` if it differs from the text. Cancel keeps the text. The user can type a path that does not exist, so check it before you use it. While the list of suggestions is open, Esc closes only the list. Enter accepts the suggestion and also presses the form's `DefaultButton`. In the form file the path is stored as `Caption`.

**`THotKey`** lets the user press a key combination. `HotKey` is an optional `TShortcut`, Alt+A at first. `InvalidKeys` lists the combinations to refuse, by default keys without a modifier and Shift alone. `Modifiers` (Alt) is added to those instead.

**`TIPAddress`** edits an IPv4 address. `Address` is empty while one of the four fields is blank, and `FilledFieldCount` tells you how far the user has got. `SetFieldRange(index, { minimum, maximum })` limits the field with the index 0 to 3. An address outside the ranges is refused. `OnChange` also reports changes from code.

## Numbers and choices with arrows

`TNumericUpDown` stores exact decimal numbers.

```cpp
Price.DecimalPlaces = 2;
Price.SetRange(Dcl::TDecimal::Parse(L"0"), Dcl::TDecimal::Parse(L"999.99"), Dcl::TDecimal::Parse(L"19.90"));
Price.Increment = Dcl::TDecimal::Parse(L"0.05");
```

A new control goes from 0 to 100 in steps of 1. `DecimalPlaces` can be 0 to 9. You can lower it only if the value, limits and step still fit exactly. A value outside the range throws `std::out_of_range`. `OnValueChanged` runs when the value has changed, which for typed text is when the user leaves the field or presses Enter. With `ReadOnly` the arrows still work.

`TDecimal::Parse` always reads a period. The user sees and types the separator of their Windows settings, and `ThousandsSeparator` groups the digits.

`TDomainUpDown` steps through the texts in `Items`. `ItemIndex` counts from 0, and -1 means no choice. Typing the first letters selects an entry, and `Wrap` continues at the other end.

`TNumberBox` (`dcl/windows_modern.hpp`) edits a `double`. `Mode` selects whole numbers (default), `Float` or `Currency`, and `DisplayFormat` formats the value while the user is not editing. `AcceptExpressions` allows input such as `12*3`. `MinValue` and `MaxValue` apply when they differ, and a value outside them is moved to the nearest limit. The Up and Down keys add `SmallStep` (1). `UseMouseWheel` and `SpinButtonPlacement` add the wheel and buttons. `OnChangeValue` also reports changes from code.

## Search box, switch and links

`TSearchBox` (`dcl/windows_modern.hpp`) raises `OnInvokeSearch` when the user presses Enter or clicks the magnifier. To search while typing, use `OnChange`. With `ClearButton` the magnifier becomes a clear button as soon as there is text. With `SearchIndicator` set to `Audio` the button shows a microphone and Enter does not search. Your handler provides the speech input.

`TToggleSwitch` has the `State` `Off` or `On`. `StateCaptions` holds the two texts, the one for off first. `OnClick` runs after every change, also from code.

`TActivityIndicator` shows that something is going on. Set `Animate` to true to start it.

`TLinkLabel` (`dcl/windows_text_controls.hpp`) shows text with links. It does not open anything itself.

```cpp
Links.Caption = L"Read the <a id=\"guide\">guide</a> or visit the <a href=\"https://example.com\">website</a>.";
Links.GetOnLinkClick().BindRuntime(Form,
	[&](Dcl::TComponent&, const std::wstring& Target, Dcl::TSysLinkType Type)
	{
		if (Type == Dcl::TSysLinkType::ID)
			OpenTopic(Target);
		else
			OpenWebsite(Target);
	});
```

## Rich text

`TRichEdit` (`dcl/windows_text_controls.hpp`) edits text with fonts, colors and paragraph formats.

```cpp
Notes.LoadFromFile(L"notes.rtf");
Notes.SetSelection({ 0, 5 });
CHARFORMAT2W Bold{ sizeof(Bold) };
Bold.dwMask = CFM_BOLD;
Bold.dwEffects = CFE_BOLD;
Notes.SelAttributes = Bold;
Notes.SaveToFile(L"notes.rtf");
```

`SelAttributes` and `Paragraph` format the selection, and `DefAttributes` is the format of new text. `LoadFromFile`, `SaveToFile` and the matching stream functions use RTF, or UTF-8 text when `PlainText` is true. `Lines` is the text without formatting. The form stores only these lines, so load formatted text at run time.

`WordWrap` is on and `ScrollBars` is `None` by default. `FindText(Text, Start, Length, Flags)` searches a range and takes the `FR_` flags of the [Find dialog](windows-dialogs-usage.md). `OnSelectionChange` is the place to update format buttons. `OnChange` also runs when you set `Lines`.

`DetectUrls` (default false) shows web addresses as links. `OnLinkClick` runs when the left or right mouse button is released on one and passes the text, its range and the button. The end of a range is the position after the last character. Your handler decides what to open.

`Print` prints the text:

```cpp
Notes.Print(L"Meeting notes");
```

## Printing

`Printer()` in `dcl/windows_printer.hpp` returns the printer of the current thread. Choose the printer and settings, or let the user do it with the [print dialogs](windows-dialogs-usage.md), and then draw each page on `Canvas`.

```cpp
auto& Printer = Dcl::Printer();
Printer.Title = L"Invoice";
Printer.Orientation = Dcl::TPrinterOrientation::Portrait;
Printer.BeginDoc();
DrawFirstPage(Printer.Canvas, Printer.PageWidth, Printer.PageHeight);
Printer.NewPage();
DrawSecondPage(Printer.Canvas, Printer.PageWidth, Printer.PageHeight);
Printer.EndDoc();
```

`PageWidth` and `PageHeight` are printer pixels, so scale fonts and lines with `GetDeviceCaps`. `Printers` lists the names, and `PrinterIndex` is -1 when there is no printer. `Copies` accepts 1 to 32767. The settings cannot change during a job. `Abort` cancels it. `BeginDoc(path)` writes the output to a file.

## String and draw grids

`TStringGrid` (`dcl/windows_grids.hpp`) stores a text for each cell. `TDrawGrid` stores nothing and asks `OnDrawCell` to paint every cell. They suit small tables. For many rows, typed columns, sorting or filters use the [data grid](data-grid.md).

```cpp
Table.ColCount = 3;
Table.RowCount = 10;
Table.Cells[1][0] = L"Name";
Table.Cells[2][0] = L"Price";
Table.Options = Table.Options | Dcl::TGridOption::Editing | Dcl::TGridOption::ColSizing;
```

Cells are addressed as column, then row, both from 0. The fixed cells count too. A new grid has 5 columns and 5 rows, of which the first each is fixed. At least one row and one column must be scrollable. A smaller `ColCount` or `RowCount` deletes the cells and drops an open edit. Setting `DefaultColWidth` (64) or `DefaultRowHeight` (24) also resets sizes set for single columns or rows.

`Options` switches on lines, range selection, sizing, moving, editing and row selection. Lines and range selection are on by default. `Cols` and `Rows` read or set a whole column or row. `Objects` attaches a pointer to a cell, which the form does not store.

- **Moving around:** arrow keys, Page Up and Page Down. Home and End go to the ends of the row, with Ctrl to the ends of the grid. Shift extends the selection.
- **Editing** needs the `Editing` option. F2, Enter, a double-click, a second click or typing opens the cell. Enter saves, Esc cancels, and Tab saves and moves on if the `Tabs` option is set.
- **`OnSelectCell`** can refuse a cell with `Allow = false`, also when code selects it. `OnSelectionChange` reports only what the user does.
- **`OnColumnMoved`** and **`OnRowMoved`** also run after `MoveColumn` and `MoveRow`. Fixed columns and rows cannot be moved.
- **`OnFixedCellClick`** reports clicks on headings when `FixedRowClick` (heading row) or `FixedColClick` (heading column) is set. Moving and sizing come first. A press that leaves the cell does not count.

`TValueListEditor` (`dcl/windows_grid_editors.hpp`) is a grid with a key and a value column. `Strings` holds lines of the form `key=value`. `KeyOptions` lets the user edit, add and delete keys or keeps them unique. `ItemProps` gives single values a mask, a list to pick from or a button. `OnValidate` can refuse an input or change it.

## Ribbon

`TRibbon` (`dcl/windows_ribbon.hpp`) shows commands in groups on tabs. The commands come from a `TActionManager`, see [action bars](windows-commands-usage.md#action-bars).

```cpp
auto& Ribbon = Form.Create<Dcl::TRibbon>();
Ribbon.Parent = &Form;
Ribbon.Align = Dcl::TAlign::Top;
Ribbon.ActionManager = Dcl::TComponentRef<Dcl::TActionManager>(Manager);

auto& Home = Ribbon.AddPage(L"Home");
auto& Clipboard = Home.AddGroup(L"Clipboard");
auto& Commands = Manager.AddActionBar();
Commands.AddItem().Action = Dcl::TComponentRef<Dcl::TAction>(Paste);
Clipboard.ActionBar = Dcl::TComponentRef<Dcl::TActionBarItem>(Commands);
```

- **Groups** show their commands in one to three `Rows` (3). `GroupAlign` fills them downwards (default) or across. `DialogAction` adds a small button for a dialog with more settings.
- **Application menu and quick access:** add a `TRibbonApplicationMenuBar` and a `TRibbonQuickAccessToolbar`, one of each. The first item of the menu bar is the application button, and its children are the menu.
- **Edit fields in a group:** put a `TRibbonComboBox` or `TRibbonSpinEdit` in the group and assign it to the `Control` of an item with the control style.
- **Screen tips:** a `TScreenTipsManager` holds a `TScreenTipItem` with `Header` and `Description` for each action. `TScreenTipsPopup` gives any other control such a tip through `Associate`.
- **Title bar:** with `UseCustomFrame` (default true) the application button and the quick access toolbar sit in the title bar of the form.

Alt or F10 shows the key tips. `KeyTip` sets them for pages and groups. A form shows either a ribbon or a main menu.

On a narrow form the last groups turn into single buttons that open the full group. `Collapsed` tells you whether this has happened, and `DroppedDown` opens the group from code. Ctrl+F1 or `Minimized` leaves only the tabs. A click on a tab then opens the page over the form until the user chooses a command, clicks elsewhere or presses Esc. The form does not store that a group is collapsed or a page is open.

## Tray icon and balloon hints

`TTrayIcon` (`dcl/windows_tray_icon.hpp`) puts an icon into the notification area.

```cpp
Tray.Hint = L"Backup is running";
Tray.ContextMenu = Dcl::TComponentRef<Dcl::TContextMenu>(TrayMenu);
Tray.Visible = true;
Tray.BalloonTitle = L"Backup";
Tray.BalloonHint = L"All files are saved.";
Tray.BalloonFlags = Dcl::TBalloonFlags::Info;
Tray.ShowBalloonHint();
```

The icon comes from `Icon`, or from `Icons` and `IconIndex`. Without either it is the icon of the program. `Animate` shows the pictures of `Icons` one after another, each for `AnimateInterval` (1000 ms). `OnAnimate` runs before each change and can stop the animation or hide the icon.

`OnClick` runs on a click or when the user selects the icon with the keyboard. The context menu opens with a right click and needs a form that has a window. The mouse events report screen positions. `OnBalloonClick` reports a click on the message. Everything works while the main form is hidden.

Windows shows at most 127 UTF-16 units of the hint, 63 of the title and 255 of the message. Longer texts are cut off there, but the properties keep them. `ShowBalloonHint` does nothing while the icon is hidden or `BalloonHint` is empty. Windows decides how long the message stays, and `BalloonTimeout` (10000 ms) is only a request.

`TBalloonHint` (`dcl/windows_balloon_hint.hpp`) shows a hint next to a control, for example to explain a wrong input. `ShowHint(Control, Title, Description)` shows it after `Delay` (500 ms), and `HideHint` removes it. `HideAfter` hides it by itself after that many milliseconds. The default -1 leaves it open.

## Taskbar button

`TTaskbar` (`dcl/windows_taskbar.hpp`) shows progress and a small picture on the taskbar button of its form. A form can own one. A frame cannot.

```cpp
Taskbar.ProgressMaxValue = 200;
Taskbar.ProgressState = Dcl::TTaskbarProgressState::Normal;
Taskbar.ProgressValue = 50;
```

Set `ProgressMaxValue` first. Both values start at 0, and a value beyond the maximum becomes the maximum. `ProgressState` is `None` (default, no bar), `Normal`, `Paused`, `Error`, or `Indeterminate` when you do not know how long the work takes. Changing the value does not change the state.

`OverlayIcon` takes one picture in one or more sizes, and an empty collection removes it. Describe it in `OverlayHint` for screen readers. DCL sets both again when Explorer restarts. Windows decides which forms have a button and what a group of windows shows. The designer stores the values and does not change its own button.

## Embedded documents

`TOleContainer` (`dcl/windows_ole.hpp`) shows a document of another program, for example a spreadsheet, inside a form.

```cpp
if (Document.InsertObjectDialog())
	Document.DoVerb(OLEIVERB_PRIMARY);
```

`CreateObject` takes a class ID or a program ID, `CreateObjectFromFile` embeds a copy of a file, and `CreateLinkToFile` keeps a link to it. `GetVerbs` lists what the program can do with the document, and `DoVerb` runs one of these commands. It needs the window of the container.

A double-click opens the document unless you change `AutoActivate`. With `AllowInPlace` (default true) the other program edits inside your form and can add its toolbars and menus there. Items of the form's `TMainMenu` with `GroupIndex` 0, 2 and 4 stay visible, and the other program supplies the groups 1, 3 and 5. Action main menu bars do not take part in this. `Close` saves changes and ends editing. `DestroyObject` removes the document.

`CanPaste` tells you whether the clipboard has a document or a link. `Paste` prefers a document, and `PasteSpecialDialog` lets the user choose. Both return false if there is nothing to paste or the user cancels. If pasting fails, an exception is thrown and the previous document stays.

The form stores an embedded document, or the path of a linked file. `SaveToFile` and `LoadFromFile` use OLE compound files. In the designer choose **Insert Object**.

DCL prepares the UI thread for OLE itself, see [COM on the UI thread](windows-dialogs-usage.md#com-on-the-ui-thread).

## Web pages

`TEdgeBrowser` (`dcl/windows_edge_browser.hpp`) shows web pages with the WebView2 Runtime, which must be installed on the computer. Your program needs no extra DLL.

```cpp
Browser.GetOnCreateWebViewCompleted().BindRuntime(Form,
	[&](Dcl::TComponent&, HRESULT Status)
	{
		if (SUCCEEDED(Status))
			Browser.ExecuteScript(L"document.title");
		else
			ShowMissingBrowser();
	});
Browser.Navigate(L"https://example.com");
```

The browser starts with the window of the control and needs a moment. A page you ask for before that is opened when it is ready. Other calls, such as `ExecuteScript` or `PostWebMessage`, throw until `OnCreateWebViewCompleted` has reported success.

- `OnNavigationStarting` can stop a page with `Cancel`, and `OnNavigationCompleted` reports the result.
- `OnExecuteScript` returns the result of a script as JSON. `OnWebMessageReceived` gets messages from the page.
- `OnNewWindowRequested` runs when a page wants to open a window.
- `OnHistoryChanged` is the place to update Back and Forward buttons from `CanGoBack` and `CanGoForward`.
- `ZoomFactor` must be greater than 0. Scripts, script dialogs, developer tools, the status bar and context menus are on by default and can be switched off.

Cookies and other data go to `UserDataFolder`. If it is empty, that is a folder for your program below `%LOCALAPPDATA%`. Changing `UserDataFolder` or `BrowserExecutableFolder` starts the browser again with a new history.

`TWebBrowser` (`dcl/windows_web_browser.hpp`) is for programs that need the older Internet Explorer control or its `Document` object. `SelectedEngine` is `IEOnly` by default. `EdgeIfAvailable` uses WebView2 if it is installed, and `EdgeOnly` requires it. `GoHome` exists only for Internet Explorer. The designer shows a placeholder for both controls.

## Media and animations

`TMediaPlayer` (`dcl/windows_media.hpp`) plays sound, video and discs through the Windows media interface and shows a row of buttons.

```cpp
Player.FileName = L"intro.wav";
Player.Open();
Player.Play();
```

`Open` throws `std::runtime_error` if the file or device cannot be opened. `AutoOpen` (default false) opens it with the form. `DeviceType` chooses the device, and `AutoSelect` goes by the file name. `Display` and `DisplayRect` place a video in another control.

`Capabilities` tells you what the open device can do. With `AutoEnable` (default true) the buttons follow it and the current `Mode`. Reading `Mode` asks the device, which helps when something else has changed it. `OnClick` runs before the command of a button and can cancel it, and `OnPostClick` runs afterwards. `Wait` and `Notify` apply to the next command only, and `OnNotify` reports its end.

`Position`, `Length` and the track values use `TimeFormat`. Tracks count from 1.

```cpp
if (Player.Tracks >= 2)
{
	const auto Start = Player.TrackPosition[2];
	if (!Player.Error)
		Player.Position = Start;
}
```

A track query on a closed player throws `std::logic_error`. If the device cannot answer, the result is 0 and `Error` is set. Check `Error`, because 0 is also a valid position. Discs use the packed track, minute, second and frame format.

`TAnimate` (same header) plays a silent AVI clip from a file (`FileName`) or a resource (`ResName` or `ResID`). `Active` or `Play` starts it. `Repetitions` 0 plays it until you stop it. `Transparent` (default true) shows the background of the parent through the clip.

## Gestures

Users can draw a stroke with the mouse, a pen or a finger to run a command. Put a `TGestureManager` (`dcl/windows_gestures.hpp`) on the form and connect a gesture, a control and an action.

```cpp
Gestures.AssignGesture(Page, static_cast<int>(Dcl::TStandardGesture::Left), &Back);
```

A stroke is drawn with the left mouse button held down. The control's `OnGesture` runs first and can set `Handled`. Otherwise the action runs. Standard gestures have the IDs 1 to 34, your own have -512 to -1. `Sensitivity` (80) sets how closely a stroke must match. `Control.Touch` holds the manager of a control and its options for touch gestures such as zoom and pan.

`TGestureRecorder` (`dcl/windows_gesture_controls.hpp`) lets the user draw a new gesture and adds it to its manager. `TGestureListView` lists gestures, and `TGesturePreview` shows how to draw the selected one. `TTouchKeyboard` is a keyboard on the form that types into the control with the focus. `Layout` selects the full keyboard or the number pad.

`ExportGestures` returns your own gestures as JSON, and `ImportGestures` adds them to another manager. `ExportToFile` and `ImportFromFile` do the same with a UTF-8 file.

```cpp
Target.ImportGestures(Source.ExportGestures());
```

The file has the `format` `DCL.Gestures`, the `version` 1 and a list of `gestures`, each with `id`, `name` and `points` as `[x, y]` pairs. `deviation` and `errorMargin` are percentages with the default 20. A gesture that already exists in the same form is skipped. If an ID or name is already used for a different gesture, nothing is imported and an exception is thrown. Actions, controls and `Sensitivity` are not part of the file.

## Dynamic data exchange

The DDE components (`dcl/windows_dde.hpp`) exchange text with older programs that offer this interface.

```cpp
if (Conversation.SetLink(L"Excel", L"Sheet1") && Conversation.OpenLink())
{
	const auto Value = Conversation.RequestData(L"R1C1");
	Conversation.PokeData(L"R1C2", Value);
}
```

**As a client,** `TDdeClientConv` holds the conversation with a service and a topic. A `TDdeClientItem` with `DdeConv` and `DdeItem` receives every new value and reports it with `OnChange`. `ConnectMode` is `Automatic` by default. With `Manual` you call `OpenLink`. `SetLink`, `OpenLink`, `PokeData` and `ExecuteMacro` return false if they fail. `RequestData` throws `std::logic_error` without a connection, and setting `DdeService` or `DdeTopic` throws if the connection is refused. A call waits up to 3 seconds for the other program.

**As a server,** add a `TDdeServerConv` and a `TDdeServerItem` for each value. The service name is the name of your program file up to the first dot, the topic is the name of the conversation component, and the item is the name of the item component. An item without a conversation uses the caption of the form as the topic. Setting `Text` or `Lines` informs the clients. `OnPokeData` runs when a client has changed the value, and `OnExecuteMacro` gets commands. Without that handler commands are refused.

`TextFormat` is `Ansi` by default, and sending text the code page does not have fails. Use `Unicode` if the other program supports it. A new format closes the connection, and only the automatic mode opens it again. `FormatChars` (default false) keeps line breaks and other control characters in received text. Otherwise they become spaces.

`CopyToClipboard` on a server item and `PasteLink` on the client let the user connect two programs by copy and paste.

## COM+ catalog

`TCOMAdminCatalog` (`dcl/windows_com_admin.hpp`) reads and changes the COM+ applications of a computer.

```cpp
auto Applications = Catalog.GetCollection(L"Applications");
Applications.Populate();
for (long Index = 0; Index < Applications.Count; ++Index)
	ShowApplication(Applications.Items[Index]);
```

Call `Populate` before you read `Count` or `Items`. Every object has a `Name`, a `Key` and a `Value` for each property name. The key opens the collections below an object. Changes, added and removed objects are written when you call `SaveChanges`. `Connect(server)` opens the catalog of another computer. A failure throws `std::system_error`, for example when the user does not have the rights.
