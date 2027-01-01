# Form files

A `.dclForm` file describes a form or frame: its components, their properties and the names of their event handlers. The designer writes these files. This guide describes the format, and how to read and write forms in memory for your own tools. To show a form in a program, use the [generated bindings](form-bindings-usage.md) or [load the file](form-loading-usage.md).

## Structure

The file is UTF-8 JSON:

```json
{
  "version": 10,
  "root": {
    "class": "TForm",
    "name": "Main",
    "components": [
      {
        "class": "TPanel",
        "name": "Body",
        "parent": "Main",
        "properties": { "Align": "Client" }
      },
      {
        "class": "TButton",
        "name": "Apply",
        "parent": "Body",
        "properties": { "Caption": "Apply" },
        "events": { "OnClick": "ApplyChanges" }
      }
    ]
  }
}
```

`version` is the format version. DCL reads and writes version 10 only.

Every component has a `class` and a `name`. The entries under `components` belong to the component that contains them, so this nesting is the [ownership](component-core-usage.md). `parent` is separate and names the container that shows a visual component. The root and nonvisual components have no `parent`.

Names are identifiers. They must be unique within one owner, where upper and lower case count as the same, and a component of the root cannot have the name of the root. Elsewhere in the file, a component is named by its path of names below the root, joined with dots: `Apply`, or `Shipping.Street` for a component owned by `Shipping`. The root is named by its own name.

`properties` contains only values that differ from the default of the class. `events` assigns a handler name to each connected event.

Controls that overlap are stacked in the order in which they appear in the file. If the order is different, a `zOrder` object after `root` lists the children of a container from back to front. `TabOrder` is a property of its own.

A [frame](form-file-usage.md#frames) in a form has a `frame` entry with the path of its file. Its `overrides` contain the changes to components inside the frame.

## Property values

| Value | In the file |
| --- | --- |
| Text, number, Boolean | The JSON value. |
| Enumeration | The name of the member, for example `"Left"`. |
| Set | An array of member names. |
| Reference | `{"$ref":"Apply"}` or `null`. |
| Color | `"#204080"`, `"WindowText"` or `"Parent"`. |
| Font | `"Parent"`, `"SystemMessage"` or a record, see [Fonts and colors](font-color-values.md#in-a-form-file). |
| Geometry, margins, padding | A record such as `{"x":18,"width":80}` or `{"left":6}`. The units are described in [Geometry and DPI](geometry-dpi.md#documents-and-packages). |
| Set of indexes | An array of numbers in ascending order. |
| Accessible name or description | A text. `null` means automatic, `""` means deliberately empty. |
| Picture | A record with a `variants` array, one entry per size. A PNG variant has a `png` member with the file in Base64. Bitmaps and icons also store their format and size. |
| Image list | An array of pictures. |

Members inside a record begin with a lowercase letter.

The writer indents with two spaces, always writes the same form the same way and ends the file with a line break, so changes are easy to compare in version control.

## Read and write in memory

`ReadForm` turns the text into a `TFormDocument`, and `WriteForm` does the reverse. Both need a `TFormClassCatalog` that knows the classes in the form. A document is plain data. No components are created and no handlers run.

```cpp
#include <dcl/form_components.hpp>

std::string RenameButton(std::string_view Bytes)
{
	const auto Components = Dcl::GetBuiltinFormComponents();
	const auto& Catalog = Components->GetCatalog();
	auto Document = Dcl::ReadForm(Bytes, Catalog);
	for (auto& Node : Document.GetData().Nodes)
		if (Node.Name == "Apply")
			Node.Name = "ApplyButton";
	return Dcl::WriteForm(Document, Catalog);
}
```

In the document every component has an `Id`. References, parents and orders use these IDs, so renaming a component needs no other change. IDs are assigned when the file is read and are not stored. The first entry of `Nodes` is the root. Names and texts in a document are `std::string` in UTF-8.

`WriteForm` checks the document before it writes. `NormalizeForm` does the same check without writing and returns the cleaned-up document.

For a form with frames, use `ReadFormFile`, or `ReadFormSources` with a function that returns the text of a frame file. See [Read and write form files](form-file-usage.md).

## Errors

A file that is not valid throws `TFormError`. `GetDiagnostic()` returns:

| Member | Meaning |
| --- | --- |
| `Code` | The kind of error, for example `UnknownProperty` or `DuplicateName`. |
| `Path` | The place in the document. |
| `ComponentId`, `ComponentClass` | The component, if known. |
| `Expected`, `Actual` | What was required and what was found. |
| `Byte` | The position in the file for JSON errors. |
| `Cause` | The exception of a property check, if there was one. |

Unknown classes, properties, events, names and members are errors, as are duplicate keys and values that the class refuses. Tools that must keep forms with unknown classes can pass `TFormDocumentPolicy::DesignerPreserveUnknown`, see [Forms with unknown classes](unknown-class-preservation.md).

`TFormLimits` protects a program that reads files from untrusted sources. By default the file can have 16 MiB (`InputBytes`), 128 nested JSON levels, 32 nested owners, names of 128 bytes and handler names of 256 bytes. The file size can be raised, the other four only lowered. The remaining members limit the number of components, properties, events and list entries and the size of texts and pictures. They are unlimited until you set them.

## Clipboard fragments

When the designer copies components, it puts the same JSON structure on the clipboard, with the format name `DCL.ComponentFragment` and its own `version` field, also 10 at present. A `TFormFragment` can hold several components without a common root. It also records references to components that were not copied. `ReadFragment`, `WriteFragment` and `NormalizeFragment` are in `dcl/form_fragments.hpp`.
