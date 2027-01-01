# DCL Gallery

The Gallery is a statically linked Windows application with 54 component pages and an App samples page that opens five small applications. Choose a page in Navigation, change an option, and watch the Event log for the result. Clear log and Pause log are on the toolbar beside Previous, Next and Search. The Form and C++ tabs show the example that is running. The C++ tab shows the page class from `pages/<Page>.cpp.inc`, the same file the executable compiles. The checks that `--verify` runs on the page are in `pages/<Page>.verify.inc` and are not shown. The App samples checks are in `shell.cpp`. Search by component, keyword or `#tag`. View → Color Mode, or the Color mode drop-down on the toolbar, switches between System, Light and Dark and changes the open windows live. View → Reset Layout restores the default pane sizes.

## Build and run

From the repository root in an x64 MSVC environment:

```bash
cmake --preset msvc-x64
cmake --build --preset msvc-debug --target dcl_gallery
../build/msvc-x64/Debug/dcl_gallery.exe
../build/msvc-x64/Debug/dcl_gallery.exe --verify
../build/msvc-x64/Debug/dcl_gallery.exe --capture ../scratch/gallery/captures
```

For an optimized build, use `msvc-release` and the `Release` executable. CMake generates typed bindings and embeds the forms. `--verify` runs the page and app sample checks without displaying windows on the user's desktop. For one page, pass its form name or navigation title, for example `--verify ListViews` or `--verify "List view"`. This skips cross-page and showcase checks. `--capture` writes a Light and Dark PNG for each page and app sample, switching the same window live on a private desktop. Windows supplies its print rendering for the outer window frame. WebView2 needs a desktop shared with its browser process. The WebView capture shows the host's unavailable state there. Verification also opens the local document in a hidden browser on the normal desktop.

## App samples

The App samples page is the last item in Navigation. It has a button for each sample, and only these buttons open one. A sample that is already open comes to the front, and the Settings dialog is modal. A search for a sample by title, tag or a class its form uses finds the page.

| Sample | Try it |
| --- | --- |
| Text editor | Open a text file, find and replace a word, change the display font, and save the document. The menu and toolbar share actions. |
| Live dashboard | Follow two simulated presses. A worker queues updates on the UI dispatcher for both graphs, load bars and the virtual report. |
| Settings dialog | Edit the operator name, totals and alerts. OK validates and applies them to the dashboard. Cancel discards the edits. Settings last for the Gallery session. |
| File browser | Select a directory or activate a folder in the report. Drag the splitter to resize the directory tree. Browsing leaves the process working directory unchanged. |
| Docking layout | Rearrange, tab, pin or float the Outline and Inspector. Save or restore the arrangement, or reset it to the two-sided layout. The saved workspace is `%LOCALAPPDATA%/DCL/Gallery/showcase-layout.json`. |

## Common control states

The Gallery shows each common control in the states that matter for theming, in both Light and Dark. View > Color Mode switches the whole Gallery live.

| Control and states | Where |
| --- | --- |
| Push button, disabled push button | Buttons and toggles: Run task, Publish |
| Default push button | The About box and the Settings dialog app sample: OK. A form marks its default button, so a page frame shows none. |
| Split button | Buttons and toggles: Export. The arrow opens the format menu. |
| Check box unchecked, checked and partly checked, each also disabled | Buttons and toggles: Settings column |
| Radio button set and unset, each also disabled | Buttons and toggles: Run mode column |
| Progress bar normal, error, paused and marquee | Ranges: Job status |
| Edit normal, disabled and read-only | Text input: Project name, Approved by, Order number. The Read-only fields option locks every field. |
| Password edit | Text input: Server password |
| Combo box drop-down and drop-down list, each also disabled | Lists and combos: Ship to and Region (drop-down), Collection, Courier and Destination (drop-down list). Destination is a long list of 249 countries and territories with type-ahead and an option for 8 or 20 visible rows |
| Link | Labels and links |
| Up-down with a buddy edit | Ranges: the level field beside the trackbar |
| Trackbar with ticks and a position tip | Ranges: Transfer level. The Position tip options move the tip above or below the thumb or hide it. |
| Tab control | Pages and tabs |
| List box | Lists and combos: Titles |
| IP address | Text input: Proof server |
| Report list view with and without grid lines | List view: the virtual report shows grid lines, the grouped documents do not. The Report grid lines option switches them. |
| Tree view with lines and buttons | Tree view |
| Hot key | Text input: Shortcut |
| Rich edit | Find and replace |
| Date and time picker with the long date, time picker | Date and time |
| Month calendar | Date and time |
| Horizontal and vertical scroll bars | Ranges: Fine adjustment and Vertical |
| Status bar with size grip | The Gallery window and the Reading layout window of Main and popup menus |
| Status bar panels that host controls | Split container: the mail status bar holds a Check mail toolbar and a sync progress bar. Main and popup menus: the Reading layout window holds a zoom slider. |
| Rebar with a toolbar | Toolbars and control bars: the Document band holds a toolbar, the Find band a search box. The Document band opens narrower than its toolbar, so its chevron (ShowChevron) offers the buttons that do not fit, by click or F4, and Show the band chevron switches it. Also the Reading layout window of Main and popup menus. |
| Main menu | Main and popup menus: the Reading layout window |
| Color and font dialogs | File, font and color dialogs |
| Task dialog | Task dialogs: custom and common buttons, command links, radio buttons with a verification check box, an error with expandable details, a footer link and a button that keeps the dialog open, links in the main text with details expanded by default, a shield icon, a timer-driven progress bar with Pause and Resume, a marquee progress bar in a minimizable dialog, a countdown that closes its dialog, shields on command links switched by the verification check box, a four-page wizard in one window, and custom main and footer icons |
| Message box | Task dialogs: Message box |

## Events and behavior options

| Feature | Where |
| --- | --- |
| Form lifecycle: OnShow, OnShown (first presentation only), OnActivate, OnDeactivate, OnHide, OnCloseQuery and OnClose | Windows and forms: Open the proof window and Hide it, switch back to the Gallery, and close it. Refuse to close the proof vetoes the close. The timeline lists the last steps. |
| OnMouseWheel, OnContextPopup and OnResize | Scroll box: the wheel over the checklist logs its delta, and Handle the mouse wheel stops the box from scrolling. Shift+F10, the context menu key or a right click on a step opens the step menu and logs whether the keyboard or the pointer asked. Resizing the Gallery or removing the frame logs the checklist's new client area. |
| Scroll bar Tracking | Scroll box: scroll bars track the thumb by default, so dragging the checklist's thumb moves the steps live. Turning off Scroll while dragging sets Tracking off, and the steps move only when the thumb is released. |
| Multiline edit with WordWrap and HorizontalScroll | Text input: Notes, with the Wrap long lines and Horizontal scroll bar options |
| Combo box OnDropDown and OnCloseUp | Lists: Ship to loads its recent cities the first time its list opens and logs whether the list closed with a choice. |
| Tree nodes loaded on demand with HasChildren and OnExpanding | Tree view: the Archive folder loads its folders when it opens, and Retired covers turns out empty. Refuse the next expansion keeps the next folder closed. |
| List view label editing | List view: F2 renames a grouped document. An empty name is rejected and the old name stays. |
| Collapsed split container panels | Split container: Hide the folders collapses the folder pane, and Reading pane Off collapses the reading pane. |
| Label caption placement, ellipsis and literal ampersands | Labels and links: Caption placement moves the proof counter left, right, up and down. Shorten the path picks the folder, end or word ellipsis for a long manuscript path. The imprint shows its ampersand until Treat & as a mnemonic is on. |
| Panel caption placement | Panels and splitters: Masthead caption places the masthead title left, right, top or bottom. |
| Command link with a note and administrator shield | Buttons and toggles: Publish to the press portal is a command link with a note. Require administrator rights adds the shield to it and to Publish. |
| Numeric up-down with thousands separators | Text input: Copies, with the Group digits option |
| Rich edit link detection and OnLinkClick | Find and replace: the proof's web address is a link while Detect links is on, and clicking it shows the address and its character range. |
| List box HorizontalExtent | Lists: Scroll long titles gives the book list a horizontal scroll bar for its long titles. |
| Grid header clicks with OnFixedCellClick | Grids: with Click headers to sort on, a column header sorts the schedule and a second click reverses it, the corner restores week order, and a day selects its row. |
| Mouse wheel scrolling | Tree view: the project folders run several screens long. Grids: the capacity chart covers sixteen teams over four weeks and scrolls both ways. Value list editor: the export profile holds 34 settings. The wheel scrolls each by rows. |
| Standalone editors | Standalone editors: a booking form of the editors that the data grid and the property grid use in their cells (text, buttoned and masked edits, check box, radio buttons, color box, combo box, date picker, numeric up-down, number box, check combo, lookup combo and popup memo). Each editor logs its own change event, and the booking summary below the form follows every change. A typed name stays a draft that GetEditText reads. Read-only fields locks the text fields and the popup editors (their lists and the note still open for reading), Show the cue texts empties the name and e-mail to show their TextHint, Disable the editors switches Enabled, and Wide drop-down lists sets DropDownWidth on the lists and popups. |
| Property grid with its own rows | Property inspector: an employee profile supplied with SetRows in the categories Contact, Office, Appearance, Schedule and Files. It shows text with cue text, a read-only employee ID, check boxes, sliders for the floor, the name size and the core hours, toggle buttons for the name style (bold, italic and underline icons through Glyph) and the working days, action buttons (Print and Reset style) handled in OnButtonClick, a badge color list with swatches, an expandable address, a start date that opens the date editor within its CivilLimits, a home folder typed in place or chosen through its browse button (Path Folder), and a signature that opens the string list editor. The grid's Images list gives each category heading a picture through CategoryImageIndex and marks some rows through ImageIndex, and every row keeps the image slot so the captions line up. The page changes rows through GetRows and UpdateRow. A badge preview beside the grid follows every accepted value, and OnAccepted logs it. Sort alphabetically, Show categories and Read-only profile change the view and the rows, and Filter properties shows only the rows whose names contain the words, with ! to exclude and commas for alternatives. |
| Color and popup pickers | Color and choice pickers: a paint order in two columns. A color box picks the wall (System wall colors, Offer custom colors with its Custom… entry, Extended wall colors), a color list of the shop’s own CustomColors the woodwork (Standard woodwork colors adds the named ones), and a color grid the stencil frieze, left button or F for the dots and right button or B for the ground (Frieze palette in one row). A lookup combo box picks the finish from a small table by its code (Show finish codes switches ListFieldIndex), a check combo box with a disabled item what else gets painted, and a popup memo the notes for the painter. Each OnChange shows the value as text below its control, logs it and updates the one-line estimate. Typing a class name such as ColorBox in the page search lists every page that uses it. |
| Page change veto with OnPageChanging, and hidden tabs with TabVisible | Pages and tabs: with Confirm leaving a draft on, an added draft stays open until its Draft saved box is checked. Hide the second tab removes the History header and keeps its page. |
| Collapsed ribbon groups and a minimized ribbon | Ribbon: Narrow publishing desk opens the desk narrower, so the Draft and Page setup groups collapse into buttons that open them by click or KeyTip. Minimize the ribbon (or Ctrl+F1, or Minimize ribbon on the View page) keeps only the tabs, and a tab opens its page until a command runs, Escape is pressed or the user clicks elsewhere. |
| Classic file dialog OnIncludeItem | File, font and color dialogs: Choose a proof lists only folders and files whose names contain "proof". |
| File open dialog AllowMultiSelect, PickFolders and Files | File, font and color dialogs: Select several items and Choose folders change Choose file, and the result lists every chosen file or folder. |
| Task dialog FooterIcon | Task dialogs: Upload failed shows an information icon beside its footer. |
| File list FileType | File and folder lists: Show hidden files, Show system files, Show folders and Only read-only files pick the attributes the proof folder lists. |
| File list ShowGlyphs | File and folder lists: the file list shows an icon beside each file, the application icon for programs and the document icon for other files, and Show file icons switches them off. Folder rows always show folder icons. |
| Path edit PathKind, AutoCompleteMode and ReadOnly | File and folder lists: Folder path suggests and picks folders and opens an existing one in the lists, and File path suggests and picks files. Path suggestions switches between a list, completing the text, both or neither, and Read-only paths turns off typing, suggestions and the picker. The log says whether each path exists. |
| Clips per display scale (OnDpiChanged) | Animation and activity: the press run is stored as four AVI resources drawn for 100, 125, 150 and 200 percent. The page shows the widest one that fits the control at the window's scale, and OnDpiChanged swaps the clip when the window moves to a monitor with another scale. |
| Media player capabilities and track queries | Media player: the clip lists what its device can do and shows the track length and position. Count in frames switches the time format, and Rewind before playing sets AutoRewind. |
| OLE container CanPaste, Paste and Paste Special | Embedded documents: Paste and Paste Special are enabled while the clipboard holds an object the sheet can embed. Show the object as an icon switches Iconic. |
| Browser history with CanGoBack, CanGoForward and OnHistoryChanged | WebView: the proof's section links add history entries, and Back and Forward are enabled while there is history in that direction. |
| Idle timer FireOnIdle | Timers and idle: Index the archive indexes the archive pages in small chunks whenever the Gallery is idle and pauses while the user works. |
| Shortcuts in hints (HintShortCuts) | Action menus: the toolbar hints show the command's shortcut while Shortcuts in hints is on. |
| Vertical toolbar (Align Left and Right) | Toolbars and control bars: the line tools beside the draft are a toolbar aligned to the side, so its buttons stack one per row. They indent, outdent and move the line that holds the caret, and Line tools on the right moves the bar to the other side. The Gallery toolbar fills the top bar beside the menu bar with Align Client. |
| Tray icon OnAnimate | Tray icon and notifications: Upload proofs animates the icon and counts each proof in OnAnimate until twelve are uploaded. |
| Data modules (TDataModule) | Data modules: the module SharedImages owns an image list with three flags, a color dialog, an action list and a context menu. The tree and the list on the page and the priority guide, a second form, show the flags of that one image list and open the same context menu. The buttons and check boxes of both windows and the menu items are linked to three shared actions, whose handlers are in the module class. Urgent color replaces one picture, Original color restores it and is enabled only while the color differs, and Larger flags changes the display size, and every control follows at once. The log names the window in which the user chose the action, which the module finds through ActionComponent and PopupComponent. The Gallery loads the module at startup, before its main window and the pages. |
| Taskbar button progress and overlay icon (TTaskbar) | Taskbar button: the states None, Indeterminate, Normal, Error and Paused and the value set ProgressState and ProgressValue on the Gallery’s own taskbar button. An icon from the page’s image list becomes the OverlayIcon, with an editable OverlayHint for screen readers. Run an export counts to 100, waits while the state is not Normal, and ends with the Done icon. Leaving the page clears the button. |
| Gesture export and import | Gestures: Share my gestures exports the recorded gestures to the studio library, and Add studio gestures imports the library's gestures into My gestures. |
| Edit TextHint, CharCase and MaxLength, buttoned edit, IP address FilledFieldCount | Text input: Send notes to shows an e-mail address cue, keeps lower case and limits its length. Its To button opens the contacts menu and its right button clears it. Read-only fields locks the field and disables both buttons. Proof server reports how many of its four fields are filled. |
| Combo box DropDownWidth and MaxLength | Lists: Widen the Ship to list opens a list wider than the field. Ship to accepts at most 40 characters. |
| Drag and drop: AllowDrop, OnDragEnter, OnDragLeave, OnDragDrop, OnStartDrag, OnEndDrag | Drag and drop: the file list takes files and folders from Explorer and shows their names and folders, and the text field takes text from another program. Both accept with Effect Copy and refuse other data. The task lists use DragMode Automatic, so a task can be dragged to the other list, which accepts it with Effect Move. Current drag shows what is offered, whether the control under the pointer accepts it, and the last result. Escape cancels a task drag. Turn AllowDrop off makes all four controls ignore drags. |
| List view row drag and drop, disabled items | List view: the packing list drags rows between Available, grouped by category, and the ordered suitcase. Both lists use ItemDragMode Automatic and AllowDrop. In the suitcase (DropMode Insert), OnDragOver refuses the place above the pinned Passport and tickets row and OnDragDrop reorders or packs the rows. Available (DropMode Whole) takes rows as a whole and puts them back in their category. Both lists accept only each other's rows, so dropped files are refused. Escape cancels a drag. The passport and the hiking boots are stored with Enabled false: they show gray, Down skips them and a click does not select them. |
| List view SmallIcon and List styles, label editing in a virtual list | List view: Document view switches between the four styles. Rename records lets F2 rename a record in the virtual report, and an empty name is rejected. |
| Data grid with a virtual row source | Million rows: hourly readings of twelve weather stations are computed when the grid asks for them, with the sky as an image from the grid's Images, the warmth as a color swatch and the humidity as a progress bar. Readings switches between 10,000, 100,000 and 1,000,000 rows, Jump selects a reading and scrolls it to the top, and the page shows the last repaint and jump time and the private memory of the Gallery. The Station column shows an airport, city, coast or mountain icon through its ImageField. SearchColumn points type-to-find at the station names, so typing Kö finds the next reading from Köln/Bonn, and Enter or a double-click raises OnRowActivate, which logs the reading. A click on the # or Time heading is handled in OnColumnClick: the source reverses its own order at once instead of the grid sorting a million rows, SetSortIndicator marks the order, and the selected reading stays selected by its row ID. |
| Data grid columns, typed values and selection | Columns and types: three days of departures. Drag a heading to move it or its right edge to resize it. Freeze flight and tail keeps the first two columns in place, and a stronger line marks their edge while the other columns scroll behind them. Lock frozen columns sets LockFrozenColumns, so Flight and Tail can no longer be dragged or dropped on, while the other headings still move. Columns shown hides and shows columns, Taller rows for long delays sets row heights, and the selection is cells, whole rows, or several ranges with Ctrl+click. The source hands over dates, times, integers and currency amounts, and each column's Kind and Format decide how the grid shows and aligns them: Fares with cents switches C0 and C2, and the date radios pick weekday and month, ISO 8601 or the regional settings. A cancelled flight has empty values and blank cells. Tail shows an image from the grid's Images, Boarding a progress bar that a TTimer advances with UpdateCellValue while Live boarding is on, and Book a button whose OnCellClick books the flight or refuses a cancelled one. Selecting a flight logs its typed values. A right-click on a heading, or Shift+F10 on a heading, opens a TContextMenu of all columns from OnColumnRightClick, and OnColumnResized logs each finished resize. HeaderTabStop is stored on, so Tab moves from the rows to the headings, Left and Right pick one, Enter sorts by it and Shift+Tab returns. Headings in the tab order switches it. Select long delays selects every flight 45 minutes or more late with SetSelectedRows and SetFocusedRow. LabelTips is on by default, so a clipped caption or cell shows its full text on hover. The hint under the board lists the keyboard: with several ranges, Ctrl+A selects every flight, Ctrl+arrow keys move the current cell without changing the selection, Ctrl+Space adds or removes the current flight, and Ctrl+Numpad Plus fits the columns. Ctrl+C or Ctrl+Insert copies the selection as tab-separated text, and the page reads the clipboard back in OnKeyUp to log the copied rows and columns. Copy with headings switches ClipboardCopy between Cells and CellsWithHeadings. |
| Data grid sorting, filtering and search | Sort, filter and search: 3,000 lots of nursery stock with a plant picture, the flower color as a swatch, the stock level as a progress bar and an Organic check box. A heading click sorts and a second click reverses, Shift+click adds another key and Ctrl+click clears the sort. OnSortCompare sorts beds naturally (A9 before A10) until Sort beds as plain text is on, Type, price sets two keys with SetSortKeys, Lot order clears them, and OnSortChange logs where the selected lot moved. The grid stores AllowFiltering, with the Lot and Height columns opted out through AllowFilter. The arrow in a heading, or Alt+Down on the current column, opens a list of the column's values with a search field, Select all, OK, Clear filter and Cancel, and OnFilterChange logs the filtered columns. The Price arrow opens the page's own menu of price ranges instead: OnHeaderButtonClick sets Allow to false and pops up the menu, and each range sets a Less, Between or Greater condition with SetColumnCondition. A Contains condition follows the common name while typing and a Between condition the two height fields. Only plants in stock adds an application predicate with SetRowFilter, Shade house calls SetColumnFilter, and Clear filters removes the column filters. The search box finds text in the displayed cells with FindCell, Enter and Find next search forward, Find previous backward, and Whole cell and Match case refine the match. |
| Data grid tree rows and row heights | Tree rows and heights: a star catalog of constellations, their bright stars, the known planets and two candidate moons, supplied through TDataGridHierarchy, with the star color as a swatch and a picture of each kind of body in the tree, before the name. Pictures in the Name column switches the ImageField of that column on and off, and Draw tree lines switches TreeLines; both are on at the start. A branch loads when the grid first asks for its children and the log names each loaded branch. The glyph, a double-click, Right and Left, and the keypad plus, minus and multiply keys open and close branches, Expand all and Collapse all act on the whole tree, and Reload the catalog starts over. A heading click sorts each list of siblings on its own, Planets only keeps each planet with its star and constellation, and Tree in the Kind column moves the tree. OnExpanded and OnCollapsed log each branch, and Keep moons closed refuses planets in OnExpanding before their moons load, also during Expand all. The Notes column wraps, so each row is as tall as its note: Wrap notes switches WordWrap, Drag row edges switches AllowRowResize, Roomy constellation rows adds height in OnMeasureRow, and Double, Automatic and Reset all heights use SetRowHeight and ResetRowHeight. SmoothScroll is stored as Both, so the wheel and the scroll bars move by pixels on both axes and a tall row can be read part by part (Horizontal or Vertical limit it to one axis). Smooth scrolling switches back to whole rows. |
| Data grid editing, footer and new rows | Editing and totals: the registrations of a conference. The source is the grid's writer. Name uses the text editor, Ticket a drop-down list, Arrival the date picker, Nights a numeric up-down, Workshops a check combo, Notes a popup memo and Sponsor a lookup combo, and Badge and Fee are read-only. Paid is a check box, Discount a slider and Experience five stars that take a click, Space or the arrow keys directly, and Contact is a link whose OnCellClick logs an e-mail. OnBeginEdit fills the reused editors and refuses a new ticket for a paid registration, Lock speaker rows makes the writer's CanEdit refuse those rows, OnValidateEdit refuses an arrival outside the hotel dates, the writer refuses an empty name, and OnEndEdit logs each change and rereads the fee with UpdateCellValue. The footer shows the registration count and the paid, fee and hotel night totals, follows every edit and filter (Unpaid only, the heading filters), and the Fee footer radios switch between total, average and largest. Register walk-ins lets the blank last row add a registration through GetNewRowId, Row indicator adds the indicator strip, and the line options and Alternating rows choose the separators and stripes. |
| Data grid cell appearance, cell states and merged cells | Cell appearance: a train timetable. OnCellStyle colors delays, cancellations and changed platforms in both color modes, OnDrawCell draws the train badges (Draw train badges), the stored Train column is not selectable, OnCellState empties the stations a train skips and disables a cancelled train except its status, so clicks and arrow keys pass over them, Vertical station names turns the station headings upright, and OnCellSpan merges each note across the row so that it selects and edits (F2) as one cell. Delay by 5 minutes and Cancel the train change the selected train, Late trains only filters, and the source sort order keeps each note below its train. SmoothScroll is stored as Both, so the timetable scrolls by pixels below its tall heading. Smooth scrolling switches back to whole rows. |
| Data grid stored rows | Stored rows: a league table whose 18 clubs are stored in the form as the grid's Rows (TDataGridRows), club colors included, which the Colors column shows as swatches. OnDrawCell draws the last five results as green, gray and red dots while Form as colored dots is on. F2 edits a result and the page writes played and points back to the stored record, Rank by points and the heading clicks sort the view while the stored order stays alphabetical, Unbeaten in the last five filters the stored records, Add a club and Remove the club change the stored records from code, and Reset from the form assigns the loaded Rows again. |

## Stock control coverage

Each row lists the components in the example area, including relevant nonvisual collaborators. The shared page template uses `TFrame`, `TLabel`, `TLinkLabel`, `TGroupBox`, `TPageControl`, `TTabSheet`, `TPanel`, `TCheckBox` and read-only `TRichEdit` source views. The shell uses `TForm`, `TActionMainMenuBar`, `TToolBar`, `TStatusBar`, `TNotebook` with `TPage` children, `TSearchBox`, `TTreeView`, `TListView` and docked panels.

| Category | Page | Components |
| --- | --- | --- |
| Common Controls | [Buttons and toggles](pages/Buttons.dclForm) | `TBitBtn`, `TButton`, `TCheckBox`, `TImageList`, `TMenuItem`, `TPanel`, `TContextMenu`, `TRadioButton`, `TSpeedButton`, `TLabel`, `TToggleBox` |
| Common Controls | [Text input](pages/TextInput.dclForm) | `TButtonedEdit`, `TContextMenu`, `THotKey`, `TIPAddress`, `TLabeledEdit`, `TMaskEdit`, `TMenuItem`, `TNumberBox`, `TSearchBox`, `TNumericUpDown`, `TLabel`, `TTextEdit` |
| Common Controls | [Lists and combos](pages/Lists.dclForm) | `TComboBox`, `TComboBoxEx`, `TImageList`, `TListBox`, `TLabel` |
| Common Controls | [Color and choice pickers](pages/Pickers.dclForm) | `TCheckBox`, `TCheckComboBox`, `TColorBox`, `TColorGrid`, `TColorListBox`, `TLabel`, `TLookupComboBox`, `TPopupMemoEdit` |
| Common Controls | [Date and time](pages/DateTime.dclForm) | `TDateTimePicker`, `TMonthCalendar`, `TLabel` |
| Common Controls | [Ranges](pages/Ranges.dclForm) | `TProgressBar`, `TScrollBar`, `TLabel`, `TTextEdit`, `TTrackBar`, `TUpDown` |
| Common Controls | [Labels and links](pages/LabelsLinks.dclForm) | `TLinkLabel`, `TLabel`, `TTextEdit` |
| Common Controls | [Hints and balloon hints](pages/Hints.dclForm) | `TBalloonHint`, `TButton`, `TLabel`, `TTextEdit` |
| Common Controls | [Drag and drop](pages/DragDrop.dclForm) | `TLabel`, `TListBox`, `TListView`, `TTextEdit` |
| Containers | [Panels and splitters](pages/Panels.dclForm) | `TPanel`, `TListBox`, `TSplitter`, `TLabel` |
| Containers | [Split container](pages/SplitContainer.dclForm) | `TImageList`, `TLabel`, `TListView`, `TPanel`, `TProgressBar`, `TRadioButton`, `TSplitContainer`, `TStatusBar`, `TTimer`, `TToolBar`, `TToolBarButton`, `TTreeNode`, `TTreeView` |
| Containers | [Pages and tabs](pages/PagesTabs.dclForm) | `TButton`, `TImageList`, `TPageControl`, `TPanel`, `TListBox`, `TLabel`, `TTabControl`, `TTabSheet` |
| Containers | [Layout panels](pages/Layouts.dclForm) | `TButton`, `TCard`, `TCardPanel`, `TFlowPanel`, `TGridPanel`, `TRelativePanel`, `TStackPanel`, `TLabel` |
| Containers | [Scroll box](pages/ScrollBoxes.dclForm) | `TButton`, `TCheckBox`, `TContextMenu`, `TLabel`, `TMenuItem`, `TScrollBox` |
| Containers | [Frames](pages/Frames.dclForm) | `TButton`, `TFrame`, `TLabel`, `TTextEdit` |
| Containers | [Group and category panels](pages/Groups.dclForm) | `TCategoryPanel`, `TCategoryPanelGroup`, `TCheckBox`, `TGroupBox` |
| Data & Grids | [List view](pages/ListViews.dclForm) | `TButton`, `TCheckBox`, `TImageList`, `TListView`, `TLabel` |
| Data & Grids | [Tree view](pages/TreeViews.dclForm) | `TCheckBox`, `TImageList`, `TTreeNode`, `TTreeView` |
| Data & Grids | [String grid and draw grid](pages/Grids.dclForm) | `TDrawGrid`, `TLabel`, `TStringGrid` |
| Data & Grids | [Standalone editors](pages/Editors.dclForm) | `TButtonedEdit`, `TCheckBox`, `TCheckComboBox`, `TColorBox`, `TComboBox`, `TDateTimePicker`, `TLabel`, `TLookupComboBox`, `TMaskEdit`, `TNumberBox`, `TNumericUpDown`, `TPopupMemoEdit`, `TRadioButton`, `TTextEdit` |
| Data & Grids | [Property inspector](pages/PropertyGrid.dclForm) | `TCheckBox`, `TLabel`, `TPanel`, `TPropertyGrid`, `TSearchBox` |
| Data & Grids | [Value list editor](pages/ValueEditor.dclForm) | `TValueListEditor` |
| Data grid | [Million rows](pages/DataGridRows.dclForm) | `TButton`, `TCheckBox`, `TDataGrid`, `TImageList`, `TLabel`, `TNumericUpDown`, `TRadioButton`, `TTimer` |
| Data grid | [Columns and types](pages/DataGridColumns.dclForm) | `TButton`, `TCheckBox`, `TCheckListBox`, `TContextMenu`, `TDataGrid`, `TImageList`, `TLabel`, `TMenuItem`, `TRadioButton`, `TTimer` |
| Data grid | [Sort, filter and search](pages/DataGridFilter.dclForm) | `TButton`, `TCheckBox`, `TContextMenu`, `TDataGrid`, `TImageList`, `TLabel`, `TMenuItem`, `TNumericUpDown`, `TSearchBox`, `TTextEdit` |
| Data grid | [Tree rows and heights](pages/DataGridTree.dclForm) | `TButton`, `TCheckBox`, `TDataGrid`, `TImageList`, `TLabel` |
| Data grid | [Editing and totals](pages/DataGridEditing.dclForm) | `TButton`, `TCheckBox`, `TDataGrid`, `TLabel`, `TRadioButton` |
| Data grid | [Cell appearance](pages/DataGridAppearance.dclForm) | `TButton`, `TCheckBox`, `TDataGrid`, `TLabel` |
| Data grid | [Stored rows](pages/DataGridStored.dclForm) | `TButton`, `TCheckBox`, `TDataGrid`, `TLabel` |
| Menus & Toolbars | [Main and popup menus](pages/NativeMenus.dclForm) | `TAction`, `TActionList`, `TButton`, `TCoolBar`, `TImageList`, `TMainMenu`, `TMenuItem`, `TContextMenu`, `TLabel`, `TStatusBar`, `TToolBar`, `TTrackBar` |
| Menus & Toolbars | [Action menus](pages/ActionMenus.dclForm) | `TActionMainMenuBar`, `TActionManager`, `TActionToolBar`, `TButton`, `TFlatLightColorMap`, `TPopupActionBar`, `TLabel`, `TTwilightColorMap` |
| Menus & Toolbars | [Toolbars and control bars](pages/Toolbars.dclForm) | `TControlBar`, `TCoolBand`, `TCoolBar`, `TSearchBox`, `TLabel`, `TTextEdit`, `TToolBar` |
| Menus & Toolbars | [Ribbon](pages/Ribbon.dclForm) | `TActionManager`, `TPanel`, `TRibbon`, `TRibbonGroup`, `TRibbonPage`, `TRibbonApplicationMenuBar`, `TRibbonQuickAccessToolbar`, `TRibbonComboBox`, `TStatusBar`, `TTextEdit` |
| Dialogs | [Task dialogs](pages/TaskDialogs.dclForm) | `TApplication`, `TButton`, `TGridPanel`, `TLabel`, `TPanel`, `TTaskDialog` |
| Dialogs | [File, font and color dialogs](pages/CommonDialogs.dclForm) | `TButton`, `TCheckBox`, `TColorDialog`, `TFileOpenDialog`, `TFileSaveDialog`, `TFontDialog`, `TLabel`, `TOpenDialog` |
| Dialogs | [File and folder lists](pages/FileLists.dclForm) | `TCheckBox`, `TComboBox`, `TDirectoryListBox`, `TFileListBox`, `TFilterComboBox`, `TLabel`, `TPathEdit`, `TTextEdit` |
| Dialogs | [Print and page setup](pages/Printing.dclForm) | `TButton`, `TPageSetupDialog`, `TPrintDialog`, `TPrinterSetupDialog`, `TLabel` |
| Dialogs | [Find and replace](pages/FindReplace.dclForm) | `TButton`, `TFindDialog`, `TReplaceDialog`, `TRichEdit`, `TLabel` |
| Graphics | [Shapes and images](pages/Images.dclForm) | `TButton`, `TImage`, `TImageList`, `TShape`, `TLabel` |
| Graphics | [Paint box](pages/Painting.dclForm) | `TButton`, `TPaintBox`, `TLabel` |
| Graphics | [Trend graph](pages/Trends.dclForm) | `TButton`, `TComboBox`, `TShape`, `TLabel`, `TTimer`, `TTrackBar`, `TTrendGraph` |
| Graphics | [Animation and activity](pages/Animation.dclForm) | `TActivityIndicator`, `TAnimate`, `TButton`, `TLabel` |
| Graphics | [Media player](pages/MediaPlayer.dclForm) | `TCheckBox`, `TLabel`, `TMediaPlayer`, `TTimer` |
| Windows | [Windows and forms](pages/WindowsForms.dclForm) | `TActionMainMenuBar`, `TActionManager`, `TBitBtn`, `TCheckBox`, `TCheckListBox`, `TComboBox`, `TForm`, `TGridPanel`, `TImageList`, `TLabel`, `TMainMenu`, `TPanel`, `TProgressBar`, `TRadioButton`, `TStatusBar`, `TTextEdit`, `TTimer`, `TToolBar`, `TTrackBar` |
| Windows | [Data modules](pages/DataModules.dclForm), with [SharedImages](pages/SharedImages.dclForm) and [PriorityGuide](pages/PriorityGuide.dclForm) | `TAction`, `TActionList`, `TButton`, `TCheckBox`, `TColorDialog`, `TContextMenu`, `TDataModule`, `TForm`, `TImageList`, `TLabel`, `TListView`, `TMenuItem`, `TTreeNode`, `TTreeView` |
| System | [Timers and idle](pages/Timers.dclForm) | `TButton`, `TIdleTimer`, `TProgressBar`, `TShape`, `TLabel`, `TTimer` |
| System | [UI dispatcher](pages/Dispatch.dclForm) | `TButton`, `TListView`, `TProgressBar`, `TLabel` |
| System | [Tray icon and notifications](pages/Tray.dclForm) | `TButton`, `TShape`, `TLabel`, `TTextEdit`, `TTrayIcon` |
| System | [Taskbar button](pages/Taskbar.dclForm) | `TButton`, `TComboBoxEx`, `TImageList`, `TLabel`, `TRadioButton`, `TTaskbar`, `TTextEdit`, `TTimer`, `TTrackBar` |
| System | [Embedded documents](pages/OleDocument.dclForm) | `TButton`, `TCheckBox`, `TLabel`, `TOleContainer`, `TTimer` |
| Docking | [Dock sites](pages/Docking.dclForm) | `TButton`, `TPanel`, `TListBox`, `TShape`, `TTextEdit` |
| Touch & Gestures | [Gestures](pages/Gestures.dclForm) | `TGestureListView`, `TGestureManager`, `TGesturePreview`, `TGestureRecorder` |
| Touch & Gestures | [Touch keyboard](pages/Keyboard.dclForm) | `TLabel`, `TNumericUpDown`, `TTextEdit`, `TTouchKeyboard` |
| Internet | [WebView](pages/Web.dclForm) | `TButton`, `TEdgeBrowser`, `TLabel` |
| App samples | [App samples](pages/AppSamples.dclForm) | `TButton` |
| App samples | [Text editor](showcases/StudioEditor.dclForm) | `TActionMainMenuBar`, `TFileOpenDialog`, `TFileSaveDialog`, `TFindDialog`, `TFontDialog`, `TReplaceDialog`, `TRichEdit`, `TStatusBar`, `TToolBar` |
| App samples | [Live dashboard](showcases/PressDashboard.dclForm) | `TListView`, `TLabel`, `TProgressBar`, `TTrendGraph` |
| App samples | [Settings dialog](showcases/StudioSettings.dclForm) | `TButton`, `TCheckBox`, `TGroupBox`, `TPageControl`, `TPanel`, `TLabel`, `TTabSheet`, `TTextEdit` |
| App samples | [File browser](showcases/FileExplorer.dclForm) | `TDirectoryOutline`, `TListView`, `TSplitter`, `TStatusBar` |
| App samples | [Docking layout](showcases/DockWorkspace.dclForm) | `TPanel`, `TRichEdit`, `TListBox`, `TStatusBar`, `TToolBar`, `TValueListEditor` |

### Stock visual classes without a separate example

| Classes | Reason |
| --- | --- |
| `TButtonGroup`, `TCategoryButtons`, `TCheckGroup`, `TRadioGroup`, `TToggleSwitch` | Buttons and toggles covers individual push, image, speed, check, radio and toggle buttons. It does not demonstrate the grouped or switch variants. |
| `TDomainUpDown`, `TSpinButton` | Text input uses a labelled edit, mask, number box, numeric up-down, buttoned edit, hot key and search box. The alternate spinners have no dedicated interaction. |
| `TCalendar`, `TCalendarPicker`, `TCalendarView`, `TDatePicker`, `TTimePicker` | Date and time demonstrates a date-time picker and month calendar. It omits the legacy calendar and alternate date/time presentations. |
| `TPageScroller`, `TDockTabSet`, `TTabSet`, `TTabbedNotebook`, `TSplitView` | The Gallery uses control and cool bars, a tab control, page control, notebook and managed dock sites for tool bands, tabs, pages and split views. These alternate containers and strips have no separate example. |
| `TDriveComboBox`, `TOutline` | File and folder lists links folder, file and filter lists for one sample folder, and the file browser combines a directory outline with an owner-data details list. The drive selector and the generic outline have no separate example. |
| `THeader`, `THeaderControl`, `TBevel` | Column headers belong to the sample report lists, and panel bevels and group boxes provide boundaries. Standalone headers and bevel controls are omitted. |
| `TRibbonSpinEdit` | The publishing ribbon uses an edition combo box for its embedded editor. Numeric input appears on the Ranges page. |
| `TWebBrowser` | WebView uses the Edge host. The legacy browser has no separate example. |

Abstract and infrastructure classes have no standalone visual example. Collection children such as tree nodes, toolbar items, pages and ribbon groups appear through their owners. See the [list of all components](../../docs/designer-component-coverage.md).
