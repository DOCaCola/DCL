# This directory contains application-owned source. Generation writes only in the build tree.
set(DCL_GENERATED_FORM_EXAMPLE_DIR "${CMAKE_CURRENT_SOURCE_DIR}" CACHE PATH "User-owned generated form example inputs")
set(generated_form_header_root "${PROJECT_BINARY_DIR}/generated/$<CONFIG>")
add_executable(dcl_generated_form_example WIN32
    "${DCL_GENERATED_FORM_EXAMPLE_DIR}/main.cpp"
    "${DCL_GENERATED_FORM_EXAMPLE_DIR}/behavior.cpp")
dcl_private_compile_settings(dcl_generated_form_example)
dcl_use_static_runtime(dcl_generated_form_example)
target_link_options(dcl_generated_form_example PRIVATE /OPT:REF /INCREMENTAL:NO /WX:4199
    "/MAP:$<TARGET_FILE_DIR:dcl_generated_form_example>/dcl_generated_form_example.map")
target_include_directories(dcl_generated_form_example PRIVATE "${DCL_GENERATED_FORM_EXAMPLE_DIR}" "${generated_form_header_root}")
# Direct ordering also protects main.cpp's first inclusion of the generated header.
dcl_generate_form_header(dcl_generated_form_example
    FORM "${DCL_GENERATED_FORM_EXAMPLE_DIR}/MainForm.dclForm"
    OUTPUT "${generated_form_header_root}/GeneratedExample.hpp" ALWAYS_TARGET dcl_generated_form_generate)
if(BUILD_TESTING)
    add_test(NAME dcl_generated_form_link_map
        COMMAND ${CMAKE_COMMAND}
            "-DDCL_MAP=$<TARGET_FILE_DIR:dcl_generated_form_example>/dcl_generated_form_example.map"
            -P "${PROJECT_SOURCE_DIR}/tools/verify-static-map.cmake")
    set_tests_properties(dcl_generated_form_link_map PROPERTIES LABELS static_distribution)
    add_dependencies(dcl_form_bindings_consumer dcl_generated_form_generate)
    foreach(kind RANGE 1 6)
        add_dependencies(dcl_form_bindings_negative_${kind} dcl_generated_form_generate)
    endforeach()
endif()
set_target_properties(dcl_generated_form_example PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
add_custom_target(run_dcl_generated_form_example
    COMMAND $<TARGET_FILE:dcl_generated_form_example>
    DEPENDS dcl_generated_form_example
    USES_TERMINAL VERBATIM)
