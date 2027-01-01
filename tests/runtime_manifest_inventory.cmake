function(dcl_collect_manifest_executables directory output)
    get_property(targets DIRECTORY "${directory}" PROPERTY BUILDSYSTEM_TARGETS)
    set(executables "")
    foreach(target IN LISTS targets)
        get_target_property(kind ${target} TYPE)
        get_target_property(compile_negative ${target} DCL_COMPILE_NEGATIVE)
        if(kind STREQUAL "EXECUTABLE" AND NOT compile_negative)
            list(APPEND executables ${target})
        endif()
    endforeach()
    get_property(children DIRECTORY "${directory}" PROPERTY SUBDIRECTORIES)
    foreach(child IN LISTS children)
        dcl_collect_manifest_executables("${child}" child_executables)
        list(APPEND executables ${child_executables})
    endforeach()
    set(${output} "${executables}" PARENT_SCOPE)
endfunction()

dcl_collect_manifest_executables("${PROJECT_SOURCE_DIR}" dcl_manifest_executables)
list(SORT dcl_manifest_executables)
set(dcl_runtime_executables "")
foreach(target IN LISTS dcl_manifest_executables)
    # CMake computes this compatible property through the complete link graph,
    # including configuration-dependent and private static dependencies.
    string(APPEND dcl_runtime_executables
        "$<$<BOOL:$<TARGET_PROPERTY:${target},DCL_RUNTIME_ID>>:    \"${target}\",\n>")
endforeach()
file(GENERATE OUTPUT "${PROJECT_BINARY_DIR}/generated/$<CONFIG>/runtime_executable_targets.hpp"
    CONTENT "#pragma once\ninline constexpr const char* RuntimeExecutableTargets[]{\n${dcl_runtime_executables}};\n")
