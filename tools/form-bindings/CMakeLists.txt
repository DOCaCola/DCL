add_library(dcl_form_bindings_private STATIC generator.cpp document.cpp form_data.cpp publication.cpp cli.cpp)
add_library(Dcl::FormBindings ALIAS dcl_form_bindings_private)
dcl_private_compile_settings(dcl_form_bindings_private)
target_link_libraries(dcl_form_bindings_private PUBLIC Dcl::FormFiles Dcl::Forms)
target_include_directories(dcl_form_bindings_private SYSTEM PRIVATE "${PROJECT_SOURCE_DIR}/third_party")
# Generated headers depend on this file and are rebuilt when DCL or the compiler changes.
set(identity "")
foreach(name DCL_PACKAGE_ABI_REVISION DCL_PACKAGE_SDK_BUILD DCL_PACKAGE_COMPILER DCL_PACKAGE_COMPILER_FULL
    DCL_PACKAGE_COMPILER_BUILD DCL_PACKAGE_STL_VERSION DCL_PACKAGE_STL_UPDATE DCL_PACKAGE_MACHINE)
    string(APPEND identity "set(${name} \"${${name}}\")\n")
endforeach()
file(CONFIGURE OUTPUT "${PROJECT_BINARY_DIR}/generated/sdk/DclSdkIdentity.cmake" CONTENT "${identity}" @ONLY)
add_executable(dcl_form_bindings main.cpp)
add_executable(Dcl::FormBindingsTool ALIAS dcl_form_bindings)
set_target_properties(dcl_form_bindings PROPERTIES EXPORT_NAME FormBindingsTool
    DCL_SDK_IDENTITY_FILE "${DCL_PACKAGE_SDK_INCLUDE}/DclSdkIdentity.cmake")
dcl_private_compile_settings(dcl_form_bindings)
target_link_libraries(dcl_form_bindings PRIVATE dcl_form_bindings_private)
# Keep executable outputs alongside the other project executables in the common tree.
set_target_properties(dcl_form_bindings PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")

if(BUILD_TESTING)
    set(grid_oracle_header "${PROJECT_BINARY_DIR}/generated/$<CONFIG>/PropertyGridOracle.hpp")
    add_custom_command(OUTPUT "${grid_oracle_header}"
        COMMAND $<TARGET_FILE:dcl_form_bindings>
            --form "${PROJECT_SOURCE_DIR}/tests/fixtures/property-grid-layout.dclForm"
            --output-root "${PROJECT_BINARY_DIR}/generated/$<CONFIG>" --output "${grid_oracle_header}"
        DEPENDS dcl_form_bindings "${PROJECT_SOURCE_DIR}/tests/fixtures/property-grid-layout.dclForm"
        VERBATIM)
    add_custom_target(dcl_property_grid_oracle_generate DEPENDS "${grid_oracle_header}")
    set(file_dialog_oracle_header "${PROJECT_BINARY_DIR}/generated/$<CONFIG>/FileDialogOracle.hpp")
    add_custom_command(OUTPUT "${file_dialog_oracle_header}"
        COMMAND $<TARGET_FILE:dcl_form_bindings>
            --form "${PROJECT_SOURCE_DIR}/tests/fixtures/file-dialog-layout.dclForm"
            --output-root "${PROJECT_BINARY_DIR}/generated/$<CONFIG>" --output "${file_dialog_oracle_header}"
        DEPENDS dcl_form_bindings "${PROJECT_SOURCE_DIR}/tests/fixtures/file-dialog-layout.dclForm"
        VERBATIM)
    add_custom_target(dcl_file_dialog_oracle_generate DEPENDS "${file_dialog_oracle_header}")
    set(list_oracle_header "${PROJECT_BINARY_DIR}/generated/$<CONFIG>/ListOracle.hpp")
    add_custom_command(OUTPUT "${list_oracle_header}"
        COMMAND $<TARGET_FILE:dcl_form_bindings>
            --form "${PROJECT_SOURCE_DIR}/tests/fixtures/list-layout.dclForm"
            --output-root "${PROJECT_BINARY_DIR}/generated/$<CONFIG>" --output "${list_oracle_header}"
        DEPENDS dcl_form_bindings "${PROJECT_SOURCE_DIR}/tests/fixtures/list-layout.dclForm"
        VERBATIM)
    add_custom_target(dcl_list_oracle_generate DEPENDS "${list_oracle_header}")
    set(tree_oracle_header "${PROJECT_BINARY_DIR}/generated/$<CONFIG>/TreeOracle.hpp")
    add_custom_command(OUTPUT "${tree_oracle_header}"
        COMMAND $<TARGET_FILE:dcl_form_bindings>
            --form "${PROJECT_SOURCE_DIR}/tests/fixtures/tree-layout.dclForm"
            --output-root "${PROJECT_BINARY_DIR}/generated/$<CONFIG>" --output "${tree_oracle_header}"
        DEPENDS dcl_form_bindings "${PROJECT_SOURCE_DIR}/tests/fixtures/tree-layout.dclForm"
        VERBATIM)
    add_custom_target(dcl_tree_oracle_generate DEPENDS "${tree_oracle_header}")
    set(splitter_oracle_header "${PROJECT_BINARY_DIR}/generated/$<CONFIG>/SplitterOracle.hpp")
    add_custom_command(OUTPUT "${splitter_oracle_header}"
        COMMAND $<TARGET_FILE:dcl_form_bindings>
            --form "${PROJECT_SOURCE_DIR}/tests/fixtures/splitter-layout.dclForm"
            --output-root "${PROJECT_BINARY_DIR}/generated/$<CONFIG>" --output "${splitter_oracle_header}"
        DEPENDS dcl_form_bindings "${PROJECT_SOURCE_DIR}/tests/fixtures/splitter-layout.dclForm"
        VERBATIM)
    add_custom_target(dcl_splitter_oracle_generate DEPENDS "${splitter_oracle_header}")
    set(pages_oracle_header "${PROJECT_BINARY_DIR}/generated/$<CONFIG>/PagesOracle.hpp")
    add_custom_command(OUTPUT "${pages_oracle_header}"
        COMMAND $<TARGET_FILE:dcl_form_bindings>
            --form "${PROJECT_SOURCE_DIR}/tests/fixtures/pages-layout.dclForm"
            --output-root "${PROJECT_BINARY_DIR}/generated/$<CONFIG>" --output "${pages_oracle_header}"
        DEPENDS dcl_form_bindings "${PROJECT_SOURCE_DIR}/tests/fixtures/pages-layout.dclForm"
        VERBATIM)
    add_custom_target(dcl_pages_oracle_generate DEPENDS "${pages_oracle_header}")
    add_executable(dcl_typed_event_bindings "${PROJECT_SOURCE_DIR}/tests/typed_event_generator.cpp")
    dcl_private_compile_settings(dcl_typed_event_bindings)
    target_link_libraries(dcl_typed_event_bindings PRIVATE dcl_form_bindings_private)
    set_target_properties(dcl_typed_event_bindings PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
    set(binding_fixture_root "${PROJECT_BINARY_DIR}/generated/$<CONFIG>/fixtures")
    set(binding_output_root "${PROJECT_BINARY_DIR}/generated/$<CONFIG>")
    set(stock_load_checks "${binding_output_root}/StockLoadChecks.cpp")
    add_custom_command(OUTPUT "${stock_load_checks}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${binding_output_root}"
        COMMAND $<TARGET_FILE:dcl_typed_event_bindings> --check-stock-loads "${stock_load_checks}"
        DEPENDS dcl_typed_event_bindings VERBATIM)
    add_library(dcl_stock_load_checks OBJECT "${stock_load_checks}")
    dcl_private_compile_settings(dcl_stock_load_checks)
    target_link_libraries(dcl_stock_load_checks PRIVATE Dcl::Forms)
    set(binding_fixture_files
        "${binding_fixture_root}/表单.dclForm"
        "${binding_fixture_root}/Large.dclForm"
        "${binding_fixture_root}/Upper.dclForm"
        "${binding_fixture_root}/TypedEvents.dclForm"
        "${binding_fixture_root}/NativeRanges.dclForm"
        "${binding_fixture_root}/ControlInput.dclForm"
        "${binding_fixture_root}/PaintedControls.dclForm")
    add_custom_command(OUTPUT ${binding_fixture_files}
        COMMAND $<TARGET_FILE:dcl_forms_consumer> --fixtures "${binding_fixture_root}"
        DEPENDS dcl_forms_consumer "${PROJECT_SOURCE_DIR}/tests/fixtures/ownership-parent.dclForm"
        VERBATIM)
    add_custom_target(dcl_form_bindings_fixtures DEPENDS ${binding_fixture_files})
    add_custom_command(OUTPUT "${binding_output_root}/Sample.hpp" "${binding_output_root}/Large.hpp" "${binding_output_root}/Upper.hpp"
        BYPRODUCTS "${binding_output_root}/Large.hpp.lib" "${binding_output_root}/Upper.hpp.lib"
        COMMAND $<TARGET_FILE:dcl_form_bindings> --form "${binding_fixture_root}/表单.dclForm"
            --output-root "${binding_output_root}"
            --output "${binding_output_root}/Sample.hpp"
        COMMAND $<TARGET_FILE:dcl_form_bindings> --form "${binding_fixture_root}/Large.dclForm"
            --output-root "${binding_output_root}"
            --output "${binding_output_root}/Large.hpp"
        COMMAND $<TARGET_FILE:dcl_form_bindings> --form "${binding_fixture_root}/Upper.dclForm"
            --output-root "${binding_output_root}"
            --output "${binding_output_root}/Upper.hpp"
        DEPENDS dcl_form_bindings ${binding_fixture_files} VERBATIM)
    add_custom_command(OUTPUT "${binding_output_root}/TypedEvents.hpp" "${binding_output_root}/TypedEvents.handlers.inc"
        COMMAND $<TARGET_FILE:dcl_typed_event_bindings> --form "${binding_fixture_root}/TypedEvents.dclForm"
            --output-root "${binding_output_root}"
            --output "${binding_output_root}/TypedEvents.hpp"
        COMMAND $<TARGET_FILE:dcl_typed_event_bindings> --form "${binding_fixture_root}/TypedEvents.dclForm"
            --output-root "${binding_output_root}"
            --output "${binding_output_root}/TypedEvents.handlers.inc" --emit-handler-declarations
        DEPENDS dcl_typed_event_bindings ${binding_fixture_files} VERBATIM)
    add_custom_command(OUTPUT "${binding_output_root}/NativeRanges.hpp" "${binding_output_root}/NativeRanges.handlers.inc"
        COMMAND $<TARGET_FILE:dcl_form_bindings> --form "${binding_fixture_root}/NativeRanges.dclForm"
            --output-root "${binding_output_root}"
            --output "${binding_output_root}/NativeRanges.hpp"
        COMMAND $<TARGET_FILE:dcl_form_bindings> --form "${binding_fixture_root}/NativeRanges.dclForm"
            --output-root "${binding_output_root}"
            --output "${binding_output_root}/NativeRanges.handlers.inc" --emit-handler-declarations
        DEPENDS dcl_form_bindings ${binding_fixture_files} VERBATIM)
    add_custom_command(OUTPUT "${binding_output_root}/ControlInput.hpp" "${binding_output_root}/ControlInput.handlers.inc"
        COMMAND $<TARGET_FILE:dcl_form_bindings> --form "${binding_fixture_root}/ControlInput.dclForm"
            --output-root "${binding_output_root}"
            --output "${binding_output_root}/ControlInput.hpp"
        COMMAND $<TARGET_FILE:dcl_form_bindings> --form "${binding_fixture_root}/ControlInput.dclForm"
            --output-root "${binding_output_root}"
            --output "${binding_output_root}/ControlInput.handlers.inc" --emit-handler-declarations
        DEPENDS dcl_form_bindings ${binding_fixture_files} VERBATIM)
    add_custom_command(OUTPUT "${binding_output_root}/PaintedControls.hpp" "${binding_output_root}/PaintedControls.handlers.inc"
        COMMAND $<TARGET_FILE:dcl_typed_event_bindings> --form "${binding_fixture_root}/PaintedControls.dclForm"
            --output-root "${binding_output_root}"
            --output "${binding_output_root}/PaintedControls.hpp"
        COMMAND $<TARGET_FILE:dcl_typed_event_bindings> --form "${binding_fixture_root}/PaintedControls.dclForm"
            --output-root "${binding_output_root}"
            --output "${binding_output_root}/PaintedControls.handlers.inc" --emit-handler-declarations
        DEPENDS dcl_typed_event_bindings ${binding_fixture_files} VERBATIM)
    add_custom_target(dcl_form_bindings_generate DEPENDS "${binding_output_root}/PaintedControls.hpp" "${binding_output_root}/PaintedControls.handlers.inc" "${binding_output_root}/ControlInput.hpp" "${binding_output_root}/ControlInput.handlers.inc" "${binding_output_root}/NativeRanges.hpp" "${binding_output_root}/NativeRanges.handlers.inc" "${binding_output_root}/TypedEvents.hpp" "${binding_output_root}/TypedEvents.handlers.inc" "${binding_output_root}/Sample.hpp" "${binding_output_root}/Large.hpp" "${binding_output_root}/Upper.hpp")
    add_executable(dcl_form_bindings_consumer "${PROJECT_SOURCE_DIR}/tests/public_form_bindings_consumer.cpp")
    dcl_private_compile_settings(dcl_form_bindings_consumer)
    target_link_libraries(dcl_form_bindings_consumer PRIVATE Dcl::Forms)
    target_include_directories(dcl_form_bindings_consumer PRIVATE "${binding_output_root}" "${PROJECT_SOURCE_DIR}/tests")
    add_dependencies(dcl_form_bindings_consumer dcl_form_bindings_generate)
    # Embedded debug information keeps the shared precompiled header independent of any compiler PDB.
    # /Z7 also replaces the /Zi that Release adds for every target.
    set_target_properties(dcl_form_bindings_consumer PROPERTIES MSVC_DEBUG_INFORMATION_FORMAT Embedded)
    target_compile_options(dcl_form_bindings_consumer PRIVATE /Z7)
    target_precompile_headers(dcl_form_bindings_consumer PRIVATE <GeneratedExample.hpp>)
    foreach(kind RANGE 1 22)
        set(case_source "${CMAKE_CURRENT_BINARY_DIR}/negative_${kind}.cpp")
        file(CONFIGURE OUTPUT "${case_source}" CONTENT
            "#define DCL_NEGATIVE @kind@
#include \"form_bindings_negative.cpp\"
" @ONLY)
        add_executable(dcl_form_bindings_negative_${kind} EXCLUDE_FROM_ALL "${case_source}")
        set_property(TARGET dcl_form_bindings_negative_${kind} PROPERTY DCL_COMPILE_NEGATIVE TRUE)
        dcl_private_compile_settings(dcl_form_bindings_negative_${kind})
        target_link_libraries(dcl_form_bindings_negative_${kind} PRIVATE Dcl::Forms)
        target_include_directories(dcl_form_bindings_negative_${kind} PRIVATE "${binding_output_root}" "${PROJECT_SOURCE_DIR}/tests")
        set_target_properties(dcl_form_bindings_negative_${kind} PROPERTIES MSVC_DEBUG_INFORMATION_FORMAT Embedded)
        target_compile_options(dcl_form_bindings_negative_${kind} PRIVATE /Z7)
        target_precompile_headers(dcl_form_bindings_negative_${kind} REUSE_FROM dcl_form_bindings_consumer)
    endforeach()
    configure_file("${PROJECT_SOURCE_DIR}/tests/form_bindings_negative_group.proj.in"
        "${PROJECT_BINARY_DIR}/binding-negative-group.proj" @ONLY)
    add_test(NAME dcl_binding_compile_failures COMMAND "${CMAKE_COMMAND}"
        "-DMSBUILD=${CMAKE_VS_MSBUILD_COMMAND}" "-DGROUP=${PROJECT_BINARY_DIR}/binding-negative-group.proj"
        "-DCONFIG=$<CONFIG>" "-DLOG_ROOT=${PROJECT_BINARY_DIR}/test-logs/$<CONFIG>/bindings"
        -P "${PROJECT_SOURCE_DIR}/tests/form_bindings_negative.cmake")
    set_tests_properties(dcl_binding_compile_failures PROPERTIES TIMEOUT 120)
endif()
