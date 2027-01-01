# Data grid

Place a **Data Grid** from **Data & Grids** on a form. For a small editable table, define **Columns** and [enter rows in the inspector](#stored-rows). For data that already belongs to the application, attach a source. The same columns, sorting, filters, selection and editors work with either choice.

| Task | Start here |
| --- | --- |
| Display application records | [Virtual source](#virtual-source) · [Types and formats](#typed-values-and-display-formats) · [Tree rows](#tree-rows) |
| Change the view | [Sorting](#sorting-and-row-identity) · [Filtering](#filtering) · [Find](#finding-text) · [Selection](#coordinates-and-selection) |
| Present values | [Appearance](#appearance) · [Merged regions](#merged-regions) · [Totals](#row-indicators-and-totals) · [Graphical columns](#graphical-columns) · [Row heights](#row-heights) |
| Change records | [Editing](#editing-a-cell) · [New records](#adding-a-record) · [Popup controls](#popup-controls) |

## Virtual source

This read-only source generates a million records on demand. Call `ShowStock(Grid)` with a grid on the form. The first field is a name and the second is a quantity. Click the quantity heading to sort. Enable `AllowFiltering` on the grid to use Alt+Down in that column.

```cpp
#include <dcl/windows_data_grid.hpp>
#include <array>
#include <memory>
#include <string>

class TStockSource final : public Dcl::TDataGridSource
{
public:
	int GetRowCount() const override
	{
		return 1'000'000;
	}

	std::uint64_t GetRowId(int Row) const override
	{
		return Row;
	}

	void GetValue(int Row, int Field, Dcl::TDataGridValue& Value) const override
	{
		if (Field == 0)
			Value.Text = L"Item " + std::to_wstring(Row + 1);
		else if (Field == 1)
			Value.Integer = Row % 100;
	}
};

void ShowStock(Dcl::TDataGrid& Grid)
{
	std::array<Dcl::TDataGridColumn, 2> Columns{};
	Columns[0].Caption = L"Item";
	Columns[0].Width = 160;
	Columns[1].Caption = L"Quantity";
	Columns[1].Kind = Dcl::TDataGridColumnKind::Integer;
	Grid.SetColumns(Dcl::TDataGridColumns(Columns));
	Grid.SetSource(std::make_shared<TStockSource>());
}
```

The grid holds a shared reference to the source. Its methods run synchronously on the UI thread, so keep data ready for a read. The grid reuses the value during painting. Assign the property that matches the column kind and keep no reference to the output argument. A request can come from an accessibility client, measurement, sorting or filtering even when a cell is offscreen.

Keep three kinds of coordinates separate.

| Address | Meaning | Example |
| --- | --- | --- |
| Display cell | Zero-based visible column and row in the current view | `Grid.GetCurrentCell()` returns a `TGridCoord` with `Col` and `Row`. |
| Source row and field | Inputs to `GetValue` and the writer | `Grid.GetSourceRow(Row)` resolves the display row. The column's `Field` identifies the value. |
| Row ID | Stable, unique 64-bit identity in this source | `Grid.GetRowId(Row)` resolves a display row. `Source.GetRowId(Index)` takes a source index. |

The example can use the source index as the ID because its records never move. For a mutable dataset, return a permanent record key. Reusing an index after deletion would make the grid follow a different record.

## Columns and rows

The designer's Columns editor stores records in display order. Width and minimum width use logical pixels at 96 DPI. Frozen columns form a leading block. When the scrolling columns move behind that block, a stronger vertical line marks its right edge from the header through the footer, even with grid lines off. Scrolling back to the left restores the ordinary column edge. Hidden columns keep their records and source fields. `Field` defaults to -1, meaning the record's original index. Moving a displayed column makes these implicit indices explicit so the data follows its heading. Drag a heading to move the column within its block. Drag its right edge to resize it.

`ColCount` counts visible columns. `GetColWidth`, `SetColWidth` and `MoveColumn(From, To)` use these visible indices. A width below `MinWidth` or a move across the frozen boundary raises `std::invalid_argument`. Moving a column commits an active editor first. A rejected edit stops the move. A completed user drag raises `OnColumnMoved` with the old and new positions. Programmatic moves are quiet.

Drag a heading to reorder columns. The insertion line follows the nearer edge of the heading under the pointer. The two edges of the original position and unavailable destinations show no line. Releasing there leaves the order unchanged. Escape or loss of mouse capture cancels the drag.

Set `LockFrozenColumns` to true to prevent users from reordering frozen columns. Scrolling columns can still move within their block. Frozen headings still support sorting, filtering, hints, resizing and double-click autosizing. The default is false, which allows dragging within either block. The lock leaves `MoveColumn` and `SetColumns` available to application code.

Double-click the right divider of a heading to fit the heading and the widest text in the visible rows. When a drag or double-click changes the width, `OnColumnResized` receives the visible column and its final width in logical pixels at 96 DPI. Calling `SetColWidth` or cancelling the drag with Escape is quiet. Bind `OnColumnRightClick` to open a heading-specific menu. It receives the visible column and a point in screen pixels. For a keyboard request the point is the lower left of the focused heading.

Set a column’s `Hint` in the Columns editor or in code to show a heading description below the pointer. The grid uses the application’s normal hint timing, wrapping and `ShowHint` setting. Set `Grid.HeaderHintWidth` to a positive width in logical pixels to change wrapping for every heading in the grid. It defaults to 400. For example, `Column.Hint = L"Price|Ticket price including tax"` shows “Price” in the tooltip and supplies “Ticket price including tax” to `Application.Hint` and the heading’s UI Automation help text. Without a separator both use the same text. A heading without a hint shows no tooltip, even when clipped.

`LabelTips` defaults to true and applies only to data cells. Pause the pointer over clipped text to see its full text in place. The grid measures the label on hover, accounting for an icon or tree indentation. Set `LabelTips` to false to suppress these tips.

Set `HeaderTabStop` to true to include headings in keyboard navigation. From a row, Tab focuses its heading without changing selection. Left and Right move between headings. Space and Enter activate the focused heading. Alt+Down opens its filter when enabled. Tab from a heading leaves the grid. Shift+Tab from the following control enters at the headings. Another Shift+Tab returns to the rows.

A right-click focuses the grid and selects the cell or row under the pointer before the context menu opens. If it is already part of a multiple selection, the selection stays intact. The grid inherits keyboard, focus and mouse events from `TCustomControl`.

`BackgroundColor` and `TextColor` apply to ordinary cells. Their defaults follow the window background and text colors in Light and the list colors in Dark.

Use `SetSource` to attach a source and `RefreshSource` after its row count or order changes. Source order uses no row map. `SetRowMap` copies a sequence of distinct source indices, which may omit rows or be empty. `ClearRowMap` restores source order. `GetSourceRow` and `GetRowId` take display indices. A new source selects the first cell when available. `SetColumns` preserves selection, the current cell and scroll position across formatting, caption and width changes. When the collection changes it matches visible columns by source field, in order of occurrence for repeated fields. Hidden and removed columns drop out of cell selections, sorts and filters. Changing the kind also clears that field’s sort and filter. Forms store the column definitions, stored records, image list reference, presentation and selection options, and event bindings. The application supplies any external source. The current cell, selection, sort keys, filters and scroll position belong to the running view.

`InvalidateCell({ Col, Row })` and `InvalidateRow(Row)` repaint only the visible intersection. Use zero-based display coordinates and row `-1` for the header. Neither call measures rows or rebuilds the view. After changing a source value, call `UpdateCellValue({ Col, Row })` for its data cell to notify accessibility clients and refresh the automatic height. For several changes, pass a span of display coordinates to `UpdateCellValues(cells)`. The grid validates all coordinates first, measures each affected automatic-height row at most once and sends one accessibility update for the batch. A height change also repaints the rows that move. Offscreen rows wait for measurement until needed. Explicit heights, sort order, filters and selection stay in place. Use `RefreshSource` to reapply sorting and filtering.

To put an icon beside a value, assign `Grid.Images` and set a text column's `ImageField` to an integer source field. For example, with `Field = 0` and `ImageField = 7`, the source supplies the caption in field 0 and a zero-based image index in field 7. The **Rows** editor includes field 7 even if it has no column of its own. A missing image leaves the icon space empty. The default `ImageField = -1` reserves no space.

At runtime, `Grid.NativeImages` accepts a borrowed `HIMAGELIST` for both `ImageField` and `Image` columns. The grid draws directly from that list at its own pixel size. Supply a new list when the DPI changes. Keep each list alive until you replace or clear it or destroy the grid. Assigning `nullptr` restores the stored `Images` reference.

The grid checks the current image count as it draws. After adding or replacing icons or changing an index, call `UpdateCellValues` for the affected cells, or `InvalidateCell` for a repaint only. Reassigning the same handle does nothing.

The icon follows the tree glyph and precedes the text. Clicking it hits the same cell. The text field supplies the accessible name, search text and sort value. Use the [Image presentation](#graphical-columns) for an image on its own.

## Working with large sources

A flat source in its original order with uniform heights requires no row index. Repainting and scrolling request visible values. Budget separately for these operations.

| Operation | Work to allow for |
| --- | --- |
| Sorting | The grid reads one value per included row per key for its own sort. The resulting flat map uses one 32-bit index per row. For a large numeric, date or time key, the default sort temporarily adds one 64-bit key and one 32-bit scratch index per row, plus a bit per row if there are nulls. Text and custom comparisons store the typed values instead. |
| Filtering and search | A filter can inspect every source record. A search can format the entire view. Filtering a tree can load children of closed branches. |
| Tree expansion | The display map includes visible nodes. Expanding everything can load the entire tree. |
| Wrapping and row resizing | The grid measures rows as needed and records height differences. A distant jump starts with an estimate for unseen rows. |
| Totals | Value aggregates read the contributing records when the view changes. Painting uses the cached results. |
| Keeping selection | The grid remembers selected row identities. During refresh, a flat lookup holds the tracked IDs and positions for selected rows, focus, anchor and height overrides. Checking a single unmoved ID needs no scan. Sparse selections can require a scan to detect repeated IDs. |
| Saving stored rows | Capturing a form builds a string representation of every stored value. Use an application source for data that lives outside the form. |

For a working example see the Gallery’s [Million rows source](../examples/gallery/pages/DataGridRows.cpp.inc). The [editing example](../examples/gallery/pages/DataGridEditing.cpp.inc) adds a writer and validation.

## Stored rows

For a small table, define the columns, then open **Rows** in the inspector. Use Add, Remove, Move up and Move down to edit the source order. Column headings identify the value types. Each distinct field has one entry, even when hidden or displayed by several columns. Repeated fields must agree on their type.

Call `CreateRows` to replace the current source with an editable `TDataGridRows`. The argument is the initial record count. Omit it to start with an empty table. For a grid with a text field 0 and an integer field 1, the first record can be filled like this.

```cpp
auto records = Grid.CreateRows(1);
Dcl::TDataGridValue value;
value.Text = L"Harbour";
records->SetValue(0, 0, value);
value.Integer = 28;
records->SetValue(0, 1, value);
Grid.RefreshSource();
```

`GetStoredRows()` returns the attached storage. Its `GetValue` and `SetValue` take a source row and a field number. Writing at `GetRowCount()` appends one record, with other fields initially null. Use `DeleteRow` to remove one record and `Clear` to remove them all. After a batch of direct changes call `RefreshSource` for changes to order or row count, and `UpdateCellValues` for values that changed in place. The grid handles refresh itself for edits through its cell editors. Sorting and filtering leave stored order intact. Deleting a record preserves the identities of the remaining records.

To remove several records, pass distinct **source** indices to `DeleteRows(indices)` in any order. They all refer to the table before the deletion. An invalid or repeated index leaves the table unchanged. Call `RefreshSource()` once afterwards.

```cpp
// For a table with at least 13 records.
const std::array indices{ 12, 3, 5 };
records->DeleteRows(indices);
Grid.RefreshSource();
```

Stored fields use packed arrays, a presence bit per cell and a UTF-16 buffer for each text field. Each record also has a 64-bit ID. Refreshing the view keeps spare storage for later appends. Call `records->Compact()` after a large deletion or a batch of text replacements to release spare capacity and retired text. Compaction preserves all values, record positions and IDs and requires no refresh.

Field numbers determine which values survive a change of columns. A new field starts out null. Removing the last column for a field removes its values. Clear a populated field before changing its type. Use explicit field numbers when replacing columns in another order.

`Rows` is the snapshot used for form storage. It materializes a flat string list in source order, with entries in increasing field-number order inside each record. An empty entry denotes null. For an empty text value enter a single backslash. Double the initial backslash of text that starts with one. Dates use `YYYY-MM-DD`, times use `HH:MM:SS.mmm` and date-times join the two with `T`. Numbers use a decimal point, independent of display format. Currency is stored with four fractional digits.

A form saves the records, without transient identities, filters or sort order. With no records the property is omitted. For a runtime-only table you can also construct a `TDataGridRows` with the columns and count and pass it to `SetSource`. Application sources supplied this way remain outside form storage. Use the typed source methods for large datasets to avoid materializing the string list.

## Tree rows

A flat source needs no additional methods. To supply a tree, also implement `TDataGridHierarchy` and return that interface from `TDataGridSource::GetHierarchy() const noexcept`. The source owns both the hierarchy and the cell values. `GetRowCount()` counts roots. Root source indices run from zero to one less than that count. `SetRowMap` selects and orders roots.

`HasChildren(Row)` supplies the expansion hint without loading children. On expansion, `GetChildCount(Row)` and `GetChildRow(Row, Index)` enumerate the direct children. Return a distinct nonnegative source index for each node, including descendants. The hierarchy must be acyclic. Use the same indices in `GetValue` and `GetRowId`, and keep each node’s identity stable when refreshing or moving it. A lazy source can load on the first child count request and cache the data for later queries. A zero count resolves an unloaded node to a leaf.

`TreeColumn` is the visible column index for indentation and glyphs, initially zero. `TreeLines` enables connecting lines. Forms store both options. The indent grows to fit larger icons. A child branch lines up with the center of its parent's icon.

The selection, hover highlight and focus rectangle leave a small margin before the icon, or before the text when there is no icon. The line to the first child starts below a highlighted parent row. With `RowSelect` on, the highlight covers the other columns too, including columns before `TreeColumn`. The indentation keeps the ordinary or alternating row color even when `TreeLines` is off. Click the chevron to open or close a branch. Click the rest of the indentation to select.

`HasChildren`, `GetExpanded`, `SetExpanded`, `GetLevel` and `GetParentRow` on the grid use display indices. Roots have level zero and parent -1. `ExpandAll` and `CollapseAll` act on the whole view. Closing one branch discards its descendants from the display map and remembers which subbranches were open. A hidden current cell moves to the collapsing node. UI Automation exposes ExpandCollapse and one-based level and sibling position with the sibling count on the tree cell.

`OnExpanding` and `OnCollapsing` receive a `TDataGridTreeChange`. Set `Allow` to false to veto that branch. The grid asks before loading lazy children. `OnExpanded` and `OnCollapsed` receive a `TDataGridTreeRow` after the display map, selection and viewport have been updated. Each event identifies the node by `SourceRow` and `RowId`. `Row` is the display index before the operation for vetoes and collapsed nodes, or the new index for expanded nodes. A descendant first revealed during a bulk expansion has no previous display index, so its `OnExpanding` receives `-1`.

Mouse, keyboard, accessibility and code use the same events. `ExpandAll` and keypad `*` visit parents first, skipping vetoed branches. `CollapseAll` visits visible descendants before their parents. A bulk operation updates the view once and then reports each changed node. A lazy branch that proves empty has no `OnExpanded`. Sorting, refreshing and automatically revealing matching paths during filtering are silent.

A refresh discards expansion and explicit heights for deleted nodes, including their descendants. It checks the children of a closed branch when the branch is next opened. No additional children are loaded to check for deletions. A node moved from an enumerated branch into a closed branch loses its saved state because the grid cannot distinguish that move from a deletion. Filtering preserves state for nodes that still exist in the source.

Click the glyph or double-click the tree cell to toggle a branch. In the tree column or with `RowSelect`, Right opens a closed branch or enters its first child, and Left closes an open branch or moves to its parent. The numeric keypad plus and minus keys expand and collapse. Multiply expands the current subtree.

Sorting applies independently to each sibling list. A filter retains ancestors of matching nodes and opens those paths. Filtering and collecting distinct popup values can request children of closed nodes. Expansion changes while filtering are independent of the unfiltered view. Clearing the last filter restores its expansion. Search follows the visible rows.

## Typed values and display formats

Set `Kind` and `Format` in the Columns editor or in `TDataGridColumn`. The default kind is `Text`. Automatic alignment puts numeric columns on the right and all other columns on the left. Set `Alignment` to override it, including an explicit `THeaderAlignment::Left` for numbers. Clear the override with `std::nullopt`. `GetAlignment()` returns the effective alignment.

| Kind and value property | Assign | Default display |
|---|---|---|
| `Text` | `std::wstring_view` copied by the value | Original text |
| `Integer` | `std::int64_t` | Grouped integer |
| `Float` | Finite `double` | Grouped decimal |
| `Currency` | `TDecimal` exactly representable at scale 4 | Local currency |
| `Date` | `TCivilDate` | Short date |
| `Time` | `std::chrono::milliseconds` since midnight, less than 24 hours | Local time |
| `DateTime` | `TCivilDateTime` | Short date and time |

Each request starts empty. Leave the value empty or call `Clear()` for a null. It displays as blank and compares before every nonempty value, including an empty string. `TDataGridValue::Compare` compares matching kinds by value, independently of display rounding. Text comparison follows the user locale and ignores case. Comparing different nonempty kinds or displaying a value of the wrong kind raises `std::invalid_argument`.

Leave `Format` empty for the default. Numeric formats accept `N` for grouped decimals, `F` for ungrouped decimals or `C` for currency. Append a single digit for the number of decimal places, as in `N0`, `F3` or `C2`. Without a digit the Windows regional settings supply the precision. Date and time columns accept Windows date and time masks such as `yyyy-MM-dd` and `HH:mm`. Separate the two masks for `DateTime` with `|`, for example `yyyy-MM-dd|HH:mm`. Either half can be empty to use its regional default.

Painting formats only visible cells and reads the current locale each pass. `GetDisplayText({col, row})` formats a specific cell on demand. UI Automation reports the column kind as ItemType. A text cell exposes its formatted text through Name and Value, or its draft during editing. Value is read-only when the cell cannot be edited. [Graphical columns](#graphical-columns) expose patterns appropriate to their controls.

## Sorting and row identity

Click a heading to sort ascending. Click it again to reverse the direction. Shift-click adds another key or reverses that key in place. Ctrl-click clears all sort keys. A resize or move does not sort. `OnSortChange` runs once after a click or an accessibility invocation changes the sort keys and restores the current cell and viewport. Programmatic changes and clearing an already empty sort are quiet. Arrows mark the active keys. UI Automation exposes each heading through Invoke and reports its direction through ItemStatus.

`Sort(2)` sorts by visible column 2. `Sort(1, TListSortIndicator::Descending, true)` adds column 1 as a descending secondary key. `SetSortKeys` takes the entire key sequence, most significant first. `GetSortKeys` returns a view valid until the order or columns change. `ClearSort` restores the application-supplied map or the source order. The grid preserves the input order for equal keys and never moves source records. Moving a column moves its key with it.

The grid reads one value per included row per key. A bound `OnSortCompare` handler receives the visible column, source field, both source row indices and both values. Set `Result` to a negative number, zero or a positive number for ascending order. Leave it empty for the default comparison. The grid applies the requested direction. Keep comparisons consistent and avoid changing the source during sorting.

Mouse clicks, keyboard activation and UI Automation Invoke raise `OnColumnClick` before sorting. The handler receives the visible column index and `bool& Handled`. Set `Handled = true` to replace the standard action, for example to request a new result from a server and update the indicator with `SetSortIndicator`. For synchronous application sorting, leave the click unhandled, supply the order through `GetSortOrder`, and use `OnSortChange` to observe the accepted keys.

A source can override `GetSortOrder` to handle the full key sequence itself. The keys identify source fields. Reorder the supplied span of source indices and return `true` to provide the permutation. Return `false` for grid sorting. An order that repeats an index or adds one outside the supplied set is refused, and the grid keeps its previous order.

`SetRowMap` and `ClearRowMap` reapply the active sort. `RefreshSource()` starts with all source rows because source indices may have changed, then reapplies filtering and sorting. Keep IDs unique and stable across refreshes. The selected cells, current cell and range anchor follow their row IDs. If no selection survives, the grid selects the closest valid row to the former current index.

Sorting, filtering, changing the row map or expanding and collapsing branches keep the top row by ID. `RefreshSource()` and `SetSource` with the same source keep the top display index. Use `RefreshSource(topRow)` when the application knows the new zero-based top display index after filtering and sorting. For example, if one record above row 20 disappears, `Grid.RefreshSource(19)` keeps the surviving records on the same screen lines. The grid applies the final position in one step, preserves the horizontal offset and leaves `OnScroll` quiet.

The requested row aligns with the header even in vertical pixel mode, subject to the last-page limit. Indices past the end show the last page. An empty view accepts any nonnegative index. A negative index throws `std::out_of_range` before the grid queries the source.

The grid reuses lines whose IDs, pixel bounds and appearance stay the same. A change of display index can affect alternating colors or application drawing callbacks. For changed values on surviving records, call `UpdateCellValues` with the **new display coordinates** after refreshing. The grid checks row identity and appearance without comparing cell values.

## Filtering

The grid tests the application predicate and every active column filter against the source indices in the supplied map. It builds the matching map in one pass, then sorts those rows. Selections keep surviving row IDs. Clearing a filter does not reselect previously hidden records.

```cpp
Grid.SetRowFilter([](const Dcl::TDataGridSource& Source, int Row)
{
	Dcl::TDataGridValue Price;
	Source.GetValue(Row, 2, Price);
	return !Price.IsEmpty();
});
Dcl::TDataGridValue Available;
Available.Text = L"Available";
Grid.SetColumnFilter(3, std::array{ Available });
```

`SetColumnFilter` takes a visible column index and a set of typed values. Matching is exact, including case for text. Empty values are distinct from empty strings. The third argument `true` excludes the supplied values. Including an empty set hides every row. `HasColumnFilter` checks one column and `ClearColumnFilter` removes its filter. `SetRowFilter({})` removes the predicate. `ClearFilters` removes both kinds. Predicates run on the UI thread and should leave the source and grid unchanged.

### Header controls

Header filtering is opt-in. Set **AllowFiltering** on the grid to show a drop-down button when the pointer is over a heading. In the Columns editor, clear **Allow filter** for any column that should have no button. The grid option defaults to false and each column’s `AllowFilter` defaults to true. Both settings persist in forms.

Alt+Down opens the current column’s popup. `OpenFilter(Col)` opens it only if both options permit it. `CloseFilter()` dismisses it and `GetOpenFilterColumn()` returns -1 when closed. UI Automation exposes an ExpandCollapse button under each eligible heading. Turning off access closes an open popup and preserves the filters. An active filter still has a visible symbol, including one applied in code to a heading without a button. Programmatic row and column filters work independently of header access.

Before the list opens, `OnHeaderButtonClick` receives a mutable `TDataGridHeaderButton` with the visible `Column`, the `ButtonRect` in grid client pixels and `Allow` initially true. This applies to mouse, Alt+Down, UI Automation Expand and `OpenFilter`. Set `Allow` to false to suppress the list. An application can display its own filter UI using the button rectangle and apply a condition in code.

### Conditions

An application sets conditions in code. The built-in popup contains only the value list. Each column holds either checked values or one `TDataGridFilterCondition`. Setting either replaces the other. When a condition is active, opening the list and pressing OK without changing a check preserves that condition. Changing checks and pressing OK replaces it with a value filter. **Clear filter** removes either kind and **Cancel** discards list changes.

| Column kind | `TDataGridFilterOp` | Inputs |
| --- | --- | --- |
| Text | `Contains` | `First.Text` is the substring. Matching ignores case unless `MatchCase` is true. |
| Integer, Float, Currency | `Equal`, `Greater`, `GreaterEqual`, `Less`, `LessEqual`, `Between` | Supply `First` in the column's type and `Last` for the inclusive upper bound of a range. |
| Date, DateTime | `Between` | Supply both bounds in the column's type, inclusive. |
| Date, DateTime | `Today`, `Yesterday`, `Tomorrow`, `ThisWeek`, `ThisMonth`, `ThisYear` | Leave both bounds empty. Presets cover complete local calendar days. |
| Time | Checked values only | Select individual times from the list. |

Conditions compare source values before display formatting. Nulls fail every condition. For a DateTime range covering whole days, supply midnight on the first day and 23:59:59.999 on the final day. Presets resolve when the view is built and use the user's regional first day of the week. Call `RefreshSource()` to reevaluate them after midnight.

For the Item and Quantity columns in the [virtual source example](#virtual-source), the following conditions require both a matching name and a quantity from 20 through 29.

```cpp
Dcl::TDataGridValue part, low, high;
part.Text = L"item 1";
low.Integer = 20;
high.Integer = 29;
Grid.SetColumnCondition(0, { Dcl::TDataGridFilterOp::Contains, part });
Grid.SetColumnCondition(1, { Dcl::TDataGridFilterOp::Between, low, high });
```

`GetColumnCondition(Col)` returns a copy of the active condition or `std::nullopt` for a value list or an unfiltered column. `HasColumnFilter` recognizes both kinds. Invalid combinations and reversed bounds throw `std::invalid_argument` before the current filter changes.

### Value list

The popup collects the distinct choices allowed by the other filters in source map order. It retains their typed values and display labels until it closes. Searching narrows that list without reading the source again. Type a prefix with the list focused to jump to a match. Select all applies to the whole column, including values outside the list. Individual checks survive changes to the search text. OK commits, Clear filter removes just this column’s filter, and Escape or clicking outside discards pending changes.

`OnFilterChange` fires once when the user commits a changed set of values or clears a filter in the popup, including through accessibility. The handler sees the updated rows and selection. Dismissing the popup, accepting an unchanged list and changing filters in code are quiet.

## Finding text

With focus on a read-only cell, type a prefix to select a matching row. The search starts on the next row, ignores case and wraps. Further letters within a second refine the match. Repeating the first letter cycles through matches. Set `SearchColumn` to a visible column index to choose the field to search. The default of -1 uses the tree column for hierarchical data and the first visible column otherwise. Typing in a writable text cell starts an edit.

`Grid.FindCell(L"rose")` searches formatted text in the displayed order, starting after the current cell and wrapping once. It selects and reveals the match. A miss returns `false` and leaves the grid in place. Pass a `TDataGridFindOptions` as the second argument to set `Previous`, `WholeCell` or `MatchCase`, or restrict `Column` to one visible column index. A blank search matches every cell unless `WholeCell` is set, in which case only empty display text matches.

## Appearance

The default report layout uses the list view palette, header and selection states. Hover highlights the row across all displayed columns. Turn on `RowSelect` for native report-style full-row selection and focus. In the default cell selection mode the keyboard focus cue surrounds just the current cell. `GridLines` and `AlternatingRows` are off by default.

`DefaultRowHeight` is zero for automatic sizing from the active font and window DPI. A positive value sets the data row height in logical pixels. The heading sizes itself to the theme and font independently. `GetSortIndicator` reports the arrow direction for a visible column. With no active sort, `SetSortIndicator` can mark an existing source order without sorting the rows. Pass `TListSortIndicator::None` to clear the manual arrow.

## Cell appearance and input

Use the Columns editor to set `Enabled`, `Selectable`, `Empty` and `VerticalHeader` for a column. Vertical captions read from bottom to top. The grid sizes the shared header to fit the rotated text using the current font and DPI. The first three options also seed `OnCellState`, so individual records can override them.

- A disabled cell displays muted content and reports disabled through UI Automation.
- A nonselectable cell can still display a value. Moving with the arrow keys skips it.
- An empty cell reserves space and omits the normal content, including buttons and check boxes. Its source value still participates in sorting, filtering and totals.

All three states prevent selection, editing and command activation for the cell. `GetCellState` returns the effective state. `IsSelected` reports individual cells, while `GetSelection` returns the rectangles used to describe selection ranges.

`OnCellStyle` receives the typed value and selection, focus and hover flags for a visible cell. It can supply `Background`, `TextColor` and individual border colors (`LeftBorder`, `TopBorder`, `RightBorder`, `BottomBorder`) as Windows color values. Use `Bold`, `Italic`, `Underline` and `StrikeOut` for font emphasis. The default palette follows the active color mode. Explicit colors apply in both modes.

`OnDrawCell` runs in two phases. Use `TDataGridDrawPhase::Background` to replace the styled fill, or `Content` to replace the standard text or graphic. Draw inside `Bounds` using `Dc`, then set `Handled` for that phase. The grid restores the device context after each call and draws the borders and focus cue last. Style and drawing callbacks apply only to data cells being painted.

## Merged regions

Use `OnCellSpan` to describe a merged region in display coordinates. For every coordinate it covers, return the same top-left `Origin`, `ColumnSpan` and `RowSpan`. Untouched cells default to a span of one in each direction.

```cpp
Grid.GetOnCellSpan().BindRuntime(Form,
	[](Dcl::TComponent&, Dcl::TDataGridCellSpan& Span)
	{
		if (Span.Cell.Row < 2 && Span.Cell.Col >= 1 && Span.Cell.Col <= 2)
		{
			Span.Origin = { 1, 0 };
			Span.ColumnSpan = 2;
			Span.RowSpan = 2;
		}
	});
```

Regions must fit in the displayed records and stay on one side of the frozen column boundary. Keep regions disjoint. The new-record row is separate. Supply consistent answers even when the origin has scrolled out of view. The grid asks about coordinates on demand, so the handler can support large sources without a table of merged cells.

The origin supplies the content, state and editor. `CellAt`, `CellRect`, navigation and UI Automation resolve covered positions to the same cell. Up and Down keep the column used to enter a merged cell, whether by pointer, keyboard or `SelectCell`. When the next row is outside the merge, movement continues in that column and skips cells that cannot be selected. Left and Right set a new column. A row-spanning region uses the combined heights of its rows. Set heights with `OnMeasureRow` or `SetRowHeight` when needed. A single-row merged cell with word wrap measures across the full span.

Keep state and span handlers free of side effects. They also run outside painting for measurement, navigation and accessibility. Use `RefreshRowHeights` when measurements change across the view. Use `InvalidateCell` for an appearance change.

## Row indicators and totals

Set `ShowIndicator` to reserve a strip at the left of the grid. An arrow marks the current record and a plus marks the row for adding a record. Clicking an indicator moves to that row. The strip stays beside the frozen columns when scrolling sideways. The indicator and footer share the control face color. A separator marks the boundary with the data even when grid lines are off.

`GridLines` enables separators. With it enabled, turn off `VerticalLines` or `HorizontalLines` to draw just one direction.

Choose a `TDataGridFooter` in each column's `Footer`. A fixed strip appears at the bottom when any visible column has a footer. Its cells line up with the frozen and scrolling columns. The footer has no row index. Read a displayed result with `GetFooterText(Col)`. UI Automation uses the footer as header help text when the column has no hint.

| Footer | Result |
| --- | --- |
| `None` | Blank |
| `Text` | The column's literal `FooterText` |
| `Count` | Number of records in the current view, including records with an empty value |
| `Minimum`, `Maximum` | Least or greatest nonempty value using the typed column comparison |
| `Sum`, `Average` | Total or mean of the nonempty numeric values |

The view includes filtered and expanded records across all scroll positions. Collapsed descendants and the new-record row are excluded. When there are no contributing values, numeric totals and extrema are blank. Integer and currency totals use checked 64-bit addition with four decimal places for currency. An integer average can have a fractional part. The column's format applies to totals and extrema.

The grid caches the typed results when it builds the view. A committed edit or `UpdateCellValue` recomputes the aggregates for that field. `UpdateCellValues` reads each affected aggregate field once per contributing record, even when several columns summarize the same field. Both update calls compute totals synchronously and propagate source or overflow errors. The previous totals remain in place on failure. Correct the data and repeat the update. Reading totals, painting, scrolling and accessibility queries never collect aggregates.

## Adding a record

Set `AllowUserToAddRows` and implement `TDataGridWriter::GetNewRowId() const` to offer a blank last row. Return a stable, unused ID for the prospective record. Return `std::nullopt` to disable adding. The option applies to flat sources without a restricted row map.

The grid includes this row in its `RowCount` and identifies it with `IsNewRow(Row)`. Its source index equals the source's row count. The grid supplies the blank values itself. The writer must handle this index in `CanEdit` and `SetValue`. On the first accepted write, append one record with the offered ID, give the remaining fields their initial values and supply a fresh ID for the next row. Returning false keeps the draft open. Escape before the write discards the draft without inserting anything.

After insertion the grid reapplies sorting and filtering, follows the inserted record by ID if it is still visible and places the next blank row last. UI Automation marks the blank cells with the item status `New record`.

## Graphical columns

Choose **Presentation** in the Columns editor or set `TDataGridColumn::Presentation` in code. The default `Text` uses the formatted value. Each graphical cell reads its value from the source when it is visible. The grid shares its image list and painting resources across rows.

| `TDataGridPresentation` | Source kind and value | Interaction | UI Automation |
|---|---|---|---|
| `CheckBox` | Integer, 0 or 1 | Click the box or press Space | Toggle |
| `Progress` | Integer, 0–100 | Read-only | RangeValue |
| `Rating` | Integer, 0–5 | Click a star or step with the arrow keys | RangeValue |
| `Image` | Integer, zero-based index into `NativeImages` or `Images` | Read-only. Empty values and missing indices leave the cell blank. | Value |
| `Color` | Integer, a `COLORREF` such as `RGB(207, 34, 120)` | Read-only swatch | Value, `#RRGGBB` by default |
| `Button` | Text, button caption | Click, Space or Enter | Invoke |
| `Hyperlink` | Text, link caption | Click, Space or Enter | Invoke |
| `Slider` | Integer, 0–100 | Click the track, drag the thumb or step with the arrow keys | RangeValue |

Use `Editor = Automatic` for direct input. The source writer decides whether the cell is writable. `ReadOnly` prevents changes even when a writer is available. Right and Up increase the value by one, Left and Down decrease it. A drag previews the value until release. Escape discards the preview. Direct input skips `OnBeginEdit` because it opens no editor. A change passes through `OnValidateEdit`, the writer and `OnEndEdit`. A rejected change leaves the source value in place.

Buttons and links raise `OnCellClick` even on a read-only source. Bind it through `GetOnCellClick()` to receive the display cell, source row, field and stable row ID in `const TDataGridEditCell&`. The handler chooses the command or destination. A link caption does not open a URL by itself.

## Row heights

Enable `WordWrap` on a column with **Wrap text** in the Columns editor. The tallest wrapped cell in a row determines the height, starting at `DefaultRowHeight` or the font’s single-line height. Measurement uses formatted text and the column width after padding and tree indentation. A wrapped column contributes even when scrolled out of view horizontally. Width, font and DPI changes reflow text. The grid measures rows on demand for the viewport, navigation and explicit height queries. It estimates unvisited rows from the default, so opening a large source or jumping to its middle requires no scan of earlier rows.

Bind `OnMeasureRow` to adjust the proposed height in logical pixels. `Row` is the zero-based display position, `SourceRow` the source index and `RowId` the stable identity. Set `Height` to a positive value. A handler can leave it unchanged to retain the exact measured pixel height. Keep the handler free of grid mutations. Call `RefreshRowHeights()` after changing measurement rules or binding a handler to an already populated grid. `RefreshSource()` also clears cached measurements.

```cpp
Grid.GetOnMeasureRow().BindRuntime(Form,
	[](Dcl::TComponent&, Dcl::TDataGridMeasureRow& Row)
	{
		if (Row.SourceRow == 0)
			Row.Height += 8;
	});
```

`GetRowHeight` and `SetRowHeight` take a display index. An explicit height bypasses measurement and stays with the row ID across sorting, filtering, expansion, collapse and refresh of that source. `ResetRowHeight` restores automatic sizing for one row. Assigning `DefaultRowHeight` or changing the source clears all overrides. Forms store `AllowRowResize` and the column wrap settings. Individual overrides belong to the runtime source.

`AllowRowResize` defaults to false. When enabled, drag any row’s lower edge to move a guide, then release to apply the height. Escape or loss of capture cancels. Double-click the edge to return that row to automatic sizing.

## Coordinates and selection

Displayed rows and visible columns are zero-based. `CellAt` and `CellRect` use client pixels and row -1 for the header. `TopRow` and `LeftCol` give the scrolling origin. The fixed area stays in place.

Choose the scrolling unit for each axis with `SmoothScroll`. For example, `Grid.SmoothScroll = TDataGridScrollMode::Horizontal` gives a report view that scrolls across wide columns while keeping the top row aligned. Forms store the choice by name, such as `"SmoothScroll": "Both"`.

| Mode | Horizontal | Vertical |
| --- | --- | --- |
| `None` (default) | Whole columns | Whole rows |
| `Horizontal` | Pixels | Whole rows |
| `Vertical` | Whole columns | Pixels |
| `Both` | Pixels | Pixels |

On a pixel axis, dragging the thumb can leave the first row or column partly hidden. The header and footer stay fixed vertically, and frozen columns and the row indicator stay fixed horizontally. Horizontal scroll arrows move by the font's average character width. A page moves by the width of the scrollable area. Horizontal wheel deltas accumulate to a notch and move by the system character count. Vertical pixel scrolling uses the system line count and default row height, applying partial deltas as soon as they add up to a pixel.

`TopRow` and `LeftCol` include partially visible rows and columns. Assigning either aligns that row or column with the leading edge, subject to the scroll limits. `CellRect` returns the full bounds of a partially visible cell, which may extend behind the fixed area. Hit testing and accessibility use the visible portion. Moving to a cell scrolls just enough to reveal it. A cell taller than the available space aligns at the top. With vertical pixel scrolling, Page Up and Page Down move by the viewport height so you can read successive parts of a tall row.

Call `EnsureRowVisible(Row)` with a display index to show the whole row without changing the horizontal position, focus or selection. The grid moves by the fewest whole rows or pixels needed, according to the vertical scrolling mode. An oversized row aligns at the top. An index outside the displayed rows raises `std::out_of_range`.

With `RowSelect` enabled, changing the focused row, typing a search prefix and navigating with Up, Down, Page Up, Page Down, Home or End preserve the horizontal position. Left and Right, heading navigation and editing still reveal the addressed column.

Bind `OnScroll` to receive one notification after user input moves the viewport, including thumb tracking, wheel or touch scrolling and keyboard navigation. The `TDataGridScrollMode` argument identifies which axes moved (`Horizontal`, `Vertical` or `Both`), independent of the scrolling units. A gesture at the scroll limit produces no notification if the viewport stays put. Programmatic changes such as setting `TopRow`, calling `SetFocusedRow` or `EnsureRowVisible`, refreshing the source and recomputing layout are quiet.

Use the arrow, Home, End and Page keys to navigate. Shift extends a range. Ctrl-click adds or removes a cell or, with `RowSelect`, a complete row. `MultiSelect` defaults to true. Turning it off restricts selection to one cell or one row.

With `RowSelect`, Home and End go to the first and last selectable rows. In whole-row mode Page Up and Page Down first move to the edge of the visible rows, then by a page with one row of overlap. Horizontal navigation still moves between columns.

| Shortcut | Action |
| --- | --- |
| Ctrl+Up, Down, Page Up, Page Down, Home or End | With `MultiSelect`, move focus and keep the selection and anchor. |
| Ctrl+Space | Toggle the focused row or cell. |
| Ctrl+Shift with a vertical navigation key | Extend from the anchor and keep other ranges selected. |
| Ctrl+A | With `MultiSelect`, select all displayed records, including those outside the viewport. |
| Ctrl+Numpad Plus | Fit each visible column to its heading and displayed viewport contents. Each changed width raises `OnColumnResized`. |
| Shift+F10 or Apps | Request a context menu at the focused row or cell. |
| Ctrl+C or Ctrl+Insert | Copy formatted text from the selection. An active editor handles its own copy commands. |

`ClipboardCopy` defaults to `TDataGridClipboardCopy::Cells`. Choose `CellsWithHeadings` to prepend column captions or `None` to disable the grid's copy commands. Copy uses display order, tabs between fields and CRLF between records. It skips unselected rows and the new-record placeholder. In cell mode, gaps between selected columns remain blank. Tabs inside a field become spaces.

Call `SelectCell({ Col, Row })` to replace the selection and reveal a selectable cell or its row in row selection mode. The optional second argument extends from the anchor. The third preserves the other ranges. `GetCurrentCell()` gives the active position, `IsSelected(Cell)` tests membership and `GetSelection()` returns a view of inclusive, nonoverlapping rectangles until the next selection change. `OnSelectionChange` reports user input. Calling `SelectCell` from code is quiet.

With `RowSelect` enabled, `SetSelectedRows` accepts distinct display row indices. Pass an empty span to clear the selection. `GetSelectedRows()` returns the indices in display order and `GetSelectedRowIds()` returns the corresponding source identities in that order. `GetFocusedRow()` gives the current display row or -1. `SetFocusedRow` reveals a newly focused row without changing its selection. Setting the same row again leaves the viewport in place. Use `EnsureRowVisible` to bring it back into view. Pass -1 to clear the current position. Both setters leave `OnSelectionChange` quiet.

Bind `OnRowActivate` to handle Enter or a double-click on a read-only cell. The handler receives `const TDataGridEditCell&` with the display cell, source row, field and row ID. A button or link runs its own command. Double-clicking a tree branch expands or collapses it. A writable cell starts its edit even if the application has bound an activation handler. Vetoing that edit does not activate the row. F2 only requests editing.

## Accessibility

UI Automation exposes Grid, Table, Selection and ItemContainer on the grid. The first child is a Header with the system header name and a HeaderItem for each displayed column. Each DataItem represents a row and takes its name from `SearchColumn`, defaulting to the tree column or the first visible column. Its children are the cells, named by column heading. Text cells expose the formatted text as Value. Cells provide GridItem and TableItem in either selection mode. Merged cells report their origin and both spans. Empty presentation cells omit the content patterns.

With `RowSelect` enabled, Selection returns rows and each row supports SelectionItem. Otherwise Selection returns cells and selectable cells support SelectionItem. Rows support ScrollItem, VirtualizedItem and Invoke. Setting UI Automation focus on a row leaves the viewport in place. Use `ScrollIntoView` or `Realize` to reveal it. Invoking a row acts like Enter on its current column, including the precedence of editing over `OnRowActivate`.

The grid enumerates viewport rows plus the current and selected rows in display order. Use ItemContainer to find other rows by name, zero-based display index as AutomationId, selection or focus. Realize scrolls the row into view without selecting it. A Grid query can address any data cell directly. Changing the row map invalidates the elements of earlier rows and cells. Opening or closing a branch keeps the elements up to and including the toggled row.

## Editing a cell

A source is read-only by default. Implement `TDataGridWriter` and return it from the source’s `GetWriter()` to enable editing. `CanEdit` can restrict individual source rows or fields. `SetValue` receives a **source row**, a field and the validated typed value. Return true after accepting the change, or false to leave the editor open for correction. Keep the row identities stable during the call. Use `RefreshSource()` after an external data replacement.

```cpp
Dcl::TDataGridWriter* GetWriter() noexcept override
{
	return this;
}

bool CanEdit(int, int Field) const override
{
	return Field == 0;
}

bool SetValue(int Row, int Field, const Dcl::TDataGridValue& Value) override
{
	if (!CanEdit(Row, Field) || Value.IsEmpty())
		return false;
	Entries.at(Row).Name = Value.GetText();
	return true;
}
```

In the Columns editor, **Editor** defaults to **Automatic**. **ReadOnly** excludes a column from editing. These choices persist with the column. The text editor is also available on every kind for entering a value without its display format.

| Kind | Automatic editor | Other choices |
| --- | --- | --- |
| Text | Text edit, multiline for wrapped columns | Mask, Buttoned, Combo, ComboEx, Color, CheckCombo, Lookup, PopupMemo |
| Integer | NumericUpDown with zero decimal places | Text |
| Currency | NumericUpDown with four decimal places | Text |
| Float | Number box | Text |
| Date | Date picker | Calendar, Text |
| Time | Time picker | Text |
| DateTime | Text with a complete timestamp | |

Text overrides use ungrouped numbers with a decimal point, `YYYY-MM-DD`, `HH:MM:SS.mmm` or `YYYY-MM-DDTHH:MM:SS.mmm`. Choices use item captions and colors use names in the color list. Set up a mask, buttons or items on `OnBeginEdit`’s `Editor` before the grid fills it. Each editor instance is reused, so configure any settings that vary by column on each opening.

F2, Enter, a double-click or typing starts editing. On a tree branch the expand gesture still takes precedence. Enter commits and moves down, Shift+Enter moves up. Tab and Shift+Tab commit and open the next or previous editable cell in row order. Escape cancels. An open drop-down handles Enter and Escape first. Left and Right stay in a text field until the caret reaches the end or the whole text is selected. Up and Down stay in numeric fields, combo boxes and multiline text while those can still move in that direction. Code can call `BeginEdit`, `CommitEdit` and `CancelEdit` and query `GetEditor()`.

`OnBeginEdit` can set `Allow` to false. `OnValidateEdit` receives the original and proposed values and can change `Value` or set `Accept` to false. Only a changed value goes to the writer. `OnEndEdit` reports `Cancelled` and `Changed` after the editor closes. Each event identifies the cell, source row, field and stable row ID. UI Automation Value reads the live draft and writes through the same validation path.

Committing updates the cell and remeasures automatic height. It leaves the visible order and filter membership in place until the next sort, filter or refresh. Changing sort, filter or tree expansion first commits the active cell. Replacing the source, refreshing it or replacing the columns cancels the draft. This prevents a write into a different record after an external change.

## Popup controls

`<dcl/windows_popup_edits.hpp>` declares three controls in the Common Controls toolbox. Each works on a form or as a text column editor. Click the field, press F4 or press Alt+Down to open it. `DropDownWidth` sets a minimum width in logical pixels. Zero uses the width of the field.

| Control | Column editor | Accepted value |
| --- | --- | --- |
| `TCheckComboBox` | `CheckCombo` | Checked labels in item order, separated by a comma and space |
| `TLookupComboBox` | `Lookup` | The key string of the chosen row |
| `TPopupMemoEdit` | `PopupMemo` | The full multiline text, including line breaks |

Set `ReadOnly` to let users open the popup and inspect its contents while keeping the value unchanged. This option is stored on the control and defaults to false. Code can still assign the value. UI Automation reports the value as read-only when the option is set.

The field has the standard mouse, keyboard and focus events. `OnEnter` fires once when the field takes focus. Moving into the popup and returning to the field keeps that focus. `OnExit` fires when focus moves to another control on the form.

`OnDropDown` runs before the popup content is created. `OnChange` runs once if the user accepts a changed value. `OnCloseUp` then reports whether the user accepted. Check `GetDroppedDown()` for the open state. Click the face again or move focus elsewhere to accept. Escape cancels. Code can call `DropDown()` and `CloseUp(bool Accept)`. `GetPopupControl()` gives access to the child control while open. In a grid the accepted value becomes the cell draft, and the grid validates it before writing to the source.

### Checked choices

Use the Items dialog to edit the labels, checked states and disabled states together. In code `SetChecks` accepts a `TStringList` and two `TIndexSet` values. Use `CheckedIndices` and `DisabledIndices` to read or replace either set independently. Positions are zero based. Assigning `Text`, including when the grid loads a cell, requires unique labels. Space toggles a row and keeps the popup open for further choices. Enter accepts the set. `Text` quotes empty labels and labels containing commas, line breaks or double quotes or starting with a space. Within a quoted label a double quote is doubled. An empty string represents no checks.

### Lookup records

Supply a `TLookupSource` at run time with `SetSource`. It returns the report columns, row count, unique nonempty string keys and the text for each row and column. The list requests visible text on demand. Override `FindKey` for indexed lookup on large sources. `KeyValue` persists independently of the source. The face shows column `ListFieldIndex` of the matching row, defaulting to the first column. An unresolved key remains stored and the face is blank. The arrow keys change the record when closed. In the popup, click a row or press Enter to accept it.

### Memo text

The face shows the memo on one line. The popup edits a draft in a multiline `TTextEdit`. Enter inserts a line break and Ctrl+Enter accepts. Escape discards the draft.
