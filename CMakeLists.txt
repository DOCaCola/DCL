cmake_minimum_required(VERSION 3.25)

project(DirectComponentLibrary VERSION 0.1.1 LANGUAGES C CXX RC)

if(NOT WIN32 OR NOT MSVC)
    message(FATAL_ERROR "DCL currently requires Windows and MSVC.")
endif()

add_compile_options("$<$<CONFIG:Release>:/Zi>")
add_link_options("$<$<CONFIG:Release>:/DEBUG:FULL>"
    "$<$<CONFIG:Release>:/OPT:REF>" "$<$<CONFIG:Release>:/OPT:ICF>")

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
    message(FATAL_ERROR "Use an out-of-source build directory.")
endif()

function(dcl_private_compile_settings target)
    set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
    target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8 /EHsc /GR /Zc:wchar_t /Zp16 /bigobj)
endfunction()

function(dcl_bootstrap_compile_settings target)
    dcl_private_compile_settings(${target})
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_compile_definitions(${target} PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
endfunction()

file(SHA256 "${CMAKE_CURRENT_SOURCE_DIR}/third_party/nlohmann_json/json.hpp" dcl_json_hash)
if(NOT dcl_json_hash STREQUAL "aaf127c04cb31c406e5b04a63f1ae89369fccde6d8fa7cdda1ed4f32dfc5de63")
    message(FATAL_ERROR "The pinned JSON header failed its SHA-256 check.")
endif()
file(SHA256 "${CMAKE_CURRENT_SOURCE_DIR}/third_party/nlohmann_json/LICENSE.MIT" dcl_json_license_hash)
if(NOT dcl_json_license_hash STREQUAL "46a65cffd1ea955132d95a8dd921640714a8d6b537d2e4e482d31145ae95b603")
    message(FATAL_ERROR "The pinned JSON license failed its SHA-256 check.")
endif()
include(FetchContent)
FetchContent_Declare(webview2_sdk
    URL https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/1.0.3537.50/microsoft.web.webview2.1.0.3537.50.nupkg
    URL_HASH SHA256=5ea526bbd728adda0da4d31219267e96460494a427e4894c4e09d9f320f4b9aa
    DOWNLOAD_NAME Microsoft.Web.WebView2-1.0.3537.50.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(webview2_sdk)
set(dcl_webview2_native "${webview2_sdk_SOURCE_DIR}/build/native")
set(dcl_webview2_loader "${dcl_webview2_native}/x64/WebView2LoaderStatic.lib")
include(tools/verify-zlib.cmake)
set(DCL_ZLIB_SOURCES third_party/zlib/adler32.c third_party/zlib/crc32.c
    third_party/zlib/inflate.c third_party/zlib/inftrees.c third_party/zlib/inffast.c third_party/zlib/zutil.c)
add_library(dcl_zlib STATIC ${DCL_ZLIB_SOURCES})
set_target_properties(dcl_zlib PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
add_library(dcl_zlib_static STATIC ${DCL_ZLIB_SOURCES})
set_target_properties(dcl_zlib_static PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Prefer smaller code for registration, form loading and built-in dialogs, keeping interactive paths at the default speed setting.
set(DCL_RUNTIME_COLD_SOURCES
    src/core/metadata.cpp src/persistence/form_codec.cpp src/form_files/form_files.cpp
    src/platform/windows/common_dialogs.cpp src/platform/windows/metadata_rows.cpp
    src/forms/form_components.cpp src/forms/full_form_components.cpp
    src/forms/data_modules.cpp src/forms/compiled_forms.cpp src/forms/full_form_operations.cpp src/forms/form_loader.cpp src/forms/form_capture.cpp)
set_property(SOURCE ${DCL_RUNTIME_COLD_SOURCES} APPEND PROPERTY COMPILE_OPTIONS
    "$<$<CONFIG:Release>:/O1>" "$<$<CONFIG:Release>:/Ob2>")

set(DCL_RUNTIME_COMMON_SOURCES
    ${DCL_RUNTIME_COLD_SOURCES}
    src/core/component.cpp src/core/trend_history.cpp src/core/events.cpp src/core/geometry.cpp
    src/core/civil.cpp src/core/presentation_values.cpp src/core/accessibility.cpp
    src/platform/windows/controls.cpp src/platform/windows/printer.cpp src/platform/windows/rich_streams.cpp src/platform/windows/com_admin.cpp src/platform/windows/dde.cpp src/platform/windows/ole_container.cpp src/platform/windows/web_browser.cpp src/platform/windows/edge_browser.cpp src/platform/windows/edge_session.cpp src/platform/windows/gesture_recognition.cpp src/platform/windows/gesture_library.cpp src/platform/windows/data_grid.cpp src/platform/windows/virtual_grid.cpp src/platform/windows/popup_edits.cpp src/platform/windows/trend_graph.cpp src/platform/windows/dock_layout_codec.cpp src/platform/windows/action_customization.cpp src/platform/windows/decimal_value.cpp src/platform/windows/clipboard.cpp src/platform/windows/command_glyphs.cpp
    src/platform/windows/native_font.cpp src/platform/windows/native_color.cpp src/platform/windows/color_mode.cpp src/platform/windows/dark_controls.cpp src/platform/windows/glyph_raster.cpp src/platform/windows/native_theme.cpp
    src/platform/windows/accessibility_protocol_values.cpp
    src/platform/windows/accessibility_native_peers.cpp
    src/platform/windows/accessibility_native.cpp)
set(DCL_RUNTIME_AUTHORING_SOURCES
    src/platform/windows/component_packages.cpp
    src/platform/windows/component_package_config.cpp
    src/platform/windows/package_options.cpp)
include(tools/component-packages.cmake)
include(tools/command-glyphs.cmake)
function(dcl_add_runtime target linkage)
    add_library(${target} ${linkage} ${DCL_RUNTIME_COMMON_SOURCES})
    dcl_private_compile_settings(${target})
    target_compile_definitions(${target} PRIVATE "$<$<CONFIG:Release>:DCL_OPTIMIZE_COLD_CODE>")
    target_include_directories(${target} PRIVATE "${PROJECT_BINARY_DIR}/generated/private")
    target_compile_features(${target} PUBLIC cxx_std_20)
    if(linkage STREQUAL "SHARED")
        target_sources(${target} PRIVATE ${DCL_RUNTIME_AUTHORING_SOURCES}
            "${PROJECT_SOURCE_DIR}/src/platform/windows/resources/button_captions.rc")
        target_compile_definitions(${target} PRIVATE DCL_BUILD_RUNTIME)
        set_target_properties(${target} PROPERTIES DCL_COMPONENT_RUNTIME_FLAVOR 0)
        target_link_libraries(${target} PRIVATE dcl_zlib)
    else()
        target_sources(${target} INTERFACE
            "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/src/platform/windows/resources/button_captions.rc>")
        target_compile_definitions(${target} PUBLIC DCL_STATIC_RUNTIME)
        set_target_properties(${target} PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
        target_link_libraries(${target} PRIVATE dcl_zlib_static)
        target_compile_options(${target} PRIVATE /Gy /Gw)
        target_link_libraries(${target} INTERFACE delayimp)
        target_link_options(${target} INTERFACE /OPT:REF /INCREMENTAL:NO)
        # Windows controls always use IME and accessibility. Consumers of the data-only layers have no such imports.
        foreach(dll IN ITEMS imm32 oleacc uiautomationcore)
            target_link_options(${target} INTERFACE "$<$<NOT:$<STREQUAL:$<TARGET_PROPERTY:DCL_NATIVE_WINDOWS>,0>>:/DELAYLOAD:${dll}.dll>")
        endforeach()
    endif()
    set_property(TARGET ${target} PROPERTY INTERFACE_DCL_RUNTIME_ID ${target})
    set_property(TARGET ${target} APPEND PROPERTY COMPATIBLE_INTERFACE_STRING DCL_RUNTIME_ID)
    target_compile_definitions(${target} PUBLIC UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_include_directories(${target} PUBLIC
        "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>"
        "$<BUILD_INTERFACE:${DCL_PACKAGE_SDK_INCLUDE}>" "$<INSTALL_INTERFACE:include>")
    target_compile_options(${target} PUBLIC /EHsc /GR /Zc:wchar_t /Zp16)
    target_compile_definitions(${target} PUBLIC _ITERATOR_DEBUG_LEVEL=$<IF:$<CONFIG:Debug>,2,0>)
    target_include_directories(${target} SYSTEM PRIVATE
        "${PROJECT_SOURCE_DIR}/third_party" "${PROJECT_SOURCE_DIR}/third_party/nlohmann_json"
        "${PROJECT_SOURCE_DIR}/third_party/zlib")
    target_include_directories(${target} SYSTEM PRIVATE "${dcl_webview2_native}/include")
    target_link_libraries(${target} PRIVATE "$<BUILD_INTERFACE:${dcl_webview2_loader}>" shlwapi version)
    target_link_libraries(${target} PUBLIC
        winspool advapi32 user32 gdi32 comctl32 ole32 oleaut32 oleacc uiautomationcore imm32 shell32 shcore bcrypt uuid uxtheme dwmapi)
    target_sources(${target} INTERFACE
        "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/src/platform/windows/dcl.manifest>")
endfunction()
dcl_add_runtime(dcl_runtime SHARED)
add_library(Dcl::Runtime ALIAS dcl_runtime)
dcl_add_runtime(dcl_runtime_static STATIC)
add_library(Dcl::RuntimeStatic ALIAS dcl_runtime_static)
foreach(layer Core Persistence FormFiles Windows Forms)
    add_library(dcl_${layer}_interface INTERFACE)
    target_link_libraries(dcl_${layer}_interface INTERFACE Dcl::Runtime)
    add_library(Dcl::${layer} ALIAS dcl_${layer}_interface)
    set_target_properties(dcl_${layer}_interface PROPERTIES EXPORT_NAME ${layer})
    add_library(dcl_${layer}_static_interface INTERFACE)
    target_link_libraries(dcl_${layer}_static_interface INTERFACE Dcl::RuntimeStatic)
    if(layer STREQUAL "Windows" OR layer STREQUAL "Forms")
        set(native_windows 1)
    else()
        set(native_windows 0)
    endif()
    set_property(TARGET dcl_${layer}_static_interface PROPERTY INTERFACE_DCL_NATIVE_WINDOWS ${native_windows})
    set_property(TARGET dcl_${layer}_static_interface APPEND PROPERTY COMPATIBLE_INTERFACE_NUMBER_MAX DCL_NATIVE_WINDOWS)
    add_library(Dcl::${layer}Static ALIAS dcl_${layer}_static_interface)
    set_target_properties(dcl_${layer}_static_interface PROPERTIES EXPORT_NAME ${layer}Static)
    install(TARGETS dcl_${layer}_interface dcl_${layer}_static_interface EXPORT DclRuntimeTargets)
endforeach()
include(tools/static-application.cmake)

add_library(dcl_designer_core STATIC designer/core/editing.cpp designer/core/editing_changes.cpp designer/core/editing_graph.cpp designer/core/fragments.cpp designer/core/child_adoption.cpp)
add_library(Dcl::DesignerCore ALIAS dcl_designer_core)
dcl_private_compile_settings(dcl_designer_core)
target_link_libraries(dcl_designer_core PUBLIC Dcl::Persistence)
target_include_directories(dcl_designer_core PUBLIC "${PROJECT_SOURCE_DIR}/designer/include")

add_library(dcl_designer_shell STATIC designer/app/shell.cpp designer/app/component_catalog.cpp designer/app/host.cpp designer/app/package_manager.cpp designer/app/settings.cpp)
add_library(Dcl::Designer ALIAS dcl_designer_shell)

target_include_directories(dcl_designer_shell PRIVATE "${PROJECT_SOURCE_DIR}/designer/app/resources")
target_include_directories(dcl_designer_shell SYSTEM PRIVATE "${PROJECT_SOURCE_DIR}/third_party")
target_include_directories(dcl_designer_shell INTERFACE "${PROJECT_SOURCE_DIR}/src/platform/windows/resources")
target_sources(dcl_designer_shell INTERFACE "${PROJECT_SOURCE_DIR}/designer/app/resources/commands.rc")
target_include_directories(dcl_designer_shell INTERFACE "${PROJECT_SOURCE_DIR}/designer/app/resources")
dcl_private_compile_settings(dcl_designer_shell)
target_link_libraries(dcl_designer_shell PUBLIC Dcl::Forms PRIVATE Dcl::FormFiles Dcl::DesignerCore)

add_executable(dcl_designer WIN32 designer/app/main.cpp)
target_include_directories(dcl_designer PRIVATE "${PROJECT_SOURCE_DIR}/designer/app/resources")
dcl_bootstrap_compile_settings(dcl_designer)
target_link_libraries(dcl_designer PRIVATE dcl_designer_shell Dcl::Forms Dcl::FormFiles Dcl::DesignerCore)

# A project that includes DCL gets the library, the form bindings generator and the designer.
option(DCL_BUILD_ALL "Also build the examples and tests and add the install rules" ${PROJECT_IS_TOP_LEVEL})
if(NOT DCL_BUILD_ALL)
    set(BUILD_TESTING OFF)
    add_subdirectory(tools/form-bindings)
    return()
endif()

add_executable(dcl_form_codec_example examples/form-codec.cpp)
dcl_private_compile_settings(dcl_form_codec_example)
dcl_use_static_runtime(dcl_form_codec_example)

add_executable(dcl_loaded_form_example WIN32 examples/loaded-form.cpp)
dcl_private_compile_settings(dcl_loaded_form_example)
dcl_use_static_runtime(dcl_loaded_form_example)

add_executable(dcl_form_roundtrip_example examples/form-roundtrip.cpp)
dcl_private_compile_settings(dcl_form_roundtrip_example)
dcl_use_static_runtime(dcl_form_roundtrip_example)

set(DCL_GENERATED_FORM_EXAMPLE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/examples/generated-form" CACHE PATH "User-owned generated form example inputs")

include(CTest)
add_subdirectory(tools/form-bindings)
add_subdirectory(examples/custom-meter)
include(tools/component-sdk-install.cmake)
if(BUILD_TESTING)
    set(custom_class_name TGeneratedMeter)
    set(custom_class_id TGeneratedApplicationMeter)
    configure_file(tests/fixtures/custom-class.hpp.in generated/ExternallyGeneratedMeter.hpp @ONLY)
    add_executable(dcl_async_process_test_child WIN32 tests/async_process_test_child.cpp)
    target_link_libraries(dcl_async_process_test_child PRIVATE OneCore)
    dcl_private_compile_settings(dcl_async_process_test_child)
    target_compile_features(dcl_async_process_test_child PRIVATE cxx_std_20)
    target_compile_definitions(dcl_async_process_test_child PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    add_executable(dcl_forms_consumer tests/public_forms_consumer.cpp tests/form_bindings_fixture.cpp)
    dcl_private_compile_settings(dcl_forms_consumer)
    dcl_use_static_runtime(dcl_forms_consumer)
    target_include_directories(dcl_forms_consumer SYSTEM PRIVATE "${PROJECT_SOURCE_DIR}/third_party")
    target_compile_definitions(dcl_forms_consumer PRIVATE DCL_FIXTURES="${PROJECT_SOURCE_DIR}/tests/fixtures")

    add_executable(dcl_form_files_consumer tests/public_form_files_consumer.cpp)
    dcl_private_compile_settings(dcl_form_files_consumer)
    target_link_libraries(dcl_form_files_consumer PRIVATE Dcl::FormFilesStatic)
    set_property(TARGET dcl_form_files_consumer PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    add_executable(dcl_designer_core_consumer tests/public_designer_core_consumer.cpp)
    dcl_private_compile_settings(dcl_designer_core_consumer)
    target_link_libraries(dcl_designer_core_consumer PRIVATE Dcl::DesignerCore)

    dcl_add_runtime(dcl_runtime_test SHARED)
    target_compile_definitions(dcl_runtime_test PUBLIC DCL_RUNTIME_INSTRUMENTED)
    set_target_properties(dcl_runtime_test PROPERTIES DCL_COMPONENT_RUNTIME_FLAVOR 1)
    target_sources(dcl_runtime_test PRIVATE tests/callback_scope_fixture.cpp)

    function(dcl_test_host_library original target)
        get_target_property(sources ${original} SOURCES)
        get_target_property(source_dir ${original} SOURCE_DIR)
        set(absolute_sources "")
        foreach(source IN LISTS sources)
            cmake_path(ABSOLUTE_PATH source BASE_DIRECTORY "${source_dir}" OUTPUT_VARIABLE absolute_source)
            list(APPEND absolute_sources "${absolute_source}")
        endforeach()
        add_library(${target} STATIC ${absolute_sources})
        dcl_private_compile_settings(${target})
        target_link_libraries(${target} PUBLIC dcl_runtime_test)
    endfunction()
    dcl_meter_package(dcl_meter_package_test dcl_runtime_test)
    include(tests/package-fixtures.cmake)
    dcl_test_host_library(dcl_designer_core dcl_designer_core_test)
    target_include_directories(dcl_designer_core_test PUBLIC "${PROJECT_SOURCE_DIR}/designer/include")
    dcl_test_host_library(dcl_designer_shell dcl_designer_shell_test)
    target_include_directories(dcl_designer_shell_test PRIVATE "${PROJECT_SOURCE_DIR}/designer/app/resources")
    target_include_directories(dcl_designer_shell_test SYSTEM PRIVATE "${PROJECT_SOURCE_DIR}/third_party")
    target_include_directories(dcl_designer_shell_test INTERFACE "${PROJECT_SOURCE_DIR}/designer/app/resources")
    target_include_directories(dcl_designer_shell_test INTERFACE "${PROJECT_SOURCE_DIR}/src/platform/windows/resources")
    target_link_libraries(dcl_designer_shell_test PRIVATE dcl_designer_core_test)
    target_sources(dcl_designer_shell_test INTERFACE "${PROJECT_SOURCE_DIR}/designer/app/resources/commands.rc")
    dcl_test_host_library(dcl_form_bindings_private dcl_form_bindings_test_private)
    target_include_directories(dcl_form_bindings_test_private SYSTEM PRIVATE "${PROJECT_SOURCE_DIR}/third_party")
    dcl_test_host_library(dcl_example_meter dcl_example_meter_test)
    target_include_directories(dcl_example_meter_test PUBLIC "${PROJECT_SOURCE_DIR}/examples/custom-meter/include")

    add_executable(dcl_tests
        tests/custom_control_tests.cpp tests/test_main.cpp tests/test_support.cpp tests/package_tests.cpp tests/package_config_tests.cpp tests/package_startup_tests.cpp tests/package_manager_tests.cpp
        tests/visual_styles_tests.cpp tests/file_dialog_tests.cpp tests/file_filters_dialog_tests.cpp
        tests/native_failure_diagnostics.cpp
        tests/windows_bars_tests.cpp tests/windows_collection_tests.cpp
        tests/dock_capture.cpp tests/color_mode_tests.cpp
        tests/windows_commands_tests.cpp
        tests/designer_gesture_tests.cpp
        tests/designer_shell_tests.cpp
        tests/shell_widgets_tests.cpp
        tests/design_adornment_tests.cpp
        tests/design_surface_tests.cpp
        tests/designer_graph_tests.cpp
        tests/designer_editing_tests.cpp
        tests/form_files_tests.cpp
        tests/capture_consumer.cpp
        tests/capture_tests.cpp
        tests/forms_tests.cpp
        tests/codec_tests.cpp tests/writer_tests.cpp
        tests/core_tests.cpp tests/geometry_tests.cpp
        tests/event_tests.cpp
        tests/state_tests.cpp
        tests/metadata_tests.cpp
        tests/windows_tests.cpp
        tests/form_bindings_tests.cpp
        tests/form_bindings_consumer.cpp
        tests/generated_form_runtime.cpp
        tests/generated_form_process.cpp
        "${DCL_GENERATED_FORM_EXAMPLE_DIR}/behavior.cpp")
    dcl_private_compile_settings(dcl_tests)
    add_dependencies(dcl_tests ${package_cases} ${manifest_targets} dcl_package_derived dcl_meter_package dcl_meter_package_test)
    add_dependencies(dcl_tests dcl_pages_oracle_generate dcl_stock_load_checks)
    include(tests/compiled_data.cmake)
    # Exercise the compiler and loader with a large list without storing repeated image data.
    string(REPEAT [=[{"variants":[{"width":1,"height":1,"kind":"monoIcon","and":"AA==","xor":"AA=="}]},]=] 256 image_slots)
    file(CONFIGURE OUTPUT "${PROJECT_BINARY_DIR}/generated/ManyImages.dclForm" CONTENT [=[
        {"version":10,"root":{"class":"TForm","name":"ManyImages","components":[
          {"class":"TImageList","name":"Icons","properties":{"SourceWidth":1,"SourceHeight":1,
             "Images":[@image_slots@{"variants":[{"width":1,"height":1,"kind":"monoIcon","and":"AA==","xor":"gA=="}]}]}}
        ]}}
    ]=] @ONLY)
    dcl_generate_form_header(dcl_tests FORM "${PROJECT_BINARY_DIR}/generated/ManyImages.dclForm"
        OUTPUT "${PROJECT_BINARY_DIR}/generated/$<CONFIG>/ManyImages.hpp")
    # The bitmap alone occupies 16 MiB in Base64, before the document envelope.
    string(REPEAT "AAH/" 4194304 picture_pixels)
    file(CONFIGURE OUTPUT "${PROJECT_BINARY_DIR}/generated/LargePicture.dclForm" CONTENT [=[
        {"version":10,"root":{"class":"TForm","name":"LargePicture","components":[
          {"class":"TImage","name":"Photo","parent":"LargePicture","properties":{
            "Geometry":{"x":4,"y":4,"width":64,"height":64},"Stretch":true,
            "Picture":{"variants":[{"width":2048,"height":2048,"kind":"bitmap","alpha":"opaque","pixels":"@picture_pixels@"}]}}}
        ]}}
    ]=] @ONLY)
    unset(picture_pixels)
    dcl_generate_form_header(dcl_tests FORM "${PROJECT_BINARY_DIR}/generated/LargePicture.dclForm"
        OUTPUT "${PROJECT_BINARY_DIR}/generated/$<CONFIG>/LargePicture.hpp")
    dcl_generate_form_header(dcl_tests FORM tests/fixtures/file-links.dclForm
        OUTPUT "${PROJECT_BINARY_DIR}/generated/$<CONFIG>/FileLinks.hpp")
    dcl_generate_form_header(dcl_tests FORM tests/fixtures/compiled-frames/Page.dclForm
        OUTPUT "${PROJECT_BINARY_DIR}/generated/$<CONFIG>/PageFrame.hpp")
    dcl_generate_form_header(dcl_tests FORM tests/fixtures/compiled-frames/Host.dclForm
        OUTPUT "${PROJECT_BINARY_DIR}/generated/$<CONFIG>/NestedFrames.hpp"
        DEPENDS "${PROJECT_SOURCE_DIR}/tests/fixtures/compiled-frames/frames/Contact.dclForm"
                "${PROJECT_SOURCE_DIR}/tests/fixtures/compiled-frames/frames/Address.dclForm")
    add_dependencies(dcl_tests dcl_splitter_oracle_generate)
    add_dependencies(dcl_tests dcl_tree_oracle_generate)
    add_dependencies(dcl_tests dcl_list_oracle_generate dcl_file_dialog_oracle_generate)
    add_dependencies(dcl_tests dcl_property_grid_oracle_generate dcl_custom_meter_oracle_generate dcl_custom_designer)
    target_link_libraries(dcl_tests PRIVATE dcl_example_meter_test)
    target_compile_definitions(dcl_tests PRIVATE DCL_DESIGNER_EXTRA_RESOURCES="${PROJECT_SOURCE_DIR}/tests/resources/images.rc")
    target_include_directories(dcl_tests PRIVATE "${PROJECT_SOURCE_DIR}/examples/custom-meter" "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(dcl_tests PRIVATE dcl_runtime_test dcl_designer_core_test dcl_designer_shell_test dcl_form_bindings_test_private dwmapi oleaut32 advapi32 uxtheme xmllite shlwapi dbghelp)
    target_include_directories(dcl_tests SYSTEM PRIVATE "${dcl_webview2_native}/include")
    target_include_directories(dcl_tests SYSTEM PRIVATE "${PROJECT_SOURCE_DIR}/third_party")
    target_include_directories(dcl_tests PRIVATE "${DCL_GENERATED_FORM_EXAMPLE_DIR}" "${PROJECT_BINARY_DIR}/generated" "${PROJECT_BINARY_DIR}/generated/$<CONFIG>" "${PROJECT_SOURCE_DIR}/tests/resources" "${PROJECT_SOURCE_DIR}/designer/app/resources")
    target_compile_definitions(dcl_tests PRIVATE DCL_TEST_LOG_ROOT="${PROJECT_BINARY_DIR}/test-logs/$<CONFIG>" DCL_BINARY_ROOT="${PROJECT_BINARY_DIR}" DCL_TEST_WORK_ROOT="${PROJECT_BINARY_DIR}/test-work/$<CONFIG>" DCL_EXAMPLE_SOURCE="${DCL_GENERATED_FORM_EXAMPLE_DIR}" DCL_FIXTURES="${PROJECT_SOURCE_DIR}/tests/fixtures"
        DCL_CATALOG_SOURCE="${PROJECT_SOURCE_DIR}/examples/component-workbench/catalog")
    target_link_libraries(dcl_tests PRIVATE "${PROJECT_BINARY_DIR}/generated/$<CONFIG>/Large.hpp.lib"
        "${PROJECT_BINARY_DIR}/generated/$<CONFIG>/Upper.hpp.lib")
    add_dependencies(dcl_tests dcl_form_bindings_generate dcl_generated_form_generate dcl_designer dcl_async_process_test_child)
    set(test_work "${PROJECT_BINARY_DIR}/test-work/$<CONFIG>")
    foreach(suite windows input native_controls services accessibility accessible_commands accessible_selection
                  designer_components catalog designer_services designer_packages designer controls commands presentation forms core)
        add_test(NAME dcl_${suite}_tests COMMAND dcl_tests --suite ${suite} --work-root "${test_work}/${suite}")
    endforeach()
    get_filename_component(dcl_msvc_binary_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
    foreach(application dcl_package_application dcl_form_codec_example dcl_loaded_form_example
        dcl_form_roundtrip_example dcl_generated_form_example)
        add_test(NAME ${application}_static_imports
            COMMAND ${CMAKE_COMMAND}
                "-DDCL_DUMPBIN=${dcl_msvc_binary_dir}/dumpbin.exe"
                "-DDCL_EXECUTABLE=$<TARGET_FILE:${application}>"
                -P "${PROJECT_SOURCE_DIR}/tools/verify-static-imports.cmake")
        set_tests_properties(${application}_static_imports PROPERTIES LABELS static_distribution TIMEOUT 30)
    endforeach()
    add_test(NAME dcl_production_examples COMMAND dcl_tests --example-workflows
        $<TARGET_FILE:dcl_loaded_form_example> $<TARGET_FILE:dcl_generated_form_example>
        $<TARGET_FILE:dcl_form_roundtrip_example> "${PROJECT_SOURCE_DIR}/examples/loaded-form.dclForm"
        "${DCL_GENERATED_FORM_EXAMPLE_DIR}/MainForm.dclForm" --work-root "${test_work}")
    set_tests_properties(dcl_production_examples PROPERTIES TIMEOUT 30)
endif()

add_subdirectory(examples/generated-form)
add_subdirectory(examples/component-workbench)
add_subdirectory(examples/gallery)
if(BUILD_TESTING)
    add_test(NAME dcl_component_workbench_verify COMMAND dcl_component_workbench --verify)
endif()
if(BUILD_TESTING)
    set(style_images "")
    foreach(target dcl_designer dcl_form_codec_example dcl_loaded_form_example
            dcl_form_roundtrip_example dcl_generated_form_example dcl_form_bindings dcl_typed_event_bindings
            dcl_custom_designer dcl_custom_form_bindings dcl_tests dcl_forms_consumer dcl_form_bindings_consumer
            dcl_form_files_consumer dcl_designer_core_consumer dcl_package_application dcl_component_workbench dcl_gallery dcl_gallery_page_index)
        string(APPEND style_images "    TStyleImage{\"${target}\",L\"$<TARGET_FILE:${target}>\"},\n")
    endforeach()
    file(GENERATE OUTPUT "${PROJECT_BINARY_DIR}/generated/$<CONFIG>/visual_styles_images.hpp"
        CONTENT "#pragma once\nstruct TStyleImage {const char* Name; const wchar_t* Path;};\ninline constexpr TStyleImage StyleImages[]{\n${style_images}};\n")
    include(tests/runtime_manifest_inventory.cmake)
endif()
