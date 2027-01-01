include(CMakePackageConfigHelpers)
set_target_properties(dcl_runtime PROPERTIES EXPORT_NAME Runtime)
set_target_properties(dcl_runtime_static PROPERTIES EXPORT_NAME RuntimeStatic)
set_target_properties(dcl_zlib_static PROPERTIES EXPORT_NAME ZlibStatic)
install(TARGETS dcl_runtime EXPORT DclRuntimeTargets
    RUNTIME DESTINATION bin/$<CONFIG> ARCHIVE DESTINATION lib/$<CONFIG>)
install(TARGETS dcl_runtime_static dcl_zlib_static EXPORT DclRuntimeTargets
    ARCHIVE DESTINATION lib/$<CONFIG>)
install(TARGETS dcl_meter_package RUNTIME DESTINATION bin/$<CONFIG> ARCHIVE DESTINATION lib/$<CONFIG>)
install(TARGETS dcl_form_bindings EXPORT DclRuntimeTargets RUNTIME DESTINATION bin/$<CONFIG>)
install(TARGETS dcl_designer RUNTIME DESTINATION bin/$<CONFIG>)
set_target_properties(dcl_meter_classes_static PROPERTIES EXPORT_NAME MeterStatic)
install(TARGETS dcl_meter_classes_static EXPORT DclMeterStaticTargets
    ARCHIVE DESTINATION lib/$<CONFIG>)
# Static archives refer to the compiler PDB. DLLs and executables use the linker PDB.
foreach(target IN ITEMS dcl_runtime_static dcl_zlib_static dcl_meter_classes_static)
    set_target_properties(${target} PROPERTIES
        COMPILE_PDB_NAME "${target}"
        COMPILE_PDB_OUTPUT_DIRECTORY "$<TARGET_FILE_DIR:${target}>")
    install(FILES "$<TARGET_FILE_DIR:${target}>/${target}.pdb" DESTINATION lib/$<CONFIG> OPTIONAL)
endforeach()
foreach(target IN ITEMS dcl_runtime dcl_meter_package dcl_form_bindings dcl_designer)
    install(FILES "$<TARGET_PDB_FILE:${target}>" DESTINATION bin/$<CONFIG> OPTIONAL)
endforeach()
install(DIRECTORY "${PROJECT_SOURCE_DIR}/include/dcl" DESTINATION include
    PATTERN designer_host.hpp EXCLUDE PATTERN form_bindings.hpp EXCLUDE)
install(FILES "${DCL_PACKAGE_SDK_INCLUDE}/dcl/package_build.hpp" DESTINATION include/dcl)
install(FILES "${PROJECT_SOURCE_DIR}/examples/custom-meter/include/dcl_example/meter.hpp"
    "${PROJECT_SOURCE_DIR}/examples/custom-meter/include/dcl_example/meter_api.hpp" DESTINATION include/dcl_example)
install(FILES "${PROJECT_SOURCE_DIR}/src/platform/windows/dcl.manifest"
    "${PROJECT_SOURCE_DIR}/src/platform/windows/resources/button_captions.rc" DESTINATION share/dcl)
install(FILES "${dcl_webview2_loader}" DESTINATION lib)
install(FILES "${webview2_sdk_SOURCE_DIR}/LICENSE.txt" "${webview2_sdk_SOURCE_DIR}/NOTICE.txt"
    DESTINATION share/dcl/webview2)
install(FILES "${PROJECT_SOURCE_DIR}/LICENSE" DESTINATION share/dcl)
install(FILES "${PROJECT_SOURCE_DIR}/third_party/nlohmann_json/LICENSE.MIT" DESTINATION share/dcl/nlohmann_json)
install(FILES "${PROJECT_SOURCE_DIR}/third_party/zlib/LICENSE" DESTINATION share/dcl/zlib)
install(EXPORT DclRuntimeTargets NAMESPACE Dcl:: DESTINATION lib/cmake/Dcl)
install(EXPORT DclMeterStaticTargets NAMESPACE DclExample:: DESTINATION lib/cmake/Dcl)
configure_package_config_file("${PROJECT_SOURCE_DIR}/tools/DclConfig.cmake.in"
    "${PROJECT_BINARY_DIR}/generated/sdk/DclConfig.cmake" INSTALL_DESTINATION lib/cmake/Dcl)
write_basic_package_version_file("${PROJECT_BINARY_DIR}/generated/sdk/DclConfigVersion.cmake"
    VERSION ${PROJECT_VERSION} COMPATIBILITY ExactVersion)
set(identity "")
foreach(name DCL_PACKAGE_ABI_REVISION DCL_PACKAGE_SDK_BUILD DCL_PACKAGE_COMPILER DCL_PACKAGE_COMPILER_FULL
    DCL_PACKAGE_COMPILER_BUILD DCL_PACKAGE_STL_VERSION DCL_PACKAGE_STL_UPDATE DCL_PACKAGE_MACHINE)
    string(APPEND identity "set(${name} \"${${name}}\")\n")
endforeach()
file(CONFIGURE OUTPUT "${PROJECT_BINARY_DIR}/generated/sdk/DclSdkIdentity.cmake" CONTENT "${identity}" @ONLY)
install(FILES "${PROJECT_BINARY_DIR}/generated/sdk/DclConfig.cmake"
    "${PROJECT_BINARY_DIR}/generated/sdk/DclConfigVersion.cmake"
    "${PROJECT_BINARY_DIR}/generated/sdk/DclSdkIdentity.cmake"
    "${PROJECT_SOURCE_DIR}/tools/component-package-target.cmake"
    "${PROJECT_SOURCE_DIR}/tools/static-application.cmake" DESTINATION lib/cmake/Dcl)
install(DIRECTORY "${PROJECT_SOURCE_DIR}/docs/" DESTINATION share/dcl FILES_MATCHING PATTERN "*-usage.md")
# A reinstall updates both generated-header and native linker dependencies.
install(CODE [[
    file(TOUCH "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/cmake/Dcl/DclSdkIdentity.cmake")
    foreach(binary IN LISTS CMAKE_INSTALL_MANIFEST_FILES)
        if(binary MATCHES "[.](lib|dll|exe|pdb)$")
            file(TOUCH_NOCREATE "$ENV{DESTDIR}${binary}")
        endif()
    endforeach()
]])
