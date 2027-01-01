# List data dialog

`TListDataDialog` (`dcl/windows_list_data_dialog.hpp`) lets the user edit the columns, items, groups or icon spacing of a [list view](windows-list-view-usage.md) in a modal window. It is the editor the designer uses, and applications can show it too.

```cpp
Dcl::TListDataDialogOptions Options;
Options.Kind = Dcl::TListDataEditorKind::Columns;
Options.Draft = Dcl::MakeListDataDraft(Initial);
auto Editor = Dcl::MakeComponent<Dcl::TListDataDialog>(Dcl::TConstructionContext(Owner.GetContext()), Options);
auto Result = Editor->Execute(Owner);
if (Result.Result == Dcl::TModalResult::Accepted)
	Initial = std::move(*Result.Value);
```

`Owner` is the form the dialog belongs to, and its window must exist. A dialog object can run once. Create another one to show the dialog again.

## Options

- `Kind` selects `Columns`, `Items`, `Groups` or `Spacing`.
- `Draft` is the data to edit and is required. `MakeListDataDraft` creates it from your value and checks the same rules as the list view.
- `TargetName` is added to the default title. `Title` replaces the title.
- `Images` holds the small and the large image list, in this order, for choosing item images. The dialog shows its own copies. If a source list changes or is destroyed while the dialog is open, the changes can no longer be accepted.
- `Current` is a function that tells whether the thing being edited is still there. Return false to make the dialog refuse OK.
- `Accept` receives the edited value when the user presses OK. Return success, or a message that explains the refusal, and the dialog stays open. Without it, OK closes the dialog and `Execute` returns the value.

Cancel returns no value. An invalid entry shows a message, and the last valid data stays in place until the field is corrected.

## Your own rules

Derive from `TListDataDraft` to add checks of your own. A draft does not change. `GetValue()` returns its data and must not throw. `DoPrepare` receives an edited value and returns either a new draft or a message that explains why the value is refused. It must not change your live data. Everything the draft refers to must exist until the dialog has closed.
