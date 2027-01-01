# Direct Component Library

Direct Component Library (DCL) is a C++20 library for building native Windows desktop applications. Its visual designer lets you arrange controls, set properties and connect events to your C++ handlers. Forms are stored as JSON in `.dclForm` files.

The form bindings generator checks those files at build time and creates typed C++ fields and event connections. Applications can embed their forms and link DCL and custom components statically into one executable. The designer, bindings generator and design packages share a runtime DLL.

## Try it

The [latest release](https://github.com/DOCaCola/DCL/releases/latest) has the Gallery as a ready-made program. It shows the controls and five sample applications, runs without installation and needs 64-bit Windows 10 or 11.

## Build and run

On Windows x64, install Visual Studio 2026 with the **Desktop development with C++** workload, MSVC and a Windows SDK. The supplied presets require CMake 4.2 or newer.

The first configure downloads the pinned Microsoft WebView2 SDK from NuGet and verifies its checksum. For offline configuration, pass `-DFETCHCONTENT_SOURCE_DIR_WEBVIEW2_SDK=C:/path/to/unpacked-sdk` with the extracted contents of `Microsoft.Web.WebView2` version `1.0.3537.50`. [nlohmann/json](third_party/nlohmann_json/PROVENANCE.md) and [zlib](third_party/zlib/PROVENANCE.md) are included in the repository.

Install the [WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/) to run the Edge browser examples and the full test suite.

From the repository root, build and launch the [Gallery](examples/gallery/README.md) to try the controls and sample applications.

```sh
cmake --preset msvc-x64
cmake --build --preset msvc-debug --target dcl_gallery
../build/msvc-x64/Debug/dcl_gallery.exe
```

Close the Gallery before rebuilding it. To try the [designer](docs/designer-shell-usage.md), open the example form, edit a control and save it. Rebuilding the example regenerates the C++ bindings.

```sh
cmake --build --preset msvc-debug --target dcl_designer
../build/msvc-x64/Debug/dcl_designer.exe --form examples/generated-form/MainForm.dclForm
cmake --build --preset msvc-debug --target dcl_generated_form_example
../build/msvc-x64/Debug/dcl_generated_form_example.exe
```

## Build and test the full project

```sh
cmake --build --preset msvc-debug
ctest --preset msvc-debug
cmake --build --preset msvc-release
ctest --preset msvc-release
```

Debug and Release share the build tree at `../build/msvc-x64`, outside the repository. Configure with `-DBUILD_TESTING=OFF` to leave out the tests. Keep local overrides in `CMakeUserPresets.json`, which Git ignores. See [testing](docs/testing.md) for running single scenarios.

## Use DCL in an application

[From the designer to an application](docs/generated-form-example-usage.md) walks through the C++ code for the example above. The [Component Workbench](docs/designer-shell-usage.md#try-it-with-the-component-workbench) is a larger form to explore.

The simplest way to use DCL in your own CMake project is to let CMake download and build it with your application. This needs CMake 3.28 or newer.

```cmake
include(FetchContent)
FetchContent_Declare(Dcl
    GIT_REPOSITORY https://github.com/DOCaCola/DCL.git
    GIT_TAG v0.1.1
    EXCLUDE_FROM_ALL)
FetchContent_MakeAvailable(Dcl)
```

The first build takes several minutes because it compiles DCL. To get the matching designer, run `cmake --build <build directory>/_deps/dcl-build --config Release --target dcl_designer`. It is written to the `Release` folder there. To work with a local copy of DCL, configure with `-DFETCHCONTENT_SOURCE_DIR_DCL=C:/path/to/DCL`.

If you use DCL in several projects, you can install an SDK instead. Build the full project, then install both configurations into the same directory.

```sh
cmake --install ../build/msvc-x64 --config Debug --prefix ../build/dcl-sdk
cmake --install ../build/msvc-x64 --config Release --prefix ../build/dcl-sdk
```

An installed SDK works only with the exact MSVC version that built it. Set `CMAKE_PREFIX_PATH` to its absolute path when configuring your application, and call `find_package(Dcl 0.1.1 EXACT CONFIG REQUIRED)`. The [form bindings guide](docs/form-bindings-usage.md) shows how to link DCL and compile a form.

## Guides

| Topic | Guides |
| --- | --- |
| Components, ownership and events | [Component core](docs/component-core-usage.md), [typed events](docs/typed-events.md), [input events](docs/control-input-events.md), [application, timers and background work](docs/application-events-usage.md) |
| Forms and layout | [Layout](docs/windows-layout-usage.md), [geometry and DPI](docs/geometry-dpi.md), [scrolling](docs/scrolling-containers.md), [docking and drag and drop](docs/docking.md), [color modes](docs/dark-mode-usage.md) |
| Controls | [Native controls](docs/native-controls-usage.md), [text and lists](docs/shell-widgets-usage.md), [trees, combos and pages](docs/native-collections-usage.md), [list views](docs/windows-list-view-usage.md), [data grid](docs/data-grid.md), [property grid](docs/windows-property-grid-usage.md) |
| Commands and dialogs | [Actions and menus](docs/windows-commands-usage.md), [toolbars and status bars](docs/windows-bars-usage.md), [dialogs](docs/windows-dialogs-usage.md), [images](docs/image-sources.md) |
| Accessibility | [Names, descriptions and roles](docs/accessibility-values.md) |
| Form files | [Data modules](docs/data-modules-usage.md), [Format](docs/form-codec-usage.md), [loading](docs/form-loading-usage.md), [capture](docs/form-capture-usage.md), [reading and writing files](docs/form-file-usage.md), [round trip example](docs/form-roundtrip-usage.md) |
| Your own components | [Custom controls](docs/custom-controls-usage.md), [painted controls](docs/painted-controls.md), [class metadata](docs/metadata-initialization.md), [component packages](docs/component-packages-usage.md), [accessibility peers](docs/accessibility-peers-usage.md) |
| Designer internals | [Editing model](docs/designer-editing-usage.md), [design surface](docs/native-design-surface-usage.md) |

The [component coverage](docs/designer-component-coverage.md) lists all components and the open work. The [coding style](docs/coding-style.md) applies to every C++ file.

## Repository layout

| Directory | Purpose |
| --- | --- |
| `include/dcl` | Public headers |
| `src/core` | Components, ownership and metadata |
| `src/persistence` | Form documents and the JSON format |
| `src/forms`, `src/form_files` | Form loading and capture, reading and writing form files |
| `src/platform/windows` | Controls and Windows integration |
| `designer/core` | Editing model, selection and undo |
| `designer/app` | Designer application |
| `tools` | Build utilities and code generation |
| `examples` | Example applications and forms |
| `tests` | Runtime, form and designer tests |
| `docs` | Guides and design notes |

## License

DCL is licensed under the [Mozilla Public License 2.0](LICENSE). You can use it in applications under any license, including closed source ones. If you distribute changed DCL files, their source must stay available under the same license.

> This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.

This notice applies to every file in this repository except those in `third_party`, which keep their own licenses: [nlohmann/json](third_party/nlohmann_json/LICENSE.MIT) (MIT) and [zlib](third_party/zlib/LICENSE) (zlib license). The WebView2 SDK downloaded during configuration has its own Microsoft license. The installed SDK contains all license texts in `share/dcl`.
