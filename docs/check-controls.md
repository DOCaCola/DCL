# Check boxes, radio buttons and button variants

This guide covers `TCheckBox`, `TToggleBox`, `TRadioButton`, `TGroupBox`, `TRadioGroup`, `TBitBtn` and `TSpeedButton` from `dcl/windows_buttons.hpp`, and the checked lists `TCheckListBox` and `TCheckGroup` from `dcl/windows_checked_items.hpp`. `TButton` is described with the [native controls](native-controls-usage.md).

```cpp
auto& Wrap = Form.Create<Dcl::TCheckBox>();
Wrap.Parent = &Form;
Wrap.Caption = L"&Wrap lines";
Wrap.Checked = true;
Wrap.GetOnChange().BindRuntime(Form,
	[&Editor](Dcl::TComponent& Sender)
	{
		Editor.WordWrap = static_cast<Dcl::TCheckBox&>(Sender).GetChecked();
	});
```

## Events

`OnChange` runs when the user or an assistive program changes the state. `OnClick` runs for every activation, also when a selected radio button is clicked again. When both apply, the new state is in place first, then `OnChange` runs, then `OnClick`. Setting a state from code raises neither event.

## Check boxes

`State` is `Unchecked`, `Checked` or `Grayed`. `Checked` is a shortcut for the two plain states and reads false for a grayed box. The form stores `State`.

With `AllowGrayed` set, clicking goes from unchecked to grayed, then to checked and back to unchecked. Without it, clicking alternates between unchecked and checked. A box can still be stored as grayed, and the first click then checks it. `AutoCheck` defaults to true. Set it to false when your `OnClick` handler decides the state.

`TToggleBox` has the same state and events and looks like a push button that stays down.

## Radio buttons

Radio buttons with the same parent form a group. Checking one clears the others, also when their windows do not exist yet. Moving a checked radio button into a parent that already has a checked one throws `std::invalid_argument`.

Tab reaches the checked button, or the first enabled one when none is checked. The arrow keys move to the next enabled button in the group and check it. Reaching a radio button with Tab does not check it.

## Checks and actions

A check box, toggle box or radio button with an `Action` shows `Action.Checked`, and clicking it executes the action. The action's own `AutoCheck` decides whether the click toggles. For a group of actions of which only one can be checked, give them the same nonzero `GroupIndex` in one action list. See [actions](windows-commands-usage.md).

The control keeps its own state for the time after the action is removed. While an action is assigned, `SetState` and `SetChecked` throw `std::logic_error`. `SetLocalState` and `SetLocalChecked` change the control's own state. Its own `OnClick` does not run. A click on a radio button without an action is ignored while a sibling is checked through its action. Action images are not shown on check boxes and radio buttons.

## Group box

`TGroupBox` is a container with a caption. Aligned children stay below the caption and inside the frame, and the space for the caption follows the font and the DPI. An access key in the caption moves the focus to the first control inside. Use the mouse, click, enter and exit events as on other containers.

## Radio group

`TRadioGroup` creates its buttons from `Items`. The buttons belong to the control and are not components of the form. `ItemIndex` is a `std::optional<std::size_t>`, empty when nothing is selected, and the form stores that as -1. `Columns` takes 1 to 16 and fills the columns from top to bottom.

`SetItems` takes the labels and an optional index. Changing the labels without an index clears the selection. When the user selects another item, `OnSelectionChange` runs first and `OnClick` second. Clicking the selected item again raises only `OnClick`. Changing the selection through an accessibility client raises only `OnSelectionChange`.

```cpp
constexpr std::wstring_view Labels[] = { L"Portrait", L"Landscape" };
Orientation.SetItems(Labels, 0);
Orientation.Columns = 2;
```

## Checked lists

`TCheckListBox` is a list box with a check box in every row. `TCheckGroup` arranges check boxes in 1 to 16 columns (default 1). The rows are plain strings. Duplicate and empty labels are allowed, and every row is addressed by its zero-based index.

```cpp
constexpr std::wstring_view Steps[] = { L"Unpack", L"Assemble", L"Test" };
List.SetItems(Steps, {}, { 0 }, {}, { 2 }); // selected, checked, grayed, disabled
List.InsertItem(1, L"Read the manual");
List.GetOnClickCheck().BindRuntime(Form,
	[](Dcl::TComponent& Sender, int Index)
	{
		const bool done = static_cast<Dcl::TCheckListBox&>(Sender).GetCheckedIndices().Contains(Index);
	});
```

`SetItems` replaces all rows. For a check list box, pass the selected, checked, grayed and disabled rows. For a check group, pass the checked and disabled rows. Sets you leave out are empty. `InsertItem`, `DeleteItem` and `MoveItem` keep the checks and the selection with their rows. `CheckedIndices`, `GrayedIndices` and `DisabledIndices` change one set at a time. An index outside `Items` throws `std::out_of_range`, and a row cannot be both checked and grayed.

In a check list box, clicking the box or pressing Space toggles the current row. Clicking the label selects the row. A disabled row can be selected, and the user cannot change its check. `AllowGrayed` works as on a check box. After user input, `OnSelectionChange` runs first if the selection changed, then `OnClickCheck` with the row index if a check changed. `OnClick` comes last for a mouse click. `GetCurrentIndices()` is the selection the user sees. `GetSelectedIndices()` is the selection the form stores.

In a check group, `OnItemClick` runs with the row index after the check has changed, then `OnClick` runs. Disabled boxes are skipped by the mouse and the keyboard. Changes from code raise no events in either control.

In the designer, `Items` and the index sets open one window that edits the labels, checks, selection and enabled state of all rows. OK stores everything as one undo step.

## Buttons with an image

`TBitBtn.Kind` sets a caption, an image and a modal result together. The kinds are `Custom`, `OK`, `Cancel`, `Help`, `Yes`, `No`, `Close`, `Abort`, `Retry`, `Ignore` and `All`. An empty `Caption` shows the translated caption of the kind. The image comes from the action, then from `Images` and `ImageIndex`, then from the kind.

`Layout` puts the image to the left, right, top or bottom of the caption. `Margin` is the distance from the edge, and its default of -1 centers image and caption together. `Spacing` (default 4) is the distance between image and caption.

A button with the kind `Help` asks for help and a button with the kind `Close` closes the form. If you set `ModalResult`, the button finishes the dialog with that result instead.

## Modal results

`ModalResult` on `TButton` and `TBitBtn` defaults to `None`. With another value, a click on a modal form first runs `OnClick` or the action and then closes the form with that result. The handler can also set the form's result itself. On a modeless form only the handler or action runs. `TModalResult::AbortChoice` is the user's choice of an Abort button. `TModalResult::Aborted` means that the dialog was ended without a choice, for example because the program closed.

Enter and Escape press the buttons that the form names in `DefaultButton` and `CancelButton`. A focused push button takes Enter itself. Enter, Escape and Alt with an access key click a button without moving the focus to it.

## Speed buttons

`TSpeedButton` draws on its parent, has no window and cannot take the keyboard focus. Access keys in the caption work. With `GroupIndex` 0 it acts like a push button. Speed buttons with the same parent and the same positive `GroupIndex` work like radio buttons, and `Down` is the pressed state. Set `AllowAllUp` on one of them to let the user release the pressed one, which applies to the whole group. `Flat` hides the frame until the mouse is over the button.

A user change raises `OnChange` and then `OnClick`. With an action assigned, the button is down while the action is checked, and `SetLocalDown` changes the button's own state.

## Accessibility

Check boxes, toggle boxes and the rows of a check list support Toggle. Radio buttons support SelectionItem, and their parent or the radio group reports the selection. In the designer these controls show their state and do not react to clicks.
