# Property grid for a component

A [property grid](windows-property-grid-usage.md) can show the properties of a component by itself. Set the component as its target:

```cpp
Grid.Target = Dcl::TComponentRef<Dcl::TComponent>(Button);
Grid.GetOnAccepted().BindRuntime(Form,
	[&](Dcl::TComponent&)
	{
		LogChange(Grid.GetSelectedKey());
	});
```

The rows come from the [metadata](metadata-initialization.md) of the class. The user's changes go directly to the component and raise its events. You can also set `Target` in the designer.

## Target

- An empty reference ends the connection and leaves an empty grid for your own rows. While a target is set, `SetRows`, `GetRows`, `UpdateRow` and `Clear` throw.
- The target can be in another form of the program. A target stored in a form file must be in the same form.
- A property grid can show another property grid, up to 32 in a chain. A circle is refused.
- When the target is deleted, the rows disappear.
- For components from a package, create the grid with the class set of the package, see [Runtime traits and inspection](component-packages-usage.md#runtime-traits-and-inspection).

After your code has changed the component, call `RefreshView()` to show the new values.

In the designer, a grid with a target shows its rows as a preview.

## Rows

A property can be edited if it is stored in the form and its class supports [prepared edits](prepared-property-edits.md). All others are read-only, as are the owner and the parent.

The grid chooses the editor from the type of the property:

| Property | Editor |
| --- | --- |
| Boolean value | Check box |
| Named values | List |
| Set of flags | One button for each flag |
| Number with limits | Slider, for example for `Position` of a track bar. For `TNumericUpDown` and `TNumberBox`, `Value` gets a slider if the limits and the step are integers. |
| Reference | List of the components that fit |
| Color, image index | List with previews, and a dialog |
| Font | Name, size and style as separate rows, and a dialog |
| Text list, image list, columns and other lists | Dialog |
| Checked items of a `TCheckComboBox` | One check box for each item, and a dialog |

Changing the font style of a control that uses the font of its parent gives it a font of its own.

To show images beside the rows, set `Images` and handle `OnGetRowImage`. The argument contains the key, the category and the name of the property. Set its `ImageIndex`. For a category heading, the name is empty and the key starts with `category:`. The texts in the argument are valid only during the event.

If another part of the program changes the same property while the user is editing it, the grid discards the input and says so. Changes of other properties do not disturb it. If a list of images is changed, the image indexes that use it are adjusted, see [Edit image lists](image-remap.md).

### Choices of a reference

The rows of references do not contain their choices in `Choices`, because finding them can take time in a large form. The grid looks them up when the user opens the list. In code, call `ResolveChoices(Key)`. It returns a new list on each call and throws for a row without choices.

## Dialogs

The grid opens the built-in dialogs itself. Override `EditDialog` to add settings or show your own window. Two kinds of values in your own rows need this:

- **Images** need `ImageOptions` with the size, color depth and the current images.
- **List data** (`TListDataEditValue`) has no built-in window for your own rows.

```cpp
class TApplicationGrid final : public Dcl::TPropertyGrid
{
public:
	explicit TApplicationGrid(Dcl::TConstructionKey Key)
		: TPropertyGrid(Key)
	{
	}

	Dcl::TImageListDialogOptions ImageOptions;

protected:
	Dcl::TPropertyDialogResult EditDialog(const Dcl::TPropertyDialogRequest& Request) override
	{
		auto Prepared = Request;
		if (const auto* Row = FindRow(Request.Key); std::holds_alternative<Dcl::TImageListEditValue>(Row->DialogValue))
		{
			Prepared.ImageOptions = ImageOptions;
			Prepared.ImageOptions->Mode = Dcl::TImageListDialogMode::Edit;
		}
		return TPropertyGrid::EditDialog(Prepared);
	}
};
```

`ImageOptions.Images` must be the same pictures as in the row. To choose a picture, use a row with an integer as `DialogValue`, the mode `Choose` and the matching `SelectedIndex`.

For your own window, read `Request.DialogValue` and show the window. When the user presses OK:

1. Check that `Request.Current()` is true. It is false if the row has changed in the meantime.
2. Call `Request.TryAccept(Value)` once. If the value is refused, show the error text and keep the window open.
3. If it was accepted, close the window and return `{ TModalResult::Accepted, Value }` with the same value. Returning `Accepted` without this call is an error.

After Cancel, return an empty result.

### Edit lists of texts

The dialog for text lists has one line for each item. Empty lines are empty items. An empty field means a list without items. **Clear list** removes everything. If several objects have different lists, the field starts empty, and OK is available after the first input.
