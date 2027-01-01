# Accessibility peers for custom controls

A peer describes a component to screen readers and test tools. All DCL controls have one. Write your own when a [custom control](custom-controls-usage.md) shows a value, contains items or can be operated. For the name and description of an existing control, its properties are enough, see [Accessible names, descriptions and roles](accessibility-values.md).

DCL uses the same peer for UI Automation (UIA) and the older MSAA.

## Write a peer

Override `CreateAccessibilityPeer()` and return a class derived from `TWinControlAccessiblePeer` in `<dcl/windows_accessibility.hpp>`. The base class supplies the focus, visibility, position and caption of the window. This peer lets assistive programs read and set the `TLevelBar` from [Custom controls](custom-controls-usage.md):

```cpp
#include <dcl/windows_accessibility.hpp>

class TLevelPeer final : public Dcl::TWinControlAccessiblePeer
{
public:
	explicit TLevelPeer(TLevelBar& Control)
		: TWinControlAccessiblePeer(Control, Dcl::TAccessibleRole::Slider, true)
	{
	}

	Dcl::TAccessiblePatternSet GetPatterns(Dcl::TAccessiblePartId Part) const override
	{
		auto Patterns = TWinControlAccessiblePeer::GetPatterns(Part);
		Patterns.Add(Dcl::TAccessiblePattern::RangeValue);
		return Patterns;
	}

	void Execute(const Dcl::TAccessibleRequest& Request) override
	{
		if (Request.Operation != Dcl::TAccessibleOperation::SetRangeValue)
			return TWinControlAccessiblePeer::Execute(Request);
		static_cast<TLevelBar&>(GetControl(Request.Part)).SetLevel(static_cast<int>(std::get<double>(Request.Argument)));
	}

protected:
	Dcl::TAccessibleSnapshot ReadState(Dcl::TAccessiblePartId Part) const override
	{
		auto State = TWinControlAccessiblePeer::ReadState(Part);
		const auto& Bar = static_cast<TLevelBar&>(GetControl(Part));
		State.Range = Dcl::TAccessibleRange{ static_cast<double>(Bar.GetLevel()), 0, 100, 10, 10, false };
		return State;
	}
};

std::unique_ptr<Dcl::TAccessiblePeer> TLevelBar::CreateAccessibilityPeer()
{
	return std::make_unique<TLevelPeer>(*this);
}
```

| Function | Returns |
| --- | --- |
| `GetPatterns` | What the element can do. A pattern is a UIA term for a group of functions, such as a value or a selection. |
| `ReadState` | The texts, state and values of the element |
| `Execute` | Nothing. It carries out an action, for example `Select` or `SetRangeValue`. |
| `Children`, `Parent`, `Selection` | The elements inside, around and selected. Override them when the control has items. |
| `FocusedPart`, `GridCell`, `FindItem` | Direct access to an item of large controls |

The component owns its peer. The queries can run at any time, so they must not change the component. The peer reads the current state on every call and stores nothing.

If you override the automatic name with `AccessibleName`, the description or the role, DCL applies these properties itself. Position and size are screen pixels.

`examples/custom-meter` contains a peer for a control with a read-only value.

## State and patterns

Add a pattern in `GetPatterns` and fill in the matching fields of `TAccessibleSnapshot` in `ReadState`:

| Pattern | Fields and functions |
| --- | --- |
| `Legacy` | `Role`, `Name`, `Description`, `Enabled`. Every element has it. |
| `Invoke` | An action `Invoke` in `Execute` |
| `Value` | `Value` and `ReadOnly` |
| `RangeValue` | `Range` with value, limits, small and large step and its own read-only flag. Use a quiet NaN for steps that do not exist. Values from outside are already checked against the limits. |
| `Toggle`, `ExpandCollapse` | `Toggle` or `Expand` |
| `Selection`, `SelectionItem` | `SelectionPolicy` and the function `Selection` for the container, `Selected` for the item |
| `Grid`, `GridItem` | `Grid` with the row and column count and the function `GridCell`, `GridItem` with the position of the cell |
| `Table`, `TableItem` | `TableOrder`, `RowHeaders` and `ColumnHeaders` |
| `Scroll`, `ScrollItem` | `Scroll` with positions and visible part in percent |
| `MultipleView` | `Views` with the current view and the names of all views |
| `ItemContainer`, `VirtualizedItem` | The function `FindItem` and the action `Realize`, see [Large lists](#large-lists) |

`HelpText` is an additional explanation, such as the unit of a table cell. For a control it is the short part of `Hint`.

`View` decides whether an element appears in all UIA views (`Content`), not in the content view (`Control`) or only in the raw view (`Raw`).

## Items

Part 0 is the control itself. Get a number for every item with `NewPartId()` and connect it with the data record. The number must stay with the record when the list is sorted or scrolled, and it is never used again after the record is gone. For an unknown part, throw `std::out_of_range`.

`Children(Part)` returns the items in their order as `{ Owner, Part }`, `Parent(Part)` the way back. `Selection` returns all selected items, also those outside the visible area. `Focused` marks the item with the keyboard focus. It can be another one than the selected item. Give each item its `Bounds` in screen pixels and set `Offscreen` when it is scrolled out of view.

For a table, use the role `DataGrid` and the patterns `Grid`, `Table` and `Selection`. Its children are the rows with `SelectionItem`. The children of a row are the cells with the role `DataItem`, `GridItem` and `TableItem`. Without `FocusedPart` and `GridCell`, DCL searches all items for the focus and `Grid.GetItem` is not available. With them, large tables stay fast:

```cpp
Dcl::TAccessibleLookup GridCell(Dcl::TAccessiblePartId Part, int Row, int Column) const override
{
	if (Part != 0)
		return {};
	return { true, Dcl::TAccessibleReference{ Owner, Model.CellId(Row, Column) } };
}

Dcl::TAccessibleLookup FocusedPart(Dcl::TAccessiblePartId Part) const override
{
	if (Part != 0 || !Model.HasKeyboardFocus() || !Model.CaretId())
		return { true, {} };
	return { true, Dcl::TAccessibleReference{ Owner, *Model.CaretId() } };
}
```

`Owner` is a `TComponentRef` to the control, and `Model` your own data. A result of `{ true, {} }` means that nothing was found, `{}` that the function is not supported.

### Large lists

A list with very many rows can report only the visible, focused and selected rows as children. Give the container the pattern `ItemContainer` and each row `VirtualizedItem` and a fixed `AutomationId`.

`FindItem(Container, After, Query)` then searches all rows, beginning after the row `After` or with the first row if it is empty. The query asks for the next row or for a name, an `AutomationId`, the selected or the focused row. Finding a row does not scroll. The action `Realize` scrolls it into view.

## Actions

`Execute` runs on the UI thread. Do the same as for a click or a key, so that the events and checks are the same. Except for `Invoke`, the calling program waits for the result. `Invoke` runs later, so its handler can open a dialog. An exception from it goes to the application's error handling.

For the other actions, the exception tells the caller what went wrong:

| Exception | UIA error |
| --- | --- |
| `std::invalid_argument` | `E_INVALIDARG` |
| `std::out_of_range` | `UIA_E_ELEMENTNOTAVAILABLE` |
| `std::logic_error` | `UIA_E_INVALIDOPERATION` |

DCL itself refuses actions on a disabled element with `UIA_E_ELEMENTNOTENABLED`. Pass `FocusInternal` for part 0 to the base class.

## Report changes

After a change, call `PublishAccessibilityChanges` in the component, or `PublishChanges` in the peer:

```cpp
PublishAccessibilityChanges(std::array{ Dcl::TAccessibleChange{ 0, Dcl::TAccessibleChangeKind::Properties } });
```

| Kind | After a change of |
| --- | --- |
| `Properties` | Texts, values, patterns |
| `State` | Focus, enabled and checked state |
| `Selection` | The selection. Name the container. |
| `Structure` | The items. Name the container. |

DCL compares the new state with the last one and raises the matching UIA and MSAA events. If nothing differs, no event is raised. Report changes in the setter, so that every way to change the value is covered.
