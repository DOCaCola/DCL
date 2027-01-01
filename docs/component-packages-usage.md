# Component packages

A package is a DLL with component classes for the designer. With it, you can place your own controls from the toolbox and edit their properties without rebuilding the designer.

The same classes are used in two ways:

- **In the designer and the bindings generator**, as a package DLL. Both programs share the DCL runtime DLL.
- **In your application**, linked statically together with DCL. The application is one executable and does not load the package DLL.

This guide covers the package. [Custom controls](custom-controls-usage.md) shows how to write the class, and [Class metadata](metadata-initialization.md) how to describe its properties and events. `examples/custom-meter` contains a complete control, its package and an application.

## Create a package

Build the class once for each use:

```cmake
find_package(Dcl 0.1.0 EXACT CONFIG REQUIRED)

# For applications
add_library(my_controls STATIC meter.cpp)
dcl_use_static_runtime(my_controls)

# For the designer and the bindings generator
add_library(my_controls_package SHARED meter.cpp package.cpp icons.rc)
dcl_component_package(my_controls_package ID example.controls VERSION 1.0.0)
```

`ID` is a fixed name for the package. `VERSION` has three numbers. If your classes use classes of another package, add `REQUIRES "example.base@1.0.0"`. The version must match exactly, so raise your own version when the public interface of your classes changes.

`package.cpp` lists the classes and how the toolbox presents them:

```cpp
#include <array>
#include <dcl/package_entry.hpp>
#include "meter.hpp"

namespace
{
	void __cdecl Provide(void* Output)
	{
		static const std::array Components{ Dcl::MakeFormComponentRegistration<Example::TMeter>("Example::TMeter", "meter.hpp") };
		static const std::array Presentation{ DclDesigner::TComponentPresentation{
			.ClassName = "TExampleMeter",
			.DisplayName = L"Meter",
			.Category = L"Example",
			.CategoryOrder = 1,
			.NameSeed = "Meter",
			.IconResource = 1001,
			.PlacementCaption = L"Meter",
			.ToolboxPlaceable = true,
			.TrayItem = false,
			.Tags = { L"Instrumentation" },
			.Keywords = { L"gauge", L"measurement" } } };
		*static_cast<Dcl::TComponentPackageRegistration*>(Output) = { Components, Presentation };
	}
}

extern "C" __declspec(dllexport) uint32_t __cdecl DclQueryPackageV1(uint32_t Protocol, TDclPackageQueryResultV1* Result) noexcept
{
	return Dcl::InitializeComponentPackageQuery(Protocol, Result, "example.controls", "1.0.0", &Provide);
}
```

The ID and version must be the same as in CMake. The lists must stay valid while the DLL is loaded, so make them static.

The first two arguments of `MakeFormComponentRegistration<T>` are the C++ name of the class and its header, as the generated code should write them. If the class needs a special function to create it, pass the function, its name and its header as well.

| `TComponentPresentation` | Meaning |
| --- | --- |
| `ClassName` | The class name in form files |
| `DisplayName`, `Category`, `CategoryOrder` | Name, group and position of the group in the toolbox |
| `NameSeed` | Start of the name for new components, for example `Meter1` |
| `IconResource` | Number of the icon in the resources of the DLL. Every class needs one. |
| `PlacementCaption` | Caption of a newly placed control |
| `ToolboxPlaceable` | Whether the toolbox offers the class |
| `TrayItem` | Whether the component is nonvisual and appears in the tray |
| `Tags`, `Keywords` | Labels and search words for the toolbox. The designer adds `Container` and `Nonvisual` itself. |

Export `StaticIdentity`, `StaticClass`, all virtual functions and all functions that are not inline. The macro in `examples/custom-meter/include/dcl_example/meter_api.hpp` does this for the DLL and does nothing in the static library.

Do not create components or windows in `DllMain`, in static variables or in `Provide`.

### Build settings

A package must be built with the same DCL SDK, the same compiler and standard library version, and the same configuration (Debug or Release) as the designer that loads it. It needs C++20, exceptions, RTTI and the DLL version of the C++ runtime. `dcl_component_package` sets this up. The designer compares these details before it runs any code of the package and refuses a package that does not match. Build your packages again after every DCL update.

Other DLLs that your package needs are searched in the folder of the package, the folder of the program and the Windows system folder.

Packages are ordinary code in the designer process. Load only packages you trust. They stay loaded until the program ends.

## Use a package in the designer

**Components > Packages** opens the list of packages. **Browse** adds a DLL and shows its ID, version and whether it can be loaded, without running its code. Clear **Enabled** to keep an entry without loading it. **Save** checks the enabled packages, including the ones they require, and writes the list. The change takes effect the next time you start the designer.

For a single start, use the command line. These options replace the saved list and cannot be combined with each other:

| Option | Meaning |
| --- | --- |
| `--package <dll>` | Loads this package. Can be repeated. |
| `--package-config <json>` | Loads the packages of a settings file. |
| `--no-packages` | Loads none, for example when a damaged settings file prevents the start. |

`--form <path>` opens a form at the start and can be combined with all of them.

A form whose package is missing still opens, see [Forms with unknown classes](unknown-class-preservation.md).

### Settings file

The designer reads `%LOCALAPPDATA%/DCL/Designer/packages.json`:

```json
{
  "format": "DCL.ComponentPackages",
  "version": 1,
  "packages": [
    { "id": "example.controls", "path": "C:/Controls/my_controls_package.dll", "enabled": true }
  ]
}
```

Paths are absolute. IDs and paths can occur only once, and the ID must be the one in the DLL. The file can have up to 64 KiB. The bindings generator uses a settings file only when you name it with `--package-config`.

## Use the classes in an application

Link the static library and name the package DLL for the generator:

```cmake
add_executable(my_app WIN32 main.cpp)
dcl_use_static_runtime(my_app)
target_link_libraries(my_app PRIVATE my_controls)
set(generated "${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>")
target_include_directories(my_app PRIVATE "${generated}")
dcl_generate_form_header(my_app
    FORM Main.dclForm
    OUTPUT "${generated}/Main.hpp"
    PACKAGES my_controls_package)
```

The generated fields have the types of your classes. No registration is needed in the application. See [Form bindings](form-bindings-usage.md).

`Dcl::RuntimeStatic`, `Dcl::CoreStatic`, `Dcl::PersistenceStatic`, `Dcl::WindowsStatic`, `Dcl::FormsStatic` and `Dcl::FormFilesStatic` are the static versions of the DCL libraries. `dcl_use_static_runtime` links `Dcl::FormsStatic`. A program cannot link the static and the DLL version together.

## Install the SDK

Install both configurations into the same folder, from the build directory:

```sh
cmake --install . --config Debug --prefix C:/Sdk/Dcl
cmake --install . --config Release --prefix C:/Sdk/Dcl
```

The SDK contains the headers, the static and DLL libraries, the designer, the bindings generator, the CMake functions and the guides.

## Runtime traits and inspection

A class that has its own entry in form files declares its identity:

```cpp
class TGauge : public Dcl::TCustomControl
{
public:
	explicit TGauge(Dcl::TConstructionKey Key);
	using TIdentityClass = TGauge;
	static const Dcl::TClassIdentity& StaticIdentity();
	static const Dcl::TClassDescriptor& StaticClass();
	const Dcl::TClassIdentity& GetClassIdentity() const override
	{
		return StaticIdentity();
	}
};

const Dcl::TClassIdentity& TGauge::StaticIdentity()
{
	static const Dcl::TClassIdentity Identity("TExampleGauge", &TCustomControl::StaticIdentity(),
		[]
		{
			auto Traits = TCustomControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.TabStop = true;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 180, 64 };
			return Traits;
		}());
	return Identity;
}
```

`TClassTraits` contains the facts that DCL needs without the full description of the class: whether it can be created, its standard size, whether it is a tab stop, which children it accepts and which input events it publishes. Start from the traits of the base class. If nothing differs, leave out the third argument.

A derived class without its own identity, such as the form class of an application, counts as its base class in form files. `GetFormComponent<T>` and similar functions find a class with its own identity also through derived classes. For a class without one, `T` must be the exact class of the object.

A program that loads packages gets their classes from `GetComponents()`. `Describe` returns the description of an object, also for a derived class. A property grid that you create in code needs this set as well, to show the properties of package components:

```cpp
const std::array Paths{ std::filesystem::path(L"C:/Controls/my_controls_package.dll") };
const auto Packages = Dcl::LoadComponentPackages(Paths);
const auto Components = Packages.GetComponents();
for (const auto* Property : Components->Describe(Object).GetEffectiveProperties())
	ShowProperty(Property->GetName());
auto Inspector = Dcl::MakeComponent<Dcl::TPropertyGrid>(Dcl::TConstructionContext(Context, {}, Components));
```

## Editors for compound values

The inspector edits numbers, texts, Boolean values, choices, references and positions without further information. For other values, such as colors, fonts, pictures and lists, the property must name its editor. Without one, the inspector shows the value read-only.

```cpp
#include <dcl/windows_metadata_rows.hpp>

const auto Accent = Dcl::MakeProperty<TGauge, Dcl::TColorValue, &TGauge::GetAccent, &TGauge::SetAccent>(
	"Accent", nullptr, Dcl::TPropertyRole::PersistentValue)
	.WithPresentation(Dcl::StockPropertyPresentation(Dcl::TStockPropertyPresentation::Color));
```

`TStockPropertyPresentation` lists the built-in editors. For an editor of your own, derive from `TMetadataPropertyProvider`, see [Metadata rows](metadata-rows.md).

For a property with fixed choices, `TPropertyChoice{ Value, L"Name", L"Caption" }` gives each value a name for the form file and a caption for the inspector. Without a caption, the inspector shows the name.

## Background and text color

`TControl` contains the implementation of `BackgroundColor` and `TextColor`, but publishes neither. A control that draws its own content can publish them:

1. Override `GetContentColorDefaults` and return the default colors.
2. Publish the functions and properties with `using Dcl::TControl::GetBackgroundColor;` and so on for `SetBackgroundColor`, `BackgroundColor` and the three names for `TextColor`.
3. Add the properties, defaults and groups that `MakeContentColorMetadata` returns to the description in `StaticClass`.

`examples/custom-meter` does all three.

## Load packages in your own tools

`<dcl/component_packages.hpp>` and `<dcl/component_package_config.hpp>` contain the functions that the designer uses. They are part of the DLL version of DCL only.

| Function | |
| --- | --- |
| `InspectComponentPackage` | Returns ID, version and required packages of a DLL without running its code. |
| `PreflightComponentPackages` | Checks several packages and their requirements without running code. |
| `LoadComponentPackages` | Loads packages and returns their toolbox entries and a class set with the built-in classes and those of the packages. Pass classes that are compiled into your program in the second argument. |
| `ReadComponentPackageConfiguration`, `WriteComponentPackageConfiguration` | Read and write a settings file. |
| `DefaultComponentPackageConfigurationPath` | The path of the designer's settings file. |

If one package fails, none is used. `TComponentPackageError` tells the step (`GetStage()`), the file (`GetPath()`) and the package (`GetPackageId()`).
