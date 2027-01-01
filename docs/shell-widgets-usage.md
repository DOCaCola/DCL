# Text edits and list boxes

`TTextEdit` is the Windows edit field, with one or several lines. `TListBox` is the Windows list box. Both are in `dcl/windows_widgets.hpp`. For rows with columns use a [list view](windows-list-view-usage.md), for rows with check boxes a [check list](check-controls.md#checked-lists).

```cpp
auto& Edit = Form.Create<Dcl::TTextEdit>();
Edit.Parent = &Form;
Edit.Text = L"Initial value";
Edit.GetOnAccept().BindRuntime(Form,
	[&](Dcl::TComponent&)
	{
		const std::wstring typed = Edit.GetEditText();
		if (Save(typed))
			Edit.Text = typed;
	});
```

## Text and typed text

An edit keeps two strings. `Text` is the value your program has set, and the form stores it as `Caption`. `GetEditText()` is what the field shows, including what the user has typed. Typing does not change `Text`.

- `IsEditModified()` tells whether the two differ.
- To take over the typed text, assign it with `Edit.Text = Edit.GetEditText()`.
- `CancelEdit()` puts `Text` back into the field and then raises `OnCancel`.
- Leaving the field changes neither of them.

Setting `Text` replaces the shown text, moves the caret to the start and clears the undo history. The text must be valid Unicode without a null character.

`GetEditStatus()` is `Ready` when the typed text can be used. It is `Composing` while an input method is active, `InputLimited` when typed or pasted text was cut off at `MaxLength`, and `Invalid` when the text is not valid, for example when it has a line break in a single-line field.

## Events and keys

`OnEditChange` runs when the shown text or the status changes, by typing or from code. It does not run while a form is loading or when only the selection changes.

`OnAccept` runs when the user presses Enter in a single-line field and the status is `Ready`. `RequestAccept()` does the same from code. Without an `OnAccept` handler, Enter presses the default button of the form.

Escape presses the cancel button of the form, also after typing. With an `OnCancel` handler, Escape restores `Text` and calls the handler instead. A `TMaskEdit` with a mask uses the first Escape to restore its text and the next one for the form. While an input method is active, it gets both keys.

## Options

- `MaxLength` limits what the user can enter. 0 means no limit. Text set from code may be longer.
- `ReadOnly` prevents typing. Selecting and copying still work.
- `TextHint` shows a gray hint while the field is empty.
- `CharCase` turns typed letters into upper or lower case.
- `PasswordChar` hides the text behind a character, for example `L'•'`. Zero shows the text. It has no effect with several lines.
- `Border` (default true) draws the frame.
- `BackgroundColor` and `TextColor` are described in [control colors](windows-colors-usage.md).

## Several lines

Set `Multiline`. Enter then starts a new line. `WordWrap` (default true) breaks long lines at the edge. Set it to false to scroll sideways, and set `HorizontalScroll` to show a scroll bar for it. `VerticalScroll` shows the vertical scroll bar, and `AutoHideVerticalScroll` hides it while the text fits. Both scroll bars are off by default and need `Multiline`, so turn them off before you go back to one line.

Changing these options keeps the typed text and the selection.

## Text selection

`GetSelection()` returns a `TTextSelection` with `Start` and `End` as positions in the shown text, counted in UTF-16 units. `SetSelection` throws if the positions are outside the text. `SelectAll()` selects everything.

When the window of an edit is recreated, the text and the selection stay. The undo history and the scroll position are lost.

## List boxes

```cpp
constexpr std::wstring_view Rows[] = { L"Letter", L"Legal", L"A4" };
List.SetItems(Rows, 2);
List.GetOnSelectionChange().BindRuntime(Form,
	[&](Dcl::TComponent&)
	{
		if (const auto index = List.GetCurrentIndex())
			ShowPaper(*index);
	});
```

The rows are strings in the order you give them. The list does not sort, and empty and duplicate rows are allowed. Rows are addressed by their zero-based index.

`SelectionMode` is `None`, `One` (default), `MultiSimple` (each click switches a row) or `MultiExtended` (Ctrl and Shift). Changing it to a smaller mode keeps the first selected row, or clears the selection for `None`.

The selection exists twice, like the text of an edit.

- `GetCurrentIndex()`, `GetCurrentIndices()` and `IsCurrentSelected(Index)` return what the user sees.
- `GetSelectedIndex()`, `GetSelectedIndices()` and `IsSelected(Index)` return what your program has set and what the form stores.

`SetSelectedIndex`, `SetSelectedIndices` and `SetSelected` set both. `SetItems` replaces the rows and takes the new selection as an argument. Without one, nothing is selected.

`OnSelectionChange` runs when the user or an assistive program changes the selection. Changes from code raise no event.

`HorizontalExtent` is the width of the rows in logical pixels. When it is wider than the list, a horizontal scroll bar appears. The default 0 shows none.
