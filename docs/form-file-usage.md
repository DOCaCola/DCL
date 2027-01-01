# Read and write form files

`SaveFormFile` and `ReadFormFile` write and read `.dclForm` files. Use them in tools, in programs that load forms at run time and in programs that save a form they built themselves. Include `<dcl/form_files.hpp>` and link `Dcl::FormFiles`. The [format](form-codec-usage.md) has its own guide.

```cpp
#include <dcl/form_components.hpp>
#include <dcl/form_files.hpp>

void SetFormCaption(const std::filesystem::path& Path, const std::string& Caption)
{
	const auto Components = Dcl::GetBuiltinFormComponents();
	const auto& Catalog = Components->GetCatalog();
	auto Document = Dcl::ReadFormFile(Path, Catalog);
	auto& Properties = Document.GetData().Nodes.front().Properties;
	std::erase_if(Properties, [](const auto& Property) { return Property.Name == "Caption"; });
	Properties.emplace_back("Caption", Caption);
	Dcl::SaveFormFile(Path, Document, Catalog);
}
```

The catalog must know every class in the form. Reading returns a `TFormDocument`, which is plain data. No components are created and no handlers run. To get a form from it, see [Load a form at run time](form-loading-usage.md). To get a document from a running form, see [Save a running form](form-capture-usage.md).

## Files and errors

The file name must end in `.dclForm`, in any combination of upper and lower case. Other names throw `std::invalid_argument`.

Saving checks the document first, so an invalid document does not touch the file. An existing file is then overwritten in place. If the disk is full or the write fails for another reason, the file can be incomplete. Keep a copy if the old content matters. Missing folders are not created.

An error from Windows throws `std::system_error` with the error code, the operation and the path. A file larger than `TFormLimits::InputBytes` throws `std::length_error`. A file with invalid content throws `TFormError`.

## Frames

A frame is a group of controls with its own `.dclForm` file, which you can place in several forms. A change to the frame file appears in all of them.

In the designer, choose **File > New frame** to create one. **Frames...** in the toolbox places it in a form. You can select the controls inside the placed frame and change their properties and events. An asterisk in the inspector marks a value that differs from the frame file. **Revert to inherited value** removes the difference. **Edit frame** opens the frame file. A form shows the changed frame after you open it again.

### In the form file

The placed frame stores the path of its file and only the differences:

```json
{
  "class": "TFrame",
  "name": "Shipping",
  "parent": "Main",
  "frame": "frames/Address.dclForm",
  "properties": { "Geometry": { "x": 16, "y": 40 } },
  "overrides": {
    "Street": { "properties": { "Text": "Market Street 1" } },
    "Submit": { "events": { "OnClick": "SendShipping" } }
  }
}
```

The path starts at the folder of the form. When you save the form in another folder, the path is adjusted. The form and its frames must be on the same drive.

`properties` and `events` apply to the frame itself, `overrides` to the components inside it. A component in a frame inside the frame is named with its full path, for example `Shipping.Street`. An event set to `null` removes the handler that the frame defines.

Controls that you add inside a placed frame belong to the form. If the frame file later loses the container they are in, the form no longer opens. Copying a placed frame copies its differences and the added controls too. Copying one control from inside a frame creates an ordinary control without a connection to the frame file.

### Handlers

A frame can have a C++ class of its own for its handlers and fields. Generate [bindings](form-bindings-usage.md) for the frame file, derive the class from the generated `Frame` and return its adapter from `Options.FrameAdapter`. The function receives the path of the frame file relative to the outermost form. Every placed frame gets its own object.

```cpp
const auto Address = DclForm_Address::MakeAdapter<TAddressFrame>();
Dcl::TCompiledFormLoadOptions Options;
Options.RuntimeAdapter = &FormAdapter;
Options.FrameAdapter = [&](const std::filesystem::path& Path) -> const Dcl::TFormRuntimeAdapter*
{
	return Path == "frames/Address.dclForm" ? &Address : nullptr;
};
```

An event that the form overrides calls the handler of the form, even if the frame has a handler of the same name.

A frame file can also be loaded on its own. `TLoadedForm::GetFrameRoot()` then returns the frame.
