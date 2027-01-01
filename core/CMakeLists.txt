# vsx7_core: the C++17 engine + front-panel library (SPEC §9.4). No JUCE.
file(GLOB VSX7_CORE_SOURCES CONFIGURE_DEPENDS
  ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/fm/*.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/sysex/*.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/panel/*.cpp)

# MSFA (Apache-2.0, from Dexed source/msfa). Only the files VSX-7 uses are built.
set(VSX7_MSFA_SOURCES
  ${CMAKE_CURRENT_SOURCE_DIR}/fm/third_party/msfa/sin.cc
  ${CMAKE_CURRENT_SOURCE_DIR}/fm/third_party/msfa/exp2.cc
  ${CMAKE_CURRENT_SOURCE_DIR}/fm/third_party/msfa/fm_op_kernel.cc
  ${CMAKE_CURRENT_SOURCE_DIR}/fm/third_party/msfa/fm_core.cc)

add_library(vsx7_core STATIC ${VSX7_CORE_SOURCES} ${VSX7_MSFA_SOURCES})
target_include_directories(vsx7_core
  PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}/include
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}
          ${CMAKE_CURRENT_SOURCE_DIR}/fm/third_party/msfa
          ${CMAKE_CURRENT_SOURCE_DIR}/fm/shim/msfa
          ${CMAKE_SOURCE_DIR}/third_party/r8brain)
# Internal headers are visible to tests and tools through this interface target.
add_library(vsx7_core_internal INTERFACE)
target_include_directories(vsx7_core_internal INTERFACE
  ${CMAKE_CURRENT_SOURCE_DIR}
  ${CMAKE_CURRENT_SOURCE_DIR}/fm/third_party/msfa
  ${CMAKE_CURRENT_SOURCE_DIR}/fm/shim/msfa
  ${CMAKE_SOURCE_DIR}/third_party/r8brain)
target_link_libraries(vsx7_core_internal INTERFACE vsx7_core)

vsx7_set_strict_fp(vsx7_core)
# r8brain (included only by instrument.cpp) pulls in <windows.h> on Windows;
# NOMINMAX keeps its min/max macros away from std::min/std::max. PRIVATE, so
# JUCE targets, which define NOMINMAX themselves, are not affected.
target_compile_definitions(vsx7_core PRIVATE $<$<PLATFORM_ID:Windows>:NOMINMAX>)
set_source_files_properties(${VSX7_MSFA_SOURCES} PROPERTIES COMPILE_OPTIONS
  "$<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wno-unused-variable;-Wno-sign-compare;-Wno-deprecated-declarations;-Wno-unused-function>")
if(VSX7_SUBNORMAL_CHECKS)
  target_compile_definitions(vsx7_core PUBLIC VSX7_SUBNORMAL_CHECKS=1)
endif()
if(NOT MSVC)
  find_package(Threads)
  if(Threads_FOUND AND NOT EMSCRIPTEN)
    target_link_libraries(vsx7_core PUBLIC Threads::Threads)
  endif()
endif()
