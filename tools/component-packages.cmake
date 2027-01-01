# Exact SDK identity and package resources for the shared runtime.
file(GLOB_RECURSE dcl_sdk_inputs CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/include/dcl/*"
    "${PROJECT_SOURCE_DIR}/src/core/*" "${PROJECT_SOURCE_DIR}/src/persistence/*"
    "${PROJECT_SOURCE_DIR}/src/forms/*" "${PROJECT_SOURCE_DIR}/src/form_files/*"
    "${PROJECT_SOURCE_DIR}/src/platform/windows/*" "${PROJECT_SOURCE_DIR}/src/graphics/*"
    "${PROJECT_SOURCE_DIR}/src/controls/*")
list(APPEND dcl_sdk_inputs "${PROJECT_SOURCE_DIR}/third_party/nlohmann_json/json.hpp" "${CMAKE_CURRENT_LIST_FILE}" "${CMAKE_CURRENT_LIST_DIR}/component-package-target.cmake")
list(SORT dcl_sdk_inputs)
file(STRINGS "${PROJECT_SOURCE_DIR}/include/dcl/package_abi.h" dcl_package_abi_line
    REGEX "^#define DCL_PACKAGE_ABI_REVISION +[0-9]+u?$")
string(REGEX MATCH "[0-9]+" DCL_PACKAGE_ABI_REVISION "${dcl_package_abi_line}")
set(dcl_sdk_material "DCL-package-ABI-${DCL_PACKAGE_ABI_REVISION};C++20;pack16;DLL-CRT;RTTI;EHsc;native-wchar;")
foreach(input IN LISTS dcl_sdk_inputs)
    file(SHA256 "${input}" hash)
    file(RELATIVE_PATH name "${PROJECT_SOURCE_DIR}" "${input}")
    string(APPEND dcl_sdk_material "${name}:${hash}\n")
endforeach()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${dcl_sdk_inputs})
string(SHA256 DCL_PACKAGE_SDK_BUILD "${dcl_sdk_material}")
set(DCL_PACKAGE_SDK_INCLUDE "${PROJECT_BINARY_DIR}/generated/sdk")
file(MAKE_DIRECTORY "${DCL_PACKAGE_SDK_INCLUDE}/dcl")


if(NOT CMAKE_CXX_COMPILER_VERSION MATCHES "^([0-9]+)\.([0-9]+)\.([0-9]+)\.([0-9]+)$")
    message(FATAL_ERROR "DCL requires the full MSVC compiler version for package admission")
endif()
math(EXPR DCL_PACKAGE_COMPILER "${CMAKE_MATCH_1} * 100 + ${CMAKE_MATCH_2}")
math(EXPR DCL_PACKAGE_COMPILER_FULL "${CMAKE_MATCH_1} * 10000000 + ${CMAKE_MATCH_2} * 100000 + ${CMAKE_MATCH_3}")
set(DCL_PACKAGE_COMPILER_BUILD "${CMAKE_MATCH_4}")
cmake_path(GET CMAKE_CXX_COMPILER PARENT_PATH dcl_toolset)
foreach(level RANGE 1 3)
    cmake_path(GET dcl_toolset PARENT_PATH dcl_toolset)
endforeach()
file(STRINGS "${dcl_toolset}/include/yvals_core.h" dcl_stl_version REGEX "^#define _MSVC_STL_VERSION +[0-9]+")
file(STRINGS "${dcl_toolset}/include/yvals_core.h" dcl_stl_update REGEX "^#define _MSVC_STL_UPDATE +[0-9]+")
string(REGEX MATCH "[0-9]+" DCL_PACKAGE_STL_VERSION "${dcl_stl_version}")
string(REGEX MATCH "[0-9]+" DCL_PACKAGE_STL_UPDATE "${dcl_stl_update}")
if(NOT DCL_PACKAGE_STL_VERSION OR NOT DCL_PACKAGE_STL_UPDATE)
    message(FATAL_ERROR "DCL could not identify the selected MSVC STL")
endif()
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(DCL_PACKAGE_MACHINE 34404)
else()
    set(DCL_PACKAGE_MACHINE 332)
endif()

include("${CMAKE_CURRENT_LIST_DIR}/component-package-target.cmake")

# Written only when the content differs, so a configure without SDK changes rebuilds nothing.
file(CONFIGURE OUTPUT "${DCL_PACKAGE_SDK_INCLUDE}/dcl/package_build.hpp" CONTENT
    "#pragma once
#define DCL_PACKAGE_SDK_BUILD \"${DCL_PACKAGE_SDK_BUILD}\"
#define DCL_PACKAGE_EXPECTED_COMPILER ${DCL_PACKAGE_COMPILER_FULL}
#define DCL_PACKAGE_EXPECTED_STL ${DCL_PACKAGE_STL_VERSION}
#define DCL_PACKAGE_EXPECTED_STL_UPDATE ${DCL_PACKAGE_STL_UPDATE}
" @ONLY)
