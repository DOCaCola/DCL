add_executable(dcl_component_workbench WIN32 main.cpp)
dcl_private_compile_settings(dcl_component_workbench)
dcl_use_static_runtime(dcl_component_workbench)
target_link_libraries(dcl_component_workbench PRIVATE DclExample::MeterStatic)
target_include_directories(dcl_component_workbench PRIVATE "${PROJECT_BINARY_DIR}/generated/$<CONFIG>")
dcl_generate_form_header(dcl_component_workbench FORM ComponentWorkbench.dclForm
    OUTPUT "${PROJECT_BINARY_DIR}/generated/$<CONFIG>/ComponentWorkbench.hpp" PACKAGES dcl_meter_package)
dcl_generate_form_header(dcl_component_workbench FORM catalog/Catalog.dclForm
    OUTPUT "${PROJECT_BINARY_DIR}/generated/$<CONFIG>/Catalog.hpp" DEPENDS catalog/CatalogFrame.dclForm)
set_target_properties(dcl_component_workbench PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
