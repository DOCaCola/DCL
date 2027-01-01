# Property grid

`TPropertyGrid` in `<dcl/windows_property_grid.hpp>` shows names and values in two columns and lets the user edit each value in place. It suits settings and object properties. There are two ways to fill it:

- **With your own rows**, described here
- **With the properties of a component**, by setting a target, see [Property grid for a component](property-grid-usage.md)

```cpp
auto& Grid = Form.Create<Dcl::TPropertyGrid>();
Grid.Parent = &Form;
Grid.Align = Dcl::TAlign::Client;

std::vector<Dcl::TPropertyGridRow> Rows(3);
Rows[0].Key = "name";
Rows[0].Name = L"Name";
Rows[0].Category = L"Contact";
Rows[0].CueText = L"First and last name";
Rows[1].Key = "floor";
Rows[1].Name = L"Floor";
Rows[1].Category = L"Office";
Rows[1].Value = L"4";
Rows[1].Presentation = Dcl::TPropertyGridPresentation::Slider;
Rows[1].Max = 12;
Rows[2].Key = "remote";
Rows[2].Name = L"Works remotely";
Rows[2].Category = L"Office";
Rows[2].Value = L"false";
Rows[2].Presentation = Dcl::TPropertyGridPresentation::CheckBox;
Grid.Rows = Rows;

Grid.GetOnAccepted().BindRuntime(Form,
	[&](Dcl::TComponent&)
	{
		const auto* Row = Grid.GetSelectedRow();
		SaveSetting(Row->Key, Row->Value);
	});
```

The grid keeps the rows and stores every accepted value in `Value`. The Gallery page Property inspector shows all kinds of rows.

## Rows

| Field | Meaning |
| --- | --- |
| `Key` | Your name for the row. It must be unique and not empty. |
| `Name`, `Value`, `Description` | The two columns and an explanation. The grid does not show the description itself, read it in `OnSelectionChange`. |
| `Category` | Heading for a row at the top level. An empty category appears as Misc. |
| `Parent` | Key of the row this one belongs to. The parent needs `Editor = TPropertyEditorKind::Parent`. `Expanded` (default true) says whether it is open. |
| `Editor` | `Text` (default), `Choice`, `Parent`, `Dialog` or `Reference` |
| `ReadOnly` | The value can be selected but not changed. |
| `Mixed` | The value differs between several objects. The editor starts empty, and leaving it untouched changes nothing. |
| `NonDefault` | Draws the value in bold. |
| `CueText` | Gray text while the value is empty |
| `ImageIndex`, `CategoryImageIndex` | Images from the `Images` list of the grid, for the row and for its category heading. The default -1 leaves the space empty. |

`SetRows` replaces all rows and throws if a key is missing or occurs twice, or if a parent is missing. `GetRows()` returns a copy in your original order. To change one row, take it from the copy, change its value or state and pass it to `UpdateRow`. The grid keeps the other rows, the selection and an open editor in another row. Use `SetRows` to add or remove rows or change the kind of editor, and `SetExpanded` to open or close a row. `Clear()` removes all rows.

`FindRow(Key)` and `GetSelectedRow()` return a pointer that is valid until the rows change next. Remember the key, not the pointer.

### Lists

For `Choice`, fill `Choices` with pairs of a label and a token, and set `ChoiceToken` to the token of the current value. Several choices can have the same label, but each token must be different. `Reference` works the same way and is meant for objects.

Set `Preview` to `Color` or `Image` to draw a small picture before the value, given in `PreviewColor` or `PreviewImage`. `ChoicePreviews` contains one picture for each choice.

### Check boxes, sliders and buttons

`Presentation` shows a value without a text field. Changes follow the same rules as typed values and raise the same events.

| `Presentation` | Value | Use |
| --- | --- | --- |
| `CheckBox` | `true` or `false` | Click or Space |
| `Slider` | Integer from `Min` (default 0) to `Max` (default 100) in steps of `Step` (default 1) | Drag, or Left and Right. F2 allows typing. |
| `Buttons` | Integer that contains the pressed buttons | Click, or Left and Right to choose and Space or Enter to press |

Each entry in `Buttons` has a `Caption`, an `Image` or a `Glyph` (`Bold`, `Italic`, `Underline`, `Strikeout`), and a `Hint`. A button without a visible caption needs the caption or hint for screen readers. If `Bit` is a single bit such as 1, 2 or 4, the button switches this bit of the value. If `Bit` is 0, the button is a command and raises `OnButtonClick` with the key of the row and the index of the button.

### Files, folders and dialogs

Set `Path` of a text row to `File` or `Folder` to add a button that opens the Windows dialog. The user can still type the path.

A row with `Editor = Dialog` shows a summary in `Value` and opens a window for the value in `DialogValue`. Built-in dialogs exist for text lists, dates and times, colors, fonts, pens, brushes, status bar panels, file filters and more. For dates, `CivilLimits` sets the allowed range. Images need additional settings, and for everything else you can show your own window, see [Dialogs](property-grid-usage.md#dialogs).

## Accept values

The user accepts a value with Enter, by choosing from a list or by leaving the field. Escape restores the old value. Then:

- If the value has changed, `OnAccepted` runs. An unchanged value raises nothing.
- If the value is refused, the text stays in the field, `OnError` runs and `GetError()` returns the reason.

To check values or write them to your data, override `AcceptValue`:

```cpp
class TSettingsGrid final : public Dcl::TPropertyGrid
{
public:
	explicit TSettingsGrid(Dcl::TConstructionKey Key)
		: TPropertyGrid(Key)
	{
	}

protected:
	Dcl::TPropertyAcceptResult AcceptValue(const Dcl::TPropertyGridEdit& Edit) override
	{
		if (Edit.Key == "name" && Edit.Text.empty())
			return { false, L"Enter a name." };
		return TPropertyGrid::AcceptValue(Edit);
	}
};
```

`Edit` contains the text, the index of the choice or the dialog value, and in `Cause` what led to it. The base function stores the value in the row.

`BeginEdit()`, `AcceptEdit()` and `CancelEdit()` do the same from code. `HasPendingEdit()` tells whether an editor is open. Call `AcceptEdit()` before you save, and stop if it returns false.

## Keyboard

| Key | Effect |
| --- | --- |
| Up, Down, Home, End, Page Up, Page Down | Selects a row |
| Left, Right | Closes and opens a row. Left on a row inside goes to its parent. |
| Ctrl+Enter | Opens or closes a row |
| Enter, F2, Tab | Edits the value |
| F4, Alt+Down | Opens the list or the file dialog |
| Tab, Shift+Tab while editing | Accepts and goes to the next or previous value that can be edited, and leaves the grid after the last |
| Escape | Discards the input |
| Ctrl+Left, Ctrl+Right | Moves the line between the columns |

## Sort and filter

`SetPropertySort` chooses between `Categorized` (default, headings with sorted rows), `Alphabetical` and `Unsorted` (your order without headings).

`SetPropertyNameFilter(L"width !max, caption")` shows only rows whose names match. Words separated by spaces must all occur, `!` excludes a word and a comma separates alternatives. Upper and lower case do not matter. The parents of a match stay visible. An empty text shows all rows again. If an open edit would be hidden, the grid accepts it first. If that fails, the filter does not change and the function returns false.

`SelectRow(Key)` returns false for a row that is filtered out. `GetRowCount` and `FindRow` include all rows.

## Appearance

- `SetDivider` sets the width of the name column in logical units. The default is 120.
- `GetRowHeightPixels()` and `GetRowRect(Key)` return the size and place in pixels, and nothing while the window does not exist or the row is hidden.
- `BackgroundColor` and `TextColor` replace the colors.

The form stores the divider, the sort order, the image list, the target, the colors and the usual control properties and events. Rows, selection, filter, open rows and scroll position belong to the running program. Fill the grid after the form was loaded.

## Accessibility

Screen readers get the rows with name and value, their check boxes, sliders and buttons, and can edit them. Give the grid an `AccessibleName`. Images beside the names are not announced.
