# Metadata rows

`<dcl/windows_metadata_rows.hpp>` turns the [metadata of a class](metadata-initialization.md) into rows for an inspector: names, values, editors and choices. The property grid and the designer use it. You need it for two purposes:

- to give a property of your own class an editor that DCL does not have
- to build your own inspector or a list of properties

To show the properties of a component in a form, use a [property grid](property-grid-usage.md) with a target. It does all of this itself.

## Editors for your own properties

Numbers, texts, Boolean values, named choices and references need nothing. For the other built-in value types, choose one of the editors in `TStockPropertyPresentation`, see [Editors for compound values](component-packages-usage.md#editors-for-compound-values).

For your own editor, derive from `TMetadataPropertyProvider`. `DoPrepare` describes the row and `DoConvert` turns the result of a dialog into property values. This one shows a number as a slider:

```cpp
#include <dcl/windows_metadata_rows.hpp>

class TPercentPresentation final : public Dcl::TMetadataPropertyProvider
{
protected:
	Dcl::TMetadataEditorContext DoPrepare(const Dcl::TMetadataPresentationSource&, const Dcl::TPropertyDescriptor&) const override
	{
		Dcl::TMetadataEditorContext Context;
		Context.IntegerRange = Dcl::TMetadataIntegerRange{ 0, 100, 5 };
		return Context;
	}

	Dcl::TMetadataPatchResult DoConvert(const Dcl::TPropertyDescriptor&, const Dcl::TPropertyDialogValue&) const override
	{
		return { {}, L"This property has no dialog." };
	}
};
```

Attach it with `MakeProperty<…>(…).WithPresentation(std::make_shared<TPercentPresentation>())`.

`DoPrepare` can set these fields of `TMetadataEditorContext`. Leave out what should stay as usual.

| Field | Effect |
| --- | --- |
| `IntegerRange` | Limits and step of a slider |
| `Choices` | The values offered in a list |
| `DisplayName`, `Description`, `DisplayValue` | Texts of the row |
| `ReadOnlyReason` | Makes the row read-only and says why |
| `Hidden` | Leaves the row out |
| `SingleSelection` | Shows the row only when one object is selected |
| `Editor`, `DialogValue` | Kind of editor and the value for its dialog |
| `ImageOptions`, `CivilLimits`, `FontOptions`, `ColorOptions`, `ListKind` | Settings for the image, date, font, color and list dialogs |
| `Members` | Parts of the value that appear as rows below it. Override `DoWithMember` to put a changed part back into the value. |

`Source` gives access to the other properties of the same object. `Read(Property)` returns a value. `Follow({ Kind, Property })` goes to the owner or to the target of a reference and returns null if there is none. An image index, for example, finds the pictures of its list this way.

`DoConvert` returns the values to set, or an error text that is shown to the user. It can set several properties of the class together. Neither function may change an object, because the value is only set when the user accepts it. They run in the designer as well as in a program.

If changing an image list should also renumber the image indexes that use it, return `ImageRemap`. [Edit image lists](image-remap.md) describes how to apply it.

## Read rows yourself

```cpp
void ListProperties(const Dcl::TMetadataPresentationSource& Source)
{
	const std::array Objects{ Dcl::CaptureMetadataRows(Source) };
	const Dcl::TMetadataRows Rows(Objects);
	for (const auto& Plan : Rows.GetRows())
		AddLine(Plan.GetRow().Name, Plan.GetRow().Value);
}
```

Derive from `TMetadataPresentationSource` to connect your objects. `GetType()` returns the class description, `Read` and `Follow` work as above. A reference is read as `TMetadataReferenceValue` with a label, a token that identifies the target and the possible targets.

If you pass several objects, `TMetadataRows` contains the properties they have in common. Rows with different values have `Mixed` set, and lists offer only the choices that fit all objects.

| `TMetadataRowOptions` | Default | Meaning |
| --- | --- | --- |
| `Policy` | `Runtime` | `Runtime` includes the properties of a running object. A property can be edited if it supports [prepared edits](prepared-property-edits.md). `Document` contains only what a form file stores. Use the same policy for `CaptureMetadataRows`. |
| `Groups` | true | Expandable rows for values with several parts |
| `ReferenceChoices` | `Prepared` | `OnDemand` leaves the targets of references out until you ask for them, which is faster for large forms. |

`Convert(Key, Text, Choices, Choice, ObjectIndex)` turns an input into a value and `ConvertDialog(Key, Value, ObjectIndex)` the result of a dialog. Both return either the value or an error text. For several objects, call them for each one with its index, because the unchanged parts of a value can differ.

The rows refer to the class descriptions. Keep a loaded package and your component set alive as long as you use them.
