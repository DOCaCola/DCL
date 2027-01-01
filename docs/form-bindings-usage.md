# Form bindings

The generator `dcl_form_bindings` turns a `.dclForm` file into a C++ header. The header creates the form, gives you a typed field for each component and connects the events to functions of your class. The form is checked when you build, and the program needs no form file at run time. This is the usual way to use a form in an application. [From the designer to an application](generated-form-example-usage.md) shows a complete project.

## Add a form to a CMake project

```cmake
include(FetchContent)
FetchContent_Declare(Dcl
    GIT_REPOSITORY https://github.com/DOCaCola/DCL.git
    GIT_TAG v0.1.0
    EXCLUDE_FROM_ALL)
FetchContent_MakeAvailable(Dcl)
add_executable(my_app WIN32 main.cpp)
dcl_use_static_runtime(my_app)
set(generated "${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>")
target_include_directories(my_app PRIVATE "${generated}")
dcl_generate_form_header(my_app
    FORM Main.dclForm
    OUTPUT "${generated}/Main.hpp")
```

This builds DCL together with your application. With an installed SDK, replace the `FetchContent` lines with `find_package(Dcl 0.1.0 EXACT CONFIG REQUIRED)`.

`dcl_use_static_runtime` links DCL into the program and selects the static C++ runtime, so the result is a single executable.

| `dcl_generate_form_header` | Meaning |
| --- | --- |
| `FORM` | The form file, relative to the source directory. |
| `OUTPUT` | The header, relative to the binary directory. Use a separate one for Debug and Release. |
| `PACKAGES` | [Component packages](component-packages-usage.md) with classes that the form uses, as DLL paths or CMake targets. |
| `DEPENDS` | Additional files that the header depends on. The generator tracks linked frames automatically. |
| `OUTPUT_ROOT` | The folder that generated files must be in. Default is the folder of the header. |
| `ALWAYS_TARGET` | A name for a target that checks the form on every build, for tools that change files without changing the time stamp. |

The generator runs again when the form, a linked frame, a package, a listed file or the SDK changes. It leaves unchanged files untouched.

## Large forms

Up to 64 KiB of combined form data stays in the header. The total includes the original JSON of the form and its linked frames, the image bytes and long text values in their compiled encoding, including embedded OLE data. Above that size the generator puts the data in a companion library such as `Main.hpp.lib`. It contains read-only x64 COFF objects. The linker can omit the JSON when the program does not use `GetSource()`.

CMake links the companion automatically, including for a form in a static library or component package. It reserves a link input even for a small form so the form can grow or shrink without changing the project. The program still runs from the executable alone. You do not distribute the companion library. Because the function links the target, your own `target_link_libraries` calls for it need a keyword such as `PRIVATE`.

## Write the form class

`Main.hpp` contains the namespace `DclForm_Main`. Derive your class from `TForm`, add the fields and write one public function for each handler name in the form:

```cpp
#include "Main.hpp"

class TMainForm final : public Dcl::TForm
{
public:
	explicit TMainForm(Dcl::TConstructionKey Key)
		: TForm(Key)
	{
	}

	DclForm_Main::Fields FormFields;

	void Handle_Apply(Dcl::TComponent&)
	{
		FormFields.Field_Status.Get()->SetCaption(L"Saved");
	}
};

void RunMain(Dcl::TUiContext& Context, Dcl::TApplication& App)
{
	const auto Adapter = DclForm_Main::MakeAdapter<TMainForm>();
	Dcl::TCompiledFormLoadOptions Options;
	Options.RuntimeAdapter = &Adapter;
	auto Loaded = DclForm_Main::Load(Context, Options);
	Loaded.GetRoot().Show();
	App.Run(Loaded.GetRoot());
}
```

- A component named `Status` becomes `FormFields.Field_Status`. All components that belong directly to the form have a field, also when they are inside a panel. For a component that belongs to another one, such as a menu item, use `GetFormComponent<T>(Owner, "File.Open")`.
- An event with the handler name `Apply` calls `Handle_Apply`. Its parameters must match the event exactly. A missing or wrong function is a compile error. Several events can share a handler if their parameters are the same.
- Names of components and handlers must be valid C++ identifiers. Renaming a component or handler in the designer renames the field or function that you have to write.

The fields are set when `Load` returns. In the constructor they are still empty, and the constructor must not create components. `Load` returns a [`TLoadedForm`](form-loading-usage.md#the-loaded-form) that owns the form.

`TCompiledFormLoadOptions` also has `Mode` for a design preview and `FrameAdapter` for the classes of [frames](form-file-usage.md#frames). The header of a frame file has a `Frame` class. Derive your frame class from it.

## What else the header contains

`GetSource().Bytes` returns the original text of the form, for programs that display or edit it. A program that does not call it does not contain the text.

`MakeComponentSet()` returns the classes that the form uses. Pass it when you [capture](form-capture-usage.md) the form or [load](form-loading-usage.md) another document with the same classes.

## Run the generator yourself

```sh
dcl_form_bindings --form Main.dclForm --output-root generated --output generated/Main.hpp
```

| Option | Meaning |
| --- | --- |
| `--form` | The form file. |
| `--output-root` | The folder that the output must be in. |
| `--output` | The file to write. Its name without extension becomes part of the namespace and must be a C++ identifier. |
| `--package` | A package DLL. Can be repeated. |
| `--package-config` | A [settings file](component-packages-usage.md#settings-file) with packages. |
| `--no-packages` | No packages. |
| `--emit-handler-declarations` | Writes the declarations of all handlers to an `.inc` file, which you can include in your class. |

When building without CMake, link the generated `Main.hpp.lib` alongside the objects that include `Main.hpp` if the generator emits it. If you put those objects in a static library, pass the companion library to the final executable or DLL link too. Regenerate the header and library together whenever the form or a linked frame changes. Use a distinct header name for each form in a module.

The generator replaces only files that it wrote itself. If a file with other content is in the way, it stops with an error. The generator reports invalid names, unknown classes and different parameters for a shared handler with the component or event in question.

## Your own components

The generated code calls `Set<Name>` and `Get<Name>` for each stored property. If a class uses other names, its [metadata](metadata-initialization.md) must say so with `WithCompiledRead` and `WithCompiledWrite`. Generate the headers again after an update of DCL or of a package.
