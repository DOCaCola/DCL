# Layout, panels and forms

This guide explains how DCL arranges controls, which containers help with that, and how forms behave as windows. Scrolling is described in [scrolling containers](scrolling-containers.md), drawing your own controls in [custom controls](custom-controls-usage.md).

## Align, anchors and margins

```cpp
Tools.Align = Dcl::TAlign::Top;
Navigation.Align = Dcl::TAlign::Left;
Content.Align = Dcl::TAlign::Client;
Status.Anchors = Dcl::TAnchors::Left | Dcl::TAnchors::Right | Dcl::TAnchors::Bottom;
```

`Align` puts a control at an edge of its parent. Controls at the top and bottom are placed first, then left and right, and `Client` takes what is left. Controls with the same alignment follow `LayoutOrder` and then the order in which they got their parent. A parent can have one visible `Client` child.

Controls with `Align` set to `None` keep their position. `Anchors` (default left and top) keeps the distance to the chosen edges when the parent changes size. Anchoring to opposite edges makes the control grow. The distances are measured at the size the form was designed in.

`Padding` on the parent and `Margins` with `AlignWithMargins` on the child add space.

Sizes and positions are logical units at 96 DPI. An aligned control keeps the size you gave it as its wish. If the parent becomes too small, it shrinks, and it grows back later. `GetGeometry()` returns the wish, and `GetNativeBounds()` returns the current place in pixels when there is one.

`MinWidth`, `MinHeight`, `MaxWidth` and `MaxHeight` limit the size. A container needs at least the space its aligned children need. A form does not let the user make it smaller than that. If the space is still too small, a container keeps the last arrangement and cuts it off.

Changes take effect automatically. Put several changes between `BeginLayoutUpdate()` and `EndLayoutUpdate()` to arrange only once, for example when you exchange the `Client` control. A second visible `Client` child throws an exception, inside such a pair at its end.

`OnResize` runs after a control has got a new size. Do not change the size of the same control there on every call, because that never ends.

## Panels and labels

`TPanel` is a plain container. It starts without a frame and with the background of its parent, as do the panels described below. `BevelOuter` and `BevelInner` draw a frame. On a tab page, controls with the parent's background show the background of the page. `FullRepaint` (default true) draws the whole panel again when its size changes. Without a caption you can turn it off to draw less.

The caption of a panel is placed with `Alignment` and `VerticalAlignment` and is centered by default. A label has `Alignment` and `Layout` and starts at the top left.

- `WordWrap` on `TLabel` breaks the text into lines.
- `AutoSize` fits the label to its text. With `WordWrap` the width stays and the height follows.
- `EllipsisPosition` shortens a text that does not fit, at the `End`, at a `Word`, or in the middle of a `Path`. It has no effect with `AutoSize`. Assistive programs still get the full text.
- `ShowAccelChar` (default true) uses `&` to mark the access key, which moves the focus to `FocusControl` or the next control. Write `&&` for the character itself. Set it to false to show every `&`.

## Flow, grid and other panels

`TFlowPanel` (`dcl/windows_layout_panels.hpp`) places its children one after the other. `FlowStyle` sets the direction, and `AutoWrap` starts a new line at the edge.

`TGridPanel` (same header) places children in cells and starts with two columns and two rows. `ColumnCollection` and `RowCollection` describe the tracks. A track has an absolute size in logical units, fits its content (`Auto`), or takes a share of the remaining space (`Percent`). `GetCell` and `SetCell` read and set the zero-based column and row of a child and how many cells it covers. Cells must be in the grid and must not overlap. `ExpandStyle` decides whether new children add rows, add columns or need a free cell. In the designer the children have `Column`, `Row`, `ColumnSpan` and `RowSpan`.

`TStackPanel` and `TRelativePanel` (`dcl/windows_modern.hpp`) arrange children in a line or relative to each other. `TSplitView` in the same header is a side panel that slides open. `Opened` opens and closes it. `AnimationStep` (1 to 65535 logical units, default 20) and `AnimationDelay` (0 to 65535 ms, default 15) set the speed. `UseAnimation` set to false, or a delay of 0, switches at once. `OnOpening`, `OnOpened`, `OnClosing` and `OnClosed` report the steps.

`TTabControl` shows tabs without pages. `MinTabWidth` is the smallest tab width in logical pixels, and -1 uses the system width. Without `ShowPaneBorder` only the tabs and the line below them are drawn.

## Splitter

`TSplitter` (`dcl/windows_layout.hpp`) lets the user change the size of an aligned control. Put it between the control at the edge and the `Client` control, give it the same `Align` as the edge control, and connect both.

```cpp
Splitter.Align = Dcl::TAlign::Left;
Splitter.SetPanes(Dcl::TComponentRef<Dcl::TControl>(Navigation), Dcl::TComponentRef<Dcl::TControl>(Content));
Splitter.ResizeStyle = Dcl::TResizeStyle::Update;
```

`ResizeStyle` is `Line` (default) or `Pattern` to show a guide and change the size on release, `None` to change it on release without a guide, and `Update` to change it while dragging.

`OnCanResize` receives the new size in logical units and `Allow`. You can change both. `OnMoved` runs after each change of the size. The minimum sizes of both controls limit the movement. Escape cancels and restores the old size.

With the keyboard, the arrow keys move the splitter by 1 unit, with Shift by 10, and Home and End go to the limits.

## Split container

`TSplitContainer` (same header) has two panels and a divider between them. Put controls into `Panel1` and `Panel2`.

```cpp
Mail.Align = Dcl::TAlign::Client;
Mail.SplitterDistance = 220;
Mail.FixedPanel = Dcl::TFixedPanel::Panel1;
Folders.Parent = &Mail.GetPanel1();
Messages.Parent = &Mail.GetPanel2();
```

- `Orientation` is `Vertical` (default, side by side) or `Horizontal` (one above the other).
- `SplitterDistance` (default 50) is the size of the first panel, `SplitterWidth` (default 4) the width of the divider.
- `Panel1MinSize` and `Panel2MinSize` (default 25) limit the divider. If there is not enough space for both, the first panel wins.
- `FixedPanel` names the panel that keeps its size when the container changes. With `None` (default) both change in proportion.
- `IsSplitterFixed` locks the divider.
- `Panel1Collapsed` and `Panel2Collapsed` hide one panel and give the other all the space. Hiding one shows the other. The distance is kept for later.

The panels change when the user releases the mouse or the arrow key. `OnSplitterMoving` runs before, and can change `Distance` or set `Cancel`. `OnSplitterMoved` runs once after a change. Escape cancels.

## Category panels and button lists

`TCategoryPanel` raises `OnCollapse` and `OnExpand` after it has closed or opened, also from code. Loading a form raises neither.

`TCategoryButtons` and `TButtonGroup` (`dcl/windows_button_groups.hpp`) show buttons in a list.

- `OnHotButton` runs when the mouse enters or leaves a button. `TButtonGroup` passes the index, -1 for none. `TCategoryButtons` passes the previous and the current button.
- `OnReorderButton` runs after a button was moved by dragging or with `MoveItem`, and `OnReorderCategory` after a category was moved.
- `OnCategoryCollapse` reports a category that was opened or closed. A click on its heading also raises `OnCategoryClicked`.

## Showing and closing forms

| Event | When |
| --- | --- |
| `OnShow` | Each time the form becomes visible |
| `OnShown` | After the form has become visible for the first time |
| `OnHide` | Each time the form is hidden |
| `OnActivate`, `OnDeactivate` | The form becomes the active window or stops being it, also when the user switches between forms of the program |
| `OnCloseQuery` | Before the form closes. Refuse here to keep it open. |
| `OnClose` | The form closes. Its window still exists. |

`Close()` asks `OnCloseQuery` and then closes. Hiding a form does not raise `OnClose`. A modal form that ends with a result raises `OnClose` once.

## Form options

- `BorderStyle` is `Window`, `Dialog`, `ToolWindow`, `None`, `Single` or `SizeToolWindow`.
- `BorderIcons` selects the system menu and the minimize, maximize and help buttons. Windows shows the help button only without the other two.
- `WindowState` is `Normal`, `Minimized` or `Maximized`. `Geometry` always describes the normal window.
- `Placement` is `Manual`, `DefaultPosition` (Windows chooses the position), `CenterScreen` or `CenterOwner`. For `CenterOwner`, set `WindowOwner` before you show the form. The window is never made larger than the screen area for its minimum size.
- `FormStyle` set to `StayOnTop` keeps the form above other windows.
- `ShowTitleBar` set to false hides the title bar. The form keeps its caption for the taskbar, its menu and its sizing border.
- `ShowInTaskbar` set to false hides a form without an owner from the taskbar.
- `AlphaBlend` with `AlphaBlendValue` (0 to 255) makes the whole form transparent. `TransparentColor` with `TransparentColorValue` makes one color invisible.

The form file stores these options, but not `WindowOwner` and `UseOwnerCommands`. They connect a form to another one and are set in code.

## Focus and dialog buttons

`ActiveControl` names the control that has the focus when the form is activated for the first time. Without it, or if the control cannot take the focus, the first control in tab order gets it. When the user returns to the form later, the control that had the focus last gets it again.

Before the first activation, `ActiveControl` returns the control you set. After that, it returns the control that has the focus, and assigning a control moves the focus. `GetConfiguredActiveControl()` always returns the control you set, which is also the one that the form file stores.

`DefaultButton` is the button that Enter presses, and `CancelButton` the one that Esc presses. Both must be on the form.

## Document windows

A form with `FormStyle` set to `MDIForm` is a frame for document windows. Its documents are forms with `MDIChild`. Show the frame first. If the program has several frames, set the window owner of a document to its frame. The documents use the space between the aligned controls of the frame.

`GetMDIChildren()`, `MDIChildCount` and `ActiveMDIChild` return the open documents. `Cascade()`, `Tile()` with `TileMode`, `ArrangeIcons()`, `Next()` and `Previous()` arrange and switch them. Ctrl+F6 and Ctrl+Shift+F6 switch documents, and Ctrl+F4 closes the active one. Closing the frame asks the `OnCloseQuery` of every document.

The menu of the active document joins the menu of the frame. Its headings replace the frame's headings with the same `GroupIndex`, and the others are added in the order of their index. `WindowMenu` names the menu that lists the open documents. The frame and its documents must use the same kind of menu, either `TMainMenu` or an action main menu bar. Mixing them throws `std::invalid_argument`. A form without a menu is fine.
