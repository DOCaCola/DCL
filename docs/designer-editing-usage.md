# Editing model

`TEditingSession` in `<dcl/designer_editing.hpp>` holds a form document while it is being edited, with selection, undo and redo. Every change is checked as a whole, so the document always stays valid. The DCL designer works with it. Use it for your own form editor or for a tool that changes form files.

It works only with the document and creates no components or windows. To show the form, see [Design surface](native-design-surface-usage.md). Link `Dcl::DesignerCore`.

```cpp
#include <dcl/designer_editing.hpp>

Dcl::TEditingSessionOptions Options;
Options.InitiallySaved = true;
Dcl::TEditingSession Session(Document, Catalog, Options);

auto Edit = Session.BeginEdit("Change button");
const std::array Patch{ Dcl::TFormProperty("Geometry", Dcl::TControlGeometry{ Dcl::TChildGeometry{ { 12, 16 }, 120, 32 } }) };
Edit.SetProperties(ButtonId, Patch);
Edit.Rename(ButtonId, "ApplyButton");
Edit.SetEventSymbol(ButtonId, "OnClick", "OnApply");
Session.Commit(std::move(Edit));
```

`Document` is a `TFormDocument`, see [Form files](form-codec-usage.md), and `Catalog` the classes it may use. The IDs are those of the components in the document.

| `TEditingSessionOptions` | Default | Meaning |
| --- | --- | --- |
| `HistoryLimit` | 500 | Number of steps that can be undone. Must be greater than 0. |
| `InitiallySaved` | false | The document comes from a file, so it does not count as modified. |
| `DocumentPolicy` | `Strict` | Whether classes that the catalog does not contain are allowed, see [Forms with unknown classes](unknown-class-preservation.md) |
| `Limits` | | Limits for reading form files |

## Change the document

`BeginEdit(Label)` returns a draft. Make all changes that belong together in it, then pass it to `Commit`. This is one undo step with the label as its name. `Commit` returns false if nothing has changed.

| Function of `TDocumentEdit` | Effect |
| --- | --- |
| `SetProperties(Id, Patch)` | Sets the given properties and keeps the others |
| `Rename(Id, Name)` | Changes the name |
| `SetEventSymbol(Id, Event, Symbol)`, `ClearEvent(Id, Event)` | Sets or removes the name of an event handler |
| `Insert(Class, Owner, Parent, Name, …)` | Adds a component and returns its ID. By default a number is added to the name if it is taken. |
| `Delete(Ids)` | Deletes components with everything they own |
| `MoveOwner(Id, Owner, Position)` | Changes the owner |
| `SetParent(Id, Parent, Position)` | Moves a control into another container |
| `Reorder(Container, Order)` | Changes the order of the controls in a container |
| `SetResultSelection(Ids)` | What is selected after the commit |
| `SetFrameDefinition`, `RevertFrameValue` | Update an embedded [frame](form-file-usage.md#frames), or take back a changed value |

A position counts after the component was removed from its old place. Without a position it goes to the end.

A new component can be used at once in the same draft:

```cpp
auto Edit = Session.BeginEdit("Place button");
const auto PanelId = Edit.Insert("TPanel", RootId, RootId, "Panel");
const auto ButtonId = Edit.Insert("TButton", RootId, PanelId, "Button");
Edit.SetEventSymbol(ButtonId, "OnClick", "OnApply");
Session.Commit(std::move(Edit));
```

`GetDocument()` shows the draft so far and `Validate()` checks it without a commit. `Fork()` makes a copy to try something.

### Errors

- If the finished document is not valid, `Commit` throws `TFormError`. The session and the draft stay as they were, so you can correct the draft and try again.
- If a function of the draft throws, the draft can no longer be used. `IsUsable()` tells. Begin a new one.
- After another commit, undo or redo, older drafts are outdated and `Commit` throws `std::logic_error`. A draft from another session throws `std::invalid_argument`.
- Deleting a component that others still refer to makes the document invalid. Clear or change these references in the same draft.

## Selection, undo and saving

A new session has the form itself selected. `Select(Ids)` changes the selection, and the last ID is the primary component. An unknown or repeated ID throws. Selecting is not an undo step.

`Undo()` and `Redo()` return false if there is nothing to do. They also restore the selection. `GetUndoLabel()` and `GetRedoLabel()` return the names for a menu.

`IsContentModified()` compares the content with the last saved state. It is false again when the user has undone all changes. After saving, tell the session which state was written:

```cpp
const auto Saved = Session.GetSnapshot();
const auto Marker = Session.PrepareSavedMarker(Saved);
Dcl::SaveFormFile(Path, Saved.GetDocument(), Catalog);
Marker.Publish();
```

`GetSnapshot()` returns the current document. It does not change with later edits and costs little, so you can keep it.

## Follow changes

`Observe(Receiver, Listener)` calls a function after each change of the document or the selection. It returns a subscription that ends when it is destroyed.

```cpp
struct TView
{
	Dcl::TEditingSubscription Changes;

	explicit TView(Dcl::TEditingSession& Session)
		: Changes(Session.Observe(this, &TView::Changed))
	{
	}

	static void Changed(void* Receiver, const Dcl::TEditingChange& Change) noexcept
	{
		if (Change.Content)
			static_cast<TView*>(Receiver)->Update(*Change.Envelope);
	}

	void Update(const Dcl::TDocumentChangeEnvelope& Changes) noexcept;
};
```

`Content` and `Selection` tell what has changed. The envelope contains the documents before and after, and `GetChanges()` lists each changed component with the kind of change and the names of the properties and events. `GetBarriers()` reports changes for which it is simpler to rebuild the view, for example when components were added or moved to other containers.

The listener must not throw or edit the session. To collect several changes and handle them later, put them into a `TDocumentChangeBatch`.

## Copy and paste

`<dcl/designer_fragments.hpp>` copies the selected components:

```cpp
#include <dcl/designer_fragments.hpp>

const auto Fragment = Dcl::CopyComponents(Session);
const auto Result = Dcl::PasteComponents(Session, Fragment, PanelId);
for (const auto& Reference : Result.ClearedReferences)
	ReportClearedReference(Reference);
```

The copy contains everything the selected components own. Names stay if they are free, otherwise they get a number. A reference to a component outside the copy is looked up by name in the target form. If there is no match, it is cleared and listed in `ClearedReferences`. The paste is one undo step and selects the new components.
