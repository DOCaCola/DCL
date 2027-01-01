# Windows dialogs

DCL offers these ready-made dialogs:

| Task | Use |
| --- | --- |
| Choose files or folders | `TFileOpenDialog`, `TFileSaveDialog` |
| Choose files with extra checks, a picture preview or a text encoding | The [classic dialogs](#classic-dialogs) |
| Choose a font, color, printer or page setup, or find and replace text | The [classic dialogs](#classic-dialogs) |
| Ask whether to save changes | `AskSaveChanges` |
| Show a short message | `TApplication::MessageBox` |
| Show a message with command links, progress, details or several pages | `TTaskDialog` |
| Edit a string list, images, status panels or file filters | The [value editors](#value-editors) |

File, folder and drive lists that you place on your own form are described in [File lists on a form](#file-lists-on-a-form).

The dialogs are modal, except for find and replace. The owner form must have a window, so show the form before you call `Execute`. While a modal dialog is open, the owner and its other windows accept no input, and opening the same dialog again throws an exception. If the owner is destroyed, the dialog closes and counts as cancelled.

## Open and save files

Include `dcl/windows_dialogs.hpp` and link `Dcl::Windows`.

```cpp
auto& Dialog = Form.Create<Dcl::TFileOpenDialog>();
Dialog.SetFilters(Dcl::TFileDialogFilterCollection(std::array{ Dcl::TFileDialogFilter{ L"Text files", L"*.txt;*.log" } }));
Dialog.DefaultExtension = L"txt";
if (auto Path = Dialog.Execute(Form))
	OpenDocument(*Path);
```

`Execute` returns the absolute path of the first chosen file, or an empty optional if the user cancels. Any other failure throws `std::system_error`. The dialog only chooses a path. Reading and writing the file is up to you.

| Property | Meaning |
| --- | --- |
| `Title` | Empty uses the Windows title. |
| `FileName` | The initial text. `Execute` does not change it. |
| `InitialFolder` | An absolute folder, or empty for the Windows default. An invalid folder makes `Execute` fail. |
| `DefaultExtension` | The extension without a dot that is added to a typed name. Empty adds none. |
| `FilterIndex` | The zero-based filter to start with. `SetFilters` sets it to zero. Without filters, all files are allowed. |
| `PathMustExist` | Default true. |
| `FileMustExist` | Default true. Open dialog only. |
| `OverwritePrompt` | Default true. Save dialog only. |
| `AllowMultiSelect`, `PickFolders` | Default false. Open dialog only. With `PickFolders`, filters and extension have no effect. |
| `AddToRecent` | Default true. Windows adds the file to the recent documents. |
| `ClientGuid` | Gives this dialog its own remembered folder and size. |

`Files` holds all chosen paths in the order Windows returned them:

```cpp
Dialog.AllowMultiSelect = true;
if (Dialog.Execute(Form))
	for (const auto& Path : Dialog.GetFiles())
		OpenDocument(Path);
```

Cancelling keeps the previous contents of `Files`, so check the return value first. The next successful `Execute` replaces the list.

A filter pattern is a list of file name patterns separated by semicolons, without folders. The form stores the settings but not the chosen files. In the form file, `ClientGuid` is written in lowercase without braces.

## Ask to save changes

```cpp
switch (Dcl::AskSaveChanges(Form, {}))
{
	case Dcl::TQuestionResult::Save:
		return SaveDocument();
	case Dcl::TQuestionResult::DontSave:
		return true;
	default:
		return false;
}
```

The dialog has the buttons Save, Don't Save and Cancel. `TQuestionOptions` sets `Title`, `Instruction`, `Content` and the `Default` button. Esc and the close button return `Cancel`. `Aborted` means that the owner went away while the question was open.

The button texts are always English. Use a [task dialog](#task-dialogs) if you need other texts.

## Message box

```cpp
if (App.MessageBox(L"Discard changes?", L"Document", MB_YESNO | MB_ICONQUESTION) == IDYES)
	DiscardChanges();
```

The box belongs to the active form. Without flags it shows an OK button. The result is the Windows button ID.

## Task dialogs

Include `dcl/windows_common_dialogs.hpp`.

```cpp
auto& Dialog = Form.Create<Dcl::TTaskDialog>();
Dialog.Caption = L"Print";
Dialog.Title = L"The printer is out of paper";
Dialog.Text = L"Add paper and try again, or choose another printer.";
Dialog.MainIcon = Dcl::TTaskDialogIcon::Warning;
Dialog.Options = TDF_USE_COMMAND_LINKS | TDF_ALLOW_DIALOG_CANCELLATION;
Dialog.CommonButtons = TDCBF_CANCEL_BUTTON;
Dialog.Buttons = Dcl::TStringList(std::array<std::wstring_view, 2>{ L"Try again", L"Choose another printer" });
if (Dialog.Execute(Form) && Dialog.ModalResult == 100)
	PrintAgain();
```

`Execute` returns true whenever the dialog was shown and closed. Read the choice from `ModalResult`. Standard buttons have their Windows IDs, such as `IDOK`. Your own `Buttons` have the IDs 100, 102, 104 and so on in their order, and `RadioButtons` have 101, 103, 105 and so on. `RadioButton` returns the chosen radio button and `Verified` the state of the check box from `VerificationText`.

`Caption` is the window title, `Title` the main instruction and `Text` the content. `ExpandedText` adds a part that the user can expand, and `FooterText` adds a footer. `Options` takes the `TDF_` flags of the Windows API and defaults to `TDF_ALLOW_DIALOG_CANCELLATION`. `CommonButtons` takes the `TDCBF_` flags and defaults to OK and Cancel. `DefaultButton` defaults to `IDOK`.

`MainIcon` and `FooterIcon` are `None`, `Information`, `Warning`, `Error` or `Shield`. The main icon defaults to `Information` and the footer icon to `None`. `CustomMainIcon` and `CustomFooterIcon` each take one picture, which can have variants for different scale factors, and replace the standard icon.

### Events

| Event | When |
| --- | --- |
| `OnButtonClicked` | A button was pressed. Set the second argument to false to keep the dialog open. |
| `OnRadioButtonClicked` | A radio button was chosen. |
| `OnVerificationClicked` | The check box changed. |
| `OnExpanded` | The details were opened or closed. |
| `OnHyperlinkClicked` | A link was clicked. Links need `TDF_ENABLE_HYPERLINKS`, and the argument is the target of the link. |
| `OnTimer` | About every 200 milliseconds, with the elapsed time in milliseconds. Set the second argument to true to restart the count. |
| `OnShow`, `OnClose` | The page is ready, or the dialog has closed. |

The timer runs only if `OnTimer` has a handler when the page opens, or if `Options` contains `TDF_CALLBACK_TIMER`.

### Change an open dialog

These changes show at once: `Caption`, `Title`, `Text`, `ExpandedText`, `FooterText`, `FooterIcon` and the progress properties. A footer or expandable part must already have text when the page opens. Other settings apply the next time the page opens.

```cpp
Dialog.Options = TDF_SHOW_PROGRESS_BAR | TDF_ALLOW_DIALOG_CANCELLATION;
Dialog.GetOnTimer().BindRuntime(Form,
	[&](Dcl::TComponent&, unsigned, bool&)
	{
		Dialog.ProgressPosition = Copy.GetPercent();
		if (Copy.IsFinished())
			Dialog.Close(IDOK);
	});
```

- `TDF_SHOW_PROGRESS_BAR` shows a normal progress bar, and `TDF_SHOW_MARQUEE_PROGRESS_BAR` a moving one. You can switch between them while the dialog is open.
- `ProgressMax` defaults to 100. `ProgressState` is `Normal`, `Error` or `Paused`. `MarqueeSpeed` is in milliseconds, and zero uses the Windows default.
- `SetButtonEnabled(Id, Enabled)` and `SetButtonElevationRequired(Id, Required)` change a button. `DisabledButtons` and `ElevationRequiredButtons` store the same settings in the form. The shield is only a visual cue.
- `Close(Id)` presses the button with that ID, so `OnButtonClicked` can still keep the dialog open.

### Several pages

Create one `TTaskDialog` per page. In a button handler, call `Navigate(NextPage)` on the open page. The next page appears in the same window, raises its own `OnShow` and receives the events from then on. The original `Execute` returns when the window closes. The first page and the last page then both have the result.

## Classic dialogs

Include `dcl/windows_common_dialogs.hpp`. `Execute` returns true if the user accepted, and the dialog's properties then hold the choice. Each dialog has `OnShow` and `OnClose`.

- `TOpenDialog` and `TSaveDialog` choose files. `TOpenPictureDialog` and `TSavePictureDialog` add a preview, and `TOpenTextFileDialog` and `TSaveTextFileDialog` a list of encodings.
- `TFontDialog` and `TColorDialog` choose a font or a color.
- `TPrintDialog`, `TPrinterSetupDialog` and `TPageSetupDialog` choose print settings.
- `TFindDialog` and `TReplaceDialog` stay open while the user works in the form.

`Options` takes the flags of the matching Windows dialog, such as `OFN_ALLOWMULTISELECT`. The inspector shows them by name.

### File dialogs

These dialogs differ from `TFileOpenDialog` in a few points. `Filter` is one string of caption and pattern pairs, for example `Text files|*.txt|All files|*.*`. `FilterIndex` starts at 1. After a successful `Execute`, `FileName` and `FilterIndex` contain the user's choice, and `Files` contains all chosen files.

Bind `OnCanClose` to check the chosen or typed name. Set its argument to false to keep the dialog open.

Bind `OnIncludeItem` to hide entries in the file list:

```cpp
#include <shobjidl.h>

Dialog.GetOnIncludeItem().BindRuntime(Form,
	[](Dcl::TComponent&, IShellItem& Item, bool& Include)
	{
		SFGAOF Attributes{};
		if (SUCCEEDED(Item.GetAttributes(SFGAO_FOLDER | SFGAO_READONLY, &Attributes)))
			Include = (Attributes & SFGAO_FOLDER) || !(Attributes & SFGAO_READONLY);
	});
```

`Include` is true at the start of each call. The item is valid only during the call. `IShellItem::GetDisplayName` with `SIGDN_FILESYSPATH` returns its path, which you free with `CoTaskMemFree`. Virtual items may have no path. Windows always shows the folders used for navigation. Hiding an entry does not stop the user from typing its name, so also check the name in `OnCanClose`.

### Find and replace

`Execute` opens the window and returns at once. `OnFind` runs for each search, with `FindText` and `Options` already updated. `TReplaceDialog` also has `ReplaceText` and `OnReplace`, and `Options` tells whether to replace one match (`FR_REPLACE`) or all (`FR_REPLACEALL`). `CloseDialog()` closes the window. A text can have up to 32,767 characters.

```cpp
auto& Find = Form.Create<Dcl::TFindDialog>();
Find.GetOnFind().BindRuntime(Form,
	[&](Dcl::TComponent&)
	{
		SearchNext(Find.FindText, (Find.Options & FR_MATCHCASE) != 0);
	});
Find.Execute(Form);
```

## Value editors

These modal windows edit one value and return it. The designer uses them for its properties, and an application can open them at runtime. They are created in code and do not appear in the toolbox.

| Class | Edits |
| --- | --- |
| `TStringListDialog` | A string list, one entry per line. Empty and repeated lines are kept. |
| `TImageListDialog` | The pictures of an image list, or the choice of one picture. |
| `TStatusBarPanelsDialog` | The panels of a status bar. |
| `TFileFiltersDialog` | The filters of a file dialog and the selected filter. |

```cpp
auto& Editor = Form.Create<Dcl::TStringListDialog>();
Dcl::TStringListDialogOptions Options;
Options.Title = L"Recipients";
Options.Value = Recipients;
Options.Accept = [](const Dcl::TStringList& Value) -> Dcl::TStringListAcceptResult
{
	if (Value.GetCount() == 0)
		return { false, L"Enter at least one recipient." };
	return {};
};
if (auto Result = Editor.Execute(Form, Options); Result.Value)
	Recipients = *Result.Value;
```

`Accept` is optional. It runs when the user presses OK. Return false with a message to keep the window and the text open. `Current` is also optional. Return false from it when the value being edited no longer exists, and the window closes without a result. `Value` in the result is set only when the user accepted.

`TImageListDialog` adds PNG files, replaces, removes and moves pictures. When pictures are removed or moved, its result contains a map from the old to the new indices, so that you can update stored image indices. See [Changing an image list and its indexes together](image-remap.md). Set `ProfileEditable` to let the user change the size and color depth. Use `TImageListDialogMode::EditShared` for lists used by other documents. The user must confirm a move or removal that changes an existing index. In `TImageListDialogMode::Choose` the window returns the index of one picture, or -1 for none.

## File lists on a form

`TDriveComboBox`, `TDirectoryListBox`, `TFileListBox` and `TFilterComboBox` form a small file browser on your own form. Include `dcl/windows_file_controls.hpp`.

Link them from left to right: `TDriveComboBox.DirList` refers to the folder list, and `TDirectoryListBox.FileList` and `TFilterComboBox.FileList` refer to the file list. A new drive then updates the folder list, a new folder updates the file list, and a new filter changes the file list's `Mask`. Changing the folder does not change the working directory of the process.

`TFileListBox.Mask` takes one or more patterns separated by semicolons. A file that matches several patterns is listed once. Folders come first and are shown in brackets. `FileName` returns the full path in its original spelling.

`FileType` selects which files appear. The default `Normal` includes read-only and archived files. A hidden file, a system file or a folder appears only if all of its special attributes are selected, so a hidden folder needs `Hidden` and `Directory`:

```cpp
Files.Mask = L"*.txt;*.log";
Files.FileType = Dcl::TFileType::Normal | Dcl::TFileType::Hidden;
```

Without `Normal`, only files with at least one of the selected attributes appear. For example, `ReadOnly | Archive` lists files that have either. `None` lists nothing. Windows never returns entries for `VolumeID`.

Set `ShowGlyphs` to show an icon for each file. The default is false. Folder and drive lists always show icons.

`TFileListBox.FileEdit` refers to an edit that shows the selected name or the mask. `TDirectoryListBox.DirLabel` refers to a label that shows the current folder. Assigning either one updates the linked control at once. In the designer, the edit and the label keep the text you gave them.

## COM on the UI thread

Some dialogs need OLE. DCL initializes it on the UI thread the first time it is needed and releases it when the `TUiContext` closes. Release COM objects that you got from DCL before that, and balance your own calls to initialize COM. If the thread already uses the multithreaded COM model, opening such a dialog fails with `RPC_E_CHANGED_MODE`.
