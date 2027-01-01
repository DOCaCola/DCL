# Components

This is the list of all components in DCL, in the order of the designer's toolbox. Use it to find the right component and the guide that explains it. The [Gallery](../examples/gallery/README.md) shows most of them running. The end of this page lists the properties they share, what DCL leaves out, and the open work.

## Common Controls

| Component | Use it for | Guide |
| --- | --- | --- |
| `TLabel` | Text, also with word wrap and access keys | [Layout](windows-layout-usage.md#panels-and-labels) |
| `TTextEdit` | A line or several lines of plain text | [Text and lists](shell-widgets-usage.md) |
| `TMaskEdit`, `TLabeledEdit`, `TButtonedEdit` | Text with a fixed format, a label or buttons | [Native controls](native-controls-usage.md#edit-fields) |
| `TPathEdit` | The path of a file or folder, with suggestions and a button that opens the picker | [Native controls](native-controls-usage.md#edit-fields) |
| `THotKey`, `TIPAddress` | A key combination, an IPv4 address | [Native controls](native-controls-usage.md#edit-fields) |
| `TNumericUpDown`, `TDomainUpDown` | Exact numbers and fixed choices with arrow buttons | [Native controls](native-controls-usage.md#numbers-and-choices-with-arrows) |
| `TRichEdit` | Formatted text | [Native controls](native-controls-usage.md#rich-text) |
| `TPopupMemoEdit` | Several lines of text in a drop-down window | [Data grid](data-grid.md#popup-controls) |
| `TButton` | Push buttons, split buttons and command links | [Command buttons](windows-bars-usage.md#buttons-linked-to-an-action) |
| `TBitBtn`, `TSpeedButton` | Buttons with pictures, small tool buttons | [Buttons and checks](check-controls.md) |
| `TCheckBox`, `TRadioButton`, `TToggleBox` | Yes or no, one of several, a button that stays pressed | [Buttons and checks](check-controls.md) |
| `TLinkLabel` | Text with links | [Native controls](native-controls-usage.md#search-box-switch-and-links) |
| `TListBox` | A simple list | [Text and lists](shell-widgets-usage.md) |
| `TCheckListBox` | A list with check boxes | [Buttons and checks](check-controls.md) |
| `TListView` | Lists with columns, groups or pictures | [List views](windows-list-view-usage.md) |
| `TTreeView` | A tree | [Trees, combos and pages](native-collections-usage.md) |
| `TComboBox`, `TComboBoxEx` | A drop-down list, also with pictures and indents | [Trees, combos and pages](native-collections-usage.md) |
| `TColorBox` | A color from a drop-down list | [Trees, combos and pages](native-collections-usage.md) |
| `TColorListBox` | A color from a list | [Less common controls](#less-common-controls) |
| `TCheckComboBox`, `TLookupComboBox` | Several choices, or a choice from a table, in a drop-down window | [Data grid](data-grid.md#popup-controls) |
| `TDateTimePicker` | A date or time | [Dates and times](date-time-picker.md) |
| `TMonthCalendar` | A calendar with one day or a range | [Month calendar](month-calendar.md) |
| `TTrackBar`, `TScrollBar`, `TProgressBar`, `TUpDown` | A position in a range | [Ranges](native-ranges.md) |
| `THeaderControl` | Column headings for your own list | [Less common controls](#less-common-controls) |
| `TImage` | A picture | [Painted controls](painted-controls.md) |
| `TShape`, `TBevel`, `TPaintBox` | Simple shapes, lines, your own drawing | [Painted controls](painted-controls.md) |
| `TAnimate`, `TMediaPlayer` | Silent AVI clips, sound and video | [Native controls](native-controls-usage.md#media-and-animations) |
| `TEdgeBrowser`, `TWebBrowser` | Web pages | [Native controls](native-controls-usage.md#web-pages) |
| `TBalloonHint`, `TTrayIcon` | A hint at a control, an icon in the notification area | [Native controls](native-controls-usage.md#tray-icon-and-balloon-hints) |
| `TTaskbar` | Progress and a small picture on the taskbar button | [Native controls](native-controls-usage.md#taskbar-button) |

## Containers

| Component | Use it for | Guide |
| --- | --- | --- |
| `TPanel` | A plain area for other controls | [Layout](windows-layout-usage.md#panels-and-labels) |
| `TGroupBox`, `TRadioGroup`, `TCheckGroup` | A frame with a heading, or a ready-made group of choices | [Buttons and checks](check-controls.md) |
| `TFlowPanel`, `TGridPanel` | Controls one after the other, or in rows and columns | [Layout](windows-layout-usage.md#flow-grid-and-other-panels) |
| `TSplitter`, `TSplitContainer` | Areas the user can resize | [Layout](windows-layout-usage.md#splitter) |
| `TCategoryPanelGroup`, `TCategoryPanel` | Sections that open and close | [Layout](windows-layout-usage.md#category-panels-and-button-lists) |
| `TScrollBox`, `TPageScroller` | Content that is larger than its place | [Scrolling containers](scrolling-containers.md) |
| `TPageControl`, `TNotebook` | Pages with or without tabs | [Trees, combos and pages](native-collections-usage.md) |
| `TTabControl` | Tabs without pages | [Layout](windows-layout-usage.md#flow-grid-and-other-panels) |
| `TTabSet` | A row of tabs, by default at the lower edge | [Less common controls](#less-common-controls) |
| `TDockTabSet` | Tabs for docked tools | [Docking](docking.md) |
| `TFrame` | A part of a form that you use in several places | [Form files](form-file-usage.md#frames) |
| `TOleContainer` | A document of another program | [Native controls](native-controls-usage.md#embedded-documents) |

## Menus & Toolbars

| Component | Use it for | Guide |
| --- | --- | --- |
| `TActionList` | Commands shared by menus, toolbars and buttons | [Actions and menus](windows-commands-usage.md) |
| `TMainMenu`, `TContextMenu` | Windows menus | [Actions and menus](windows-commands-usage.md) |
| `TToolBar`, `TStatusBar` | A row of commands, a line of status texts | [Toolbars and status bars](windows-bars-usage.md) |
| `TCoolBar`, `TControlBar` | Several toolbars that the user can move | [Toolbars and status bars](windows-bars-usage.md#cool-bars-and-control-bars) |
| `TActionManager`, `TActionMainMenuBar`, `TActionToolBar`, `TPopupActionBar` | Menus and toolbars that DCL draws and the user can change | [Actions and menus](windows-commands-usage.md#action-bars) |
| `TStandardColorMap`, `TXPColorMap`, `TTwilightColorMap`, `TFlatLightColorMap` | Colors for these menus and toolbars | [Actions and menus](windows-commands-usage.md#action-bars) |
| `TCustomizeDlg` | A window in which the user rearranges the action bars | [Actions and menus](windows-commands-usage.md#action-bars) |
| `TButtonGroup`, `TCategoryButtons` | Many buttons in a list, also in sections | [Layout](windows-layout-usage.md#category-panels-and-button-lists) |

## Data & Grids

| Component | Use it for | Guide |
| --- | --- | --- |
| `TDataGrid` | Large tables with typed columns, sorting, filters, tree rows, editing and totals | [Data grid](data-grid.md) |
| `TStringGrid`, `TDrawGrid` | Small tables of text, or cells you draw | [Native controls](native-controls-usage.md#string-and-draw-grids) |
| `TValueListEditor` | A list of keys and values | [Native controls](native-controls-usage.md#string-and-draw-grids) |
| `TPropertyGrid` | Settings or the properties of an object | [Property grid](windows-property-grid-usage.md) |
| `TTrendGraph` | Values over time | [Trend graphs](trend-graphs.md) |

## Components

| Component | Use it for | Guide |
| --- | --- | --- |
| `TImageList` | Pictures shared by several controls | [Image sources](image-sources.md) |
| `TTimer`, `TIdleTimer` | Regular calls, or calls while the user does nothing | [Application events](application-events-usage.md#timers) |
| `TApplicationEvents`, `TApplicationProperties` | Events and settings of the whole program | [Application events](application-events-usage.md) |
| `TPopupNotifier` | A small message window in the corner of the screen | [Application events](application-events-usage.md#notification-popups) |
| `THTMLHelpDatabase`, `THTMLBrowserHelpViewer` | Help pages in the browser | [Application events](application-events-usage.md#help-pages) |
| `TAsyncProcess` | Another program whose output you read | [Application events](application-events-usage.md#child-processes) |
| `TDdeClientConv`, `TDdeClientItem`, `TDdeServerConv`, `TDdeServerItem` | Data exchange with older programs | [Native controls](native-controls-usage.md#dynamic-data-exchange) |
| `TCOMAdminCatalog` | COM+ applications | [Native controls](native-controls-usage.md#com-catalog) |
| `TComponent` | A plain component that can own others | [Component core](component-core-usage.md) |

## Printing and Dialogs

| Component | Use it for | Guide |
| --- | --- | --- |
| `TPrintDialog`, `TPrinterSetupDialog`, `TPageSetupDialog` | Print settings. `Printer()` does the [printing](native-controls-usage.md#printing). | [Dialogs](windows-dialogs-usage.md#classic-dialogs) |
| `TFileOpenDialog`, `TFileSaveDialog` | Choosing files and folders | [Dialogs](windows-dialogs-usage.md#open-and-save-files) |
| `TOpenDialog`, `TSaveDialog`, `TOpenPictureDialog`, `TSavePictureDialog`, `TOpenTextFileDialog`, `TSaveTextFileDialog` | Choosing files with the classic dialogs, also with a preview or a text encoding | [Dialogs](windows-dialogs-usage.md#classic-dialogs) |
| `TFontDialog`, `TColorDialog` | A font or a color | [Dialogs](windows-dialogs-usage.md#classic-dialogs) |
| `TFindDialog`, `TReplaceDialog` | Find and replace while the document stays usable | [Dialogs](windows-dialogs-usage.md#classic-dialogs) |
| `TTaskDialog` | Questions, messages and progress | [Dialogs](windows-dialogs-usage.md#task-dialogs) |

## Windows 10

| Component | Use it for | Guide |
| --- | --- | --- |
| `TToggleSwitch`, `TActivityIndicator`, `TSearchBox` | On or off, work in progress, a search text | [Native controls](native-controls-usage.md#search-box-switch-and-links) |
| `TNumberBox` | A number, also typed as a calculation | [Native controls](native-controls-usage.md#numbers-and-choices-with-arrows) |
| `TSplitView` | A side panel that slides open | [Layout](windows-layout-usage.md#flow-grid-and-other-panels) |
| `TStackPanel`, `TRelativePanel` | Controls in a line, or placed relative to each other | [Layout](windows-layout-usage.md#flow-grid-and-other-panels) |
| `TCardPanel` | Pages that you switch from code | [Trees, combos and pages](native-collections-usage.md) |
| `TCalendarView` | A calendar drawn by DCL | [Month calendar](month-calendar.md) |
| `TCalendarPicker` | A date from a calendar in a drop-down window | [Dates and times](date-time-picker.md) |
| `TDatePicker`, `TTimePicker` | A date or time from columns in a drop-down window | [Dates and times](date-time-picker.md) |

## Ribbon and Gestures

| Component | Use it for | Guide |
| --- | --- | --- |
| `TRibbon`, `TRibbonGroup` | Commands in groups on tabs | [Native controls](native-controls-usage.md#ribbon) |
| `TRibbonApplicationMenuBar`, `TRibbonQuickAccessToolbar` | The application button, commands that are always visible | [Native controls](native-controls-usage.md#ribbon) |
| `TRibbonComboBox`, `TRibbonSpinEdit` | A choice or a number in a ribbon group | [Native controls](native-controls-usage.md#ribbon) |
| `TScreenTipsManager`, `TScreenTipsPopup` | Hints with a heading and a description | [Native controls](native-controls-usage.md#ribbon) |
| `TGestureManager` | Commands that are drawn as a stroke | [Native controls](native-controls-usage.md#gestures) |
| `TGestureListView`, `TGesturePreview`, `TGestureRecorder` | Showing and recording gestures | [Native controls](native-controls-usage.md#gestures) |
| `TTouchKeyboard` | A keyboard on the form | [Native controls](native-controls-usage.md#gestures) |

## Legacy

These controls help when you move an older program to DCL. For new forms use the component in the last column.

| Component | What it is | For new forms |
| --- | --- | --- |
| `TFileListBox`, `TDirectoryListBox`, `TDriveComboBox`, `TFilterComboBox` | [File lists on a form](windows-dialogs-usage.md#file-lists-on-a-form) | `TFileOpenDialog` |
| `TDirectoryOutline` | A tree of folders | `TTreeView` |
| `TOutline` | A tree made from indented lines of text | `TTreeView` |
| `THeader` | Column headings from a list of texts | `THeaderControl` |
| `TTabbedNotebook` | Pages with tabs in several rows | `TPageControl` |
| `TSpinButton` | Two arrow buttons without a value | `TUpDown`, `TNumericUpDown` |
| `TCalendar` | A month as a grid | `TMonthCalendar` |
| `TColorGrid` | Sixteen colors. The left button or F chooses the foreground, the right button or B the background. | `TColorBox` |

## Less common controls

`THeaderControl` (`dcl/windows_grid_editors.hpp`) shows headings above a list that you draw. `AddSection` adds a heading. `OnSectionClick` reports a click and `OnSectionResize` a new width. `OnSectionTrack` runs while the user drags a width, and `OnSectionDrag` when the user moves a heading, which needs `DragReorder`. These two can change the result or refuse it with `Allow = false`.

`TColorListBox` (`dcl/windows_color_lists.hpp`) shows the same colors as `TColorBox` in a list that is always open. `Selected` is the chosen color, and `OnChange` reports a new choice.

`TTabSet` (`dcl/windows_tabs.hpp`) shows a row of tabs and has no pages. `OnChange` runs before the tab changes and can refuse it.

## Parts of other components

Menu items, toolbar buttons, tree nodes, tab pages, bands, ribbon pages and similar parts are components too. You add them with a method of their owner, such as `AddItem` or `AddPage`, or in the designer with the editor of the owner.

## Properties all controls share

- **Place and size:** `Anchors`, `Align`, `Margins` with `AlignWithMargins`, `Padding`, and the smallest and largest size. See [Layout](windows-layout-usage.md).
- **Mouse and hints:** `Cursor`, `Hint`, `ShowHint`, `ContextMenu` and `Touch`. See [input events](control-input-events.md).
- **Drag and drop:** `AllowDrop`, the drag events and docking. See [Docking and drag and drop](docking.md).
- **Accessibility:** a name, a description and a role for screen readers. See [accessible names and values](accessibility-values.md). The parts of controls that DCL draws are available too, for example the cells of a [data grid](data-grid.md#accessibility).
- **Colors:** all controls follow the light or dark [color mode](dark-mode-usage.md) of the program.

Some controls limit their size or alignment:

| Control | Limit |
| --- | --- |
| `TComboBox`, `TDriveComboBox`, `TFilterComboBox`, `TRibbonComboBox` | The font sets the height. `Align` can be `None`, `Top` or `Bottom`, and there is no `MinHeight`. |
| `TStatusBar` | `Align` can be `None`, `Top` or `Bottom`. |
| `TSplitter` | `Align` is one of the four edges. |

## What DCL leaves out

- **Database controls,** data binding and network components.
- **Components for the application manifest and for Windows shell pictures.** The build adds the manifest, and pictures come from image lists or program resources.
- **The animations that older Windows versions had built in,** such as flying files. `TAnimate` plays your own files and resources.
- **Base classes** such as `TControl`, `TWinControl` and `TCustomControl` are not in the toolbox. Use them to write [your own controls](custom-controls-usage.md).

A form can contain classes that the designer does not know. It keeps their data, see [unknown classes](unknown-class-preservation.md). Such an object cannot be copied while it refers to something outside the copied selection.

## Open work

These checks still have to be done by hand with real devices and programs:

- the look of all controls on monitors with different scaling
- typing with an input method editor, for example for Chinese or Japanese
- working with screen readers and other assistive programs
