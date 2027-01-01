The Direct Component Library (DCL) is a C++20 library for building native Windows desktop applications. It comes with a visual designer in which you arrange controls, set properties and connect events to your C++ code.

## Downloads

**DCL-Gallery-@VERSION@-x64.zip** lets you try DCL without compiling anything. The Gallery is a program that shows the controls of the library, such as buttons, lists, data grids, toolbars, docking windows and dialogs. Each page runs a live example next to its form file and C++ code. The App samples page opens five small applications. Unpack the folder and start `dcl_gallery.exe`. There is nothing to install.

The Gallery runs on 64-bit Windows 10 and 11. The pages with a web browser need the [WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/), which most computers already have. The program is not digitally signed, so Windows may show a warning at the first start.

**DCL-@VERSION@-source.zip** is the library itself, with the designer, the examples, the tests and the guides. Choose this one to develop with DCL. It needs Visual Studio 2026 and CMake. The two "Source code" files that GitHub adds below contain the same files.

There is no compiled library to download. A C++ library built with one compiler version does not fit every other version, so DCL is compiled together with your application.

## Use DCL in your project

CMake 3.28 or newer can download and build DCL for you:

```cmake
include(FetchContent)
FetchContent_Declare(Dcl
    GIT_REPOSITORY https://github.com/DOCaCola/DCL.git
    GIT_TAG v@VERSION@
    EXCLUDE_FROM_ALL)
FetchContent_MakeAvailable(Dcl)
```

The [README](https://github.com/DOCaCola/DCL/blob/v@VERSION@/README.md) has the quick start and links to all guides.

## Changes in this version

- The Gallery is available as a ready-made program.
- The links in the Gallery's About box open the guides on GitHub.
- A project that includes DCL can also build its examples and tests with `-DDCL_BUILD_ALL=ON`.
- The library itself is unchanged since 0.1.0.

DCL is licensed under the [Mozilla Public License 2.0](https://github.com/DOCaCola/DCL/blob/v@VERSION@/LICENSE). You can use it in closed source applications.
