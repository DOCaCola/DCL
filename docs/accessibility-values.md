# Accessible names, descriptions and roles

Screen readers and test tools read the controls of a form through UI Automation or its predecessor MSAA. DCL supplies the name, type, state and actions of every control. This guide shows what you still have to set. To make a control of your own accessible, see [Accessibility peers](accessibility-peers-usage.md).

```cpp
Edit.AccessibleName = Dcl::TExplicitAccessibleText{ L"Search text" };
Edit.AccessibleDescription = Dcl::TExplicitAccessibleText{ L"Searches file names and contents." };
Panel.AccessibleView = Dcl::TAccessibleViewMembership::Raw;
```

The most important rule is that every control the user can reach needs a name. Buttons, check boxes, labels and panels use their caption. Text fields, combo boxes, lists and trees have no caption. Set `AccessibleName` on them, or use a `TLabeledEdit`, which uses the text of its label. A label beside a field does not name it.

## Properties

These properties exist on every control, and except for `AccessibleView` also on tree nodes, menu items and toolbar buttons. They are stored in the form.

| Property | Default | Meaning |
| --- | --- | --- |
| `AccessibleName` | Automatic | The name that is read out |
| `AccessibleDescription` | Automatic | An additional explanation |
| `AccessibleRole` | `Auto` | The type that is announced, for example `Button` or `Link` |
| `AccessibleView` | `Content` | Whether navigation includes the control |

Name and description hold either `TAutomaticAccessibleText{}` or `TExplicitAccessibleText{ L"…" }`. An explicit empty text means that there is deliberately no name. The text must be valid Unicode without null characters, otherwise the setter throws `std::invalid_argument`. The getters return what you have set, not the automatic text. In the inspector, a dialog switches between automatic and your own text.

`AccessibleRole` changes only the announced type. It does not add actions, so a panel with the role `Button` still cannot be pressed.

`AccessibleView` controls which elements a screen reader passes through. `Content` includes the control everywhere. `Control` leaves it out when only the content is read. `Raw` also leaves it out of normal navigation, which suits panels that only arrange other controls. The children stay reachable in every case.

`TTrendGraph` has an `AccessibleValue` for a text that sums up the curve, see [Trend graphs](trend-graphs.md).

## Automatic texts

| Control | Name | Description |
| --- | --- | --- |
| Buttons, check boxes, radio buttons, labels, panels, group boxes | The caption without the `&` | The second line of a command link |
| `TLabeledEdit` | The caption of its label | |
| List, tree, tab and column headings | The text of the item | |
| Toolbar buttons, menu items | The caption, also when the bar shows only pictures | |
| Text fields, combo boxes, lists, IP address and hot key fields | None | |

The short part of `Hint`, before the `|`, becomes the help text. A mnemonic such as `&Name` is reported as the access key `Alt+N`. For a label it moves the focus to its `FocusControl`, or to the next tab stop if none is set. Shortcuts come from the action.

## What users can do

Assistive programs can operate the controls as well as read them. Their actions raise the same events as the mouse and the keyboard, so your handlers need no special case.

| Control | Actions |
| --- | --- |
| Buttons, links | Press |
| Check boxes, toolbar buttons with a check state | Toggle |
| Radio buttons, list and tree items, tabs | Select |
| Tree nodes, combo boxes, drop-down buttons, category panels | Open and close |
| Text fields | Read and set the text, unless read-only |
| Track bars, scroll bars, up-down controls | Read and set the value within its limits |
| Progress bars, status bars | Read only |
| Lists, trees, grids, scroll boxes | Scroll, bring an item into view |
| Grids | Read cells by row and column, with their headings |

Disabled and read-only controls refuse changes. In the designer, no actions are available.

### Grids

`TDrawGrid`, `TStringGrid` and `TValueListEditor` report cells and headings. Selecting a cell replaces the selection. With `RowSelect` it selects the row. Several cells can be selected only with `RangeSelect`, and only as one rectangle. Any other combination is refused.

`OnSelectCell` can refuse a selection by an assistive program as well as one by the user. `OnSelectionChange` runs for both, but not when your code sets `Row` or `Col`. [Data grid](data-grid.md#accessibility) and [List views](windows-list-view-usage.md) describe these controls.

### Menus

Windows supplies the accessible elements of native menus. Your name, role and description apply to commands and separators. For an item that opens a submenu, Windows uses its caption.

### Splitters

A splitter is announced as a pane with the description "Resize adjacent panes." Assistive programs cannot set its position. The user moves it with the arrow keys while it has the focus, see [Layout](windows-layout-usage.md#splitter).

## Check the result

Inspect.exe and Accessibility Insights show the elements of a running form. Go through the form with the Tab key and check that each stop has a meaningful name.
