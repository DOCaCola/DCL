# One short host with a linked frame. Its JSON alone fits inline, but the
# combined source and UTF-16 caption require the companion library.
add_library(dcl_compiled_static STATIC tests/compiled_data.cpp)
dcl_private_compile_settings(dcl_compiled_static)
target_link_libraries(dcl_compiled_static PRIVATE dcl_runtime_test)
dcl_package_fixture(dcl_pkg_compiled 0)
target_sources(dcl_pkg_compiled PRIVATE tests/compiled_data.cpp)
foreach(target IN ITEMS dcl_compiled_static dcl_pkg_compiled)
    set(folder "${PROJECT_BINARY_DIR}/generated/${target}")
    file(CONFIGURE OUTPUT "${folder}/Module.dclForm" CONTENT [=[
        {"version":10,"root":{"class":"TForm","name":"Large","components":[
          {"class":"TFrame","name":"Page","frame":"Inner.dclForm","parent":"Large"}]}}
    ]=] @ONLY)
    string(REPEAT "x" 23000 text)
    file(CONFIGURE OUTPUT "${folder}/Inner.dclForm" CONTENT [=[
        {"version":10,"root":{"class":"TFrame","name":"Inner","components":[
          {"class":"TLabel","name":"Text2","parent":"Inner","properties":{"Caption":"@target@@text@"}}]}}
    ]=] @ONLY)
    dcl_generate_form_header(${target} FORM "${folder}/Module.dclForm" OUTPUT "${folder}/$<CONFIG>/Module.hpp")
    target_include_directories(${target} PRIVATE "${folder}/$<CONFIG>")
    target_compile_definitions(${target} PRIVATE DATA_DIRECTORY="${folder}" MODULE_NAME="${target}")
endforeach()
target_link_libraries(dcl_tests PRIVATE dcl_compiled_static)
target_compile_definitions(dcl_tests PRIVATE DCL_DATA_PACKAGE=L"$<TARGET_FILE:dcl_pkg_compiled>")
add_dependencies(dcl_tests dcl_pkg_compiled)

# The module is compiled in a different target from the form that uses it.
dcl_generate_form_header(dcl_compiled_static FORM tests/fixtures/modules/Shared.dclForm
    OUTPUT "generated/dcl_compiled_static/$<CONFIG>/Shared.hpp")
target_sources(dcl_compiled_static PRIVATE tests/shared_module.cpp)
dcl_generate_form_header(dcl_tests FORM tests/fixtures/modules/CommandHost.dclForm
    OUTPUT "generated/$<CONFIG>/CommandHost.hpp")
dcl_generate_form_header(dcl_tests FORM tests/fixtures/modules/Directory.dclForm
    OUTPUT "generated/$<CONFIG>/Directory.hpp")
dcl_generate_form_header(dcl_tests FORM tests/fixtures/modules/Unused.dclForm
    OUTPUT "generated/$<CONFIG>/Unused.hpp")

set(calendar "${PROJECT_BINARY_DIR}/generated/CalendarDates.dclForm")
file(CONFIGURE OUTPUT "${calendar}" CONTENT [=[
    {"version":10,"root":{"class":"TForm","name":"Dates","components":[
      {"class":"TCalendar","name":"Today","parent":"Dates"},
      {"class":"TCalendar","name":"Fixed","parent":"Dates","properties":{"UseCurrentDate":false,"Year":2024,"Month":2,"Day":29}}]}}
]=] @ONLY)
dcl_generate_form_header(dcl_tests FORM "${calendar}" OUTPUT "generated/$<CONFIG>/CalendarDates.hpp")
