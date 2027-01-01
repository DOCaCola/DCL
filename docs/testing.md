# Testing DCL

Run these commands from the repository with the configured Visual Studio x64 toolchain.

```sh
cmake --preset msvc-x64
cmake --build --preset msvc-debug
cmake --build --preset msvc-release
ctest --preset msvc-debug --output-on-failure
ctest --preset msvc-release --output-on-failure
```

During development, use `../build/msvc-x64/Debug/dcl_tests.exe --list` to find an affected scenario. Run one or more names in a single invocation, for example `../build/msvc-x64/Debug/dcl_tests.exe --scenario checked_items designer_checked_items`. The Release runner accepts the same arguments. For a Gallery change, run only the affected page during development, for example `../build/msvc-x64/Debug/dcl_gallery.exe --verify ListViews`. Run the full suite once per configuration before handing back a family. It includes the full Gallery check. After a failure rerun only the failed test or page.

CTest runs the same `dcl_tests` executable in independent groups for Windows behavior, accessibility, controls, component design, shell editing and core services. Each group has its own working files. CTest also checks static imports, compile-time binding errors, example application workflows and the checked-in Component Workbench through its `--verify` entry point.

Use a small hidden scenario for each new behavior. Drive native controls with messages and synchronize through events. Keep the physical cursor and desktop available to the person using the machine. Visible scenarios run separately when the user schedules them. Use owned-window memory rendering for capture and root-scoped hit tests. Test file operations with explicit paths. Keep system file pickers outside the automated suite.

## Checks on GitHub

`.github/workflows/build.yml` compiles the Release Gallery and runs its full check for every push to `main` and every pull request. The complete test suite runs locally.

To publish a version, set it in `CMakeLists.txt` and in the samples of the README and the guides, describe the changes in `.github/release-notes.md`, and push a tag such as `v0.1.1`. The workflow then creates the release with the Gallery and the source package.

## Silent UI checks

A private desktop keeps windows off the screen but Windows still plays notification sounds. Before starting UI threads, `dcl_tests` (including designer scenarios) and Gallery verification and capture install the private `TDialogTestAccess` presentation hooks from `tests/quiet_dialogs.hpp`. Message boxes omit the icon flag. Task dialogs receive the corresponding shared icon handle so Windows draws the icon without playing its associated sound. Interactive applications leave the hooks unset.

To exercise an edit limit, send an overlong `EM_REPLACESEL` to a standard edit. Typing past the limit with `WM_CHAR` rings the system alert. In a read-only rich edit check the native protection and check that a UI Automation write is refused instead of typing.
