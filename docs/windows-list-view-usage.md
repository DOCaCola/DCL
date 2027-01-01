# List views

`TListView` (`dcl/windows_list_view.hpp`) shows items as a report with columns, as icons, or as a simple list. For editing in cells, typed values, sorting and tree rows, use the [data grid](data-grid.md).

```cpp
const Dcl::TListViewColumn Columns[] = { { L"Name", 180 }, { L"Size", 80, Dcl::THeaderAlignment::Right }, { L"Type" } };
const Dcl::TListViewItem Items[] = {
	{ .Key = "readme", .Text = L"readme.md", .SubItems = { L"4 KB", L"Text" } },
	{ .Key = "logo", .Text = L"logo.png", .SubItems = { L"62 KB", L"Image" } },
};
List.SetData(Dcl::TListColumnCollection(Columns), Dcl::TListItemCollection(Items), {});
```

## Styles

- `Report` (default) shows columns with headings. `ShowColumnHeaders` hides the headings.
- `Icon` shows large images. `IconSpacing` sets the distance in logical units.
- `SmallIcon` shows small images with the text beside them.
- `List` fills columns from top to bottom. The first column's width is used for all of them.

Only `Report` shows the cells after the first column. Changing the style keeps the data, the selection and the closed groups.

## Columns, items and groups

`SetColumns`, `SetItems` and `SetGroups` replace one collection, and `SetData` replaces all three together. The collections are values that do not change, so build a new one to change a row.

Each item has a `Key`, a text that is not empty and appears only once. The key identifies the row when you sort, filter or replace items, so the selection stays with it. Form files store keys of up to 256 bytes.

- `Text` is the first cell and `SubItems` are the others. Missing cells are empty. An item cannot have more cells than columns.
- `GroupKey` puts the item into the group with that key.
- `ImageIndex` selects the image in both `SmallImages` and `LargeImages`.
- `Annotation` is a second text after the label in a report.
- `Enabled` (default true). A disabled item is gray and cannot be selected, focused, edited, activated or dragged. The keyboard skips it. Selecting it from code throws `std::logic_error`.

A column has a `Text`, a `Width` in logical units, an `Alignment` and a `SortIndicator`. The width -1 fills the remaining space and is allowed for one column.

A group has a `Text` and can be closed by the user unless `Collapsible` is false. `GetGroupCollapsed(Key)` and `SetGroupCollapsed(Key, Value)` read and change it.

Put several changes between `BeginUpdate()` and `EndUpdate()` to redraw once.

## Selection

`GetSelectedKey()` and `GetFocusedKey()` return the selected and the focused item, or an empty text. `SetSelectedKey` selects and focuses an item. `GetConfiguredSelectedKey()` and `GetConfiguredFocusedKey()` return the start values the form stores.

With `MultiSelect` (default false), use `GetCurrentSelection()` and `SetCurrentSelection()`. A `TListViewSelection` holds the selected `Keys` in row order, the `PrimaryKey` and the `FocusedKey`. The form does not store a multiple selection.

`GetSelectedRows()`, `SetSelectedRows()`, `GetFocusedRow()` and `EnsureVisible(Row)` do the same with zero-based row numbers. A focused row of -1 means none.

`OnSelectionChange` runs once after the user has finished a selection. In the handler, `GetSelectionChangeContext()` tells whether the mouse or the keyboard was used and whether Ctrl or Shift was down. `OnRowSelectionChange` reports the first and last changed row. Selecting from code raises no events.

`HideSelection` hides the selection while the list does not have the focus.

## Other events

- `OnActivate` runs on Enter or a double click. `GetActivatedKey()` and `GetActivatedRow()` return the item.
- `OnBackgroundClick` runs when the user clicks an empty area.
- `OnItemChecked` reports the row and its new state. Set `CheckBoxes`, then use `GetItemChecked` and `SetItemChecked`.
- `GetContextRow()` returns the row for a context menu inside the menu's `OnOpening`, or -1 for the background.

## Editing labels

Set `ReadOnly` to false (default true) to let the user rename the first cell with F2. `BeginLabelEdit(Row)` or `BeginLabelEdit(Key)` starts the edit from code, and `EndLabelEdit(Cancel)` ends it. Enter accepts and Escape cancels.

```cpp
List.ReadOnly = false;
List.GetOnEdited().BindRuntime(Form,
	[](Dcl::TComponent&, Dcl::TListLabelEdit& Edit)
	{
		Edit.Allow = !Edit.Text.empty();
	});
```

`OnEditing` runs before the edit and can prevent it. `OnEdited` runs with the new text, which you can change or refuse. It does not run when the user cancels.

## Column headings

- `OnColumnClick` and `OnColumnRightClick` report the column number. The list does not sort by itself. Sort your items, set them again and set the `SortIndicator`.
- `AllowColumnReorder` lets the user drag headings. `OnColumnReordering` can refuse with `Cancel`, and `OnColumnDragged` runs afterwards. `GetColumnOrder()` and `SetColumnOrder()` save and restore the order. Column numbers in all other calls stay the same.
- `OnColumnWidthChanged` reports the column and its new width after the user has changed it.
- `GetColumnWidth` and `SetColumnWidth` use logical units. `GetColumnPixelWidth` and `SetColumnPixelWidth` use pixels and need a visible list. Widths set from code raise no event.
- `HeaderTabStop` lets Tab reach the headings. Left and Right choose a heading, Enter or Space clicks it, and the menu key opens its context menu.

`GridLines` draws lines between the cells. `LabelTips` shows a cut-off label as a tip. `BorderStyle` is `Single` (default) or `None`.

## Large and live data

With `OwnerData` the list stores no items and asks for the visible cells.

```cpp
List.OwnerData = true;
List.GetOnData().BindRuntime(Form,
	[&](Dcl::TComponent&, Dcl::TListDataArgs& Cell)
	{
		const std::wstring& text = Log[Cell.Row].Cells[Cell.Column];
		if (!Cell.Text.empty())
			wcsncpy_s(Cell.Text.data(), Cell.Text.size(), text.c_str(), _TRUNCATE);
	});
List.SetItemCount(static_cast<int>(Log.size()));
```

`OnData` writes a text with a closing null character into `Text`, and the image of the first column into `ImageIndex`. Call `SetItemCount` when the number of rows changes, and `UpdateItems(First, Last)` or `UpdateAll()` when the content changes. `OnDataHint` announces the rows the list will need soon. `OnDataFind` runs when the user types to search. Set `Result` to the matching row.

Selection, focus and label editing work by row number, and `Key` is empty in the label events. In `OnEdited`, store the accepted text in your data. The form stores the columns and options.

## Report row drag and drop

`ItemDragMode` decides what a drag of a row does. With `Manual` (default), the list raises `OnItemDrag` and `GetDraggedKey()` returns the item. With `Automatic`, a report list drags its selected items.

Set `AllowDrop` on every list that receives rows, also on the source if rows can be reordered, and handle the [drag events](docking.md#receiving-data) there.

```cpp
List.ItemDragMode = Dcl::TListItemDragMode::Automatic;
List.AllowDrop = true;
List.GetOnDragOver().BindRuntime(Form,
	[&](Dcl::TComponent&, Dcl::TDragArgs& E)
	{
		E.Effect = E.Source == &List ? Dcl::TDragEffect::Move : Dcl::TDragEffect::None;
	});
List.GetOnDragDrop().BindRuntime(Form,
	[&](Dcl::TComponent&, Dcl::TDragArgs& E)
	{
		MoveRows(E.Data.GetKeys(), E.DropPosition.Index);
	});
```

`DropMode` decides what the list proposes in `DropPosition`.

- `Insert` (default) shows a line between two rows. `Index` is the position in display order before any rows are removed, and equals the number of rows after the last one. `Group` is the key of the group under the mouse. You can change `Index` within the group.
- `Whole` accepts the drop for the list as a whole.
- `None` proposes nothing.

Your `OnDragDrop` handler changes the data. When you move rows within one list, subtract the removed rows above the position. The list scrolls when the mouse is near its upper or lower edge.

## Editing lists in the designer

The inspector opens separate windows for the columns, items, groups and icon spacing. Applications can show the same windows with the [list data dialog](list-data-dialog.md). OK stores all changes as one undo step. When you delete a group that is in use, the window asks what happens to its items.

## Accessibility

A report appears as a table with headings and cells, and the other styles as a list. Rows can be selected, activated and scrolled into view. Selecting through an assistive program raises the usual events, and `GetSelectionChangeContext()` is empty then. See [accessibility values](accessibility-values.md).
