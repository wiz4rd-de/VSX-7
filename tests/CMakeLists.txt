# Catch2 suites. The same binary runs natively and under Node (Emscripten).
if(EMSCRIPTEN)  # Catch2 needs exceptions; the flag must reach Catch2 and the code it calls
  string(APPEND CMAKE_CXX_FLAGS " -fwasm-exceptions")
  string(APPEND CMAKE_EXE_LINKER_FLAGS " -fwasm-exceptions")
endif()
# Plugin builds have Catch2 from TemplateCore.cmake; the others fetch the same pinned version here.
if(NOT TARGET Catch2::Catch2)
  include("${TEMPLATE_CORE_DIR}/cmake/CoreVersions.cmake")
  include("${TEMPLATE_CORE_DIR}/cmake/Dependencies.cmake")
  template_fetch_git(Catch2 "https://github.com/catchorg/Catch2.git" "${TEMPLATE_CATCH2_VERSION}")
endif()

file(GLOB_RECURSE VSX7_TEST_SOURCES CONFIGURE_DEPENDS
  ${CMAKE_CURRENT_SOURCE_DIR}/tier1/*.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/tier2/*.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/support/*.cpp)

add_executable(vsx7_tests ${VSX7_TEST_SOURCES})
target_link_libraries(vsx7_tests PRIVATE vsx7_core_internal vsx7_bridge Catch2::Catch2WithMain)
target_include_directories(vsx7_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/support)
target_compile_definitions(vsx7_tests PRIVATE VSX7_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
vsx7_set_strict_fp(vsx7_tests)

if(EMSCRIPTEN)
  foreach(t vsx7_core vsx7_bridge)
    target_compile_options(${t} PRIVATE -fwasm-exceptions)
  endforeach()
  target_link_options(vsx7_tests PRIVATE -sNODERAWFS=1 -sALLOW_MEMORY_GROWTH=1
    -sSTACK_SIZE=8MB -sENVIRONMENT=node -sEXIT_RUNTIME=1)
  add_test(NAME vsx7_tests COMMAND node $<TARGET_FILE:vsx7_tests> --colour-mode none)
else()
  add_test(NAME vsx7_tests COMMAND vsx7_tests --colour-mode none)
  set_tests_properties(vsx7_tests PROPERTIES LABELS unit)
  if(TARGET template_tests)  # the linux-asan preset builds only this target
    add_dependencies(template_tests vsx7_tests)
  endif()
endif()
set_tests_properties(vsx7_tests PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# Licence and branding checks (R-L3, R-L4, R-L5) run with Python.
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
  add_test(NAME "AC-L1.1_licence_check_and_planted_phrase" COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/licence_check.py --self-test
           WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
  add_test(NAME "AC-L4.1_licenses_doc_lists_every_component" COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/licence_check.py --licenses
           WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
  add_test(NAME "AC-L5.1_no_vendor_branding" COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/licence_check.py --branding
           WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
  add_test(NAME "AC-E3.2_tables_match_generator" COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/gen_tables.py --check
           WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
  add_test(NAME "AC-D7.1_default_bank_matches_json" COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/make_default_bank.py --check
           WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
  add_test(NAME "D-PL22_desktop_ui_data_matches_web_ui" COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/gen_ui_data.py --check
           WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
  set_tests_properties("AC-L1.1_licence_check_and_planted_phrase" "AC-L4.1_licenses_doc_lists_every_component"
                       "AC-L5.1_no_vendor_branding" "AC-E3.2_tables_match_generator" PROPERTIES LABELS "licence")
endif()
