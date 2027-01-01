cmake_minimum_required(VERSION 3.25)

project(VSX7 VERSION 0.1.0 DESCRIPTION "VSX-7, a 6-operator FM synthesizer" LANGUAGES C CXX)

# =================================================================================================
# Vendor settings (AudioPluginsTemplate). Hosts store these values in projects and presets: after
# the first public release they must never change (docs/FIXED_DECISIONS.md, D-PL16).
# =================================================================================================
set(TEMPLATE_COMPANY_NAME      "Marco Funk")
set(TEMPLATE_COMPANY_WEBSITE   "https://github.com/wiz4rd-de")
set(TEMPLATE_BUNDLE_ID_PREFIX  "io.github.wiz4rd-de")           # -> io.github.wiz4rd-de.VSX-7
set(TEMPLATE_LV2_URI_PREFIX    "https://github.com/wiz4rd-de")  # -> .../VSX-7
set(TEMPLATE_MANUFACTURER_CODE "Mfnk")

# =================================================================================================
# Options. The engine also builds without JUCE: alone (VSX7_BUILD_PLUGIN=OFF) and as WebAssembly.
# =================================================================================================
option(VSX7_BUILD_PLUGIN "Build the JUCE plugins and the standalone app" ON)
option(VSX7_BUILD_WEB "Build the WebAssembly module for the web page (Emscripten only)" OFF)
option(TEMPLATE_BUILD_TESTS "Build unit tests and register them with CTest" ${PROJECT_IS_TOP_LEVEL})

if(EMSCRIPTEN)
  set(VSX7_BUILD_PLUGIN OFF CACHE BOOL "" FORCE)
endif()
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# =================================================================================================
# AudioPluginsCore (pinned in cmake/Versions.cmake): compiler settings, JUCE, Catch2, pluginval,
# add_template_plugin() and the test harness. Builds without the plugin take only its Catch2 pin
# (tests/CMakeLists.txt); the web module needs nothing from it.
# =================================================================================================
if(VSX7_BUILD_PLUGIN OR TEMPLATE_BUILD_TESTS)
  include(cmake/Versions.cmake)
  include(cmake/FetchCore.cmake)
endif()
if(VSX7_BUILD_PLUGIN)
  include("${TEMPLATE_CORE_DIR}/cmake/TemplateCore.cmake")
else()
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
  set(CMAKE_CXX_EXTENSIONS OFF)
  set(CMAKE_POSITION_INDEPENDENT_CODE ON)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")  # D-PL18
endif()
# The engine and the bridge are C++17 (SPEC §9.4); template::shared asks for C++20 in the plugin.
set(CMAKE_CXX_STANDARD 17)

include(cmake/Vsx7Flags.cmake)

# =================================================================================================
# Code
# =================================================================================================
add_subdirectory(core)
add_subdirectory(bridge)

if(TEMPLATE_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
  add_subdirectory(tools/bench)
endif()
if(VSX7_BUILD_PLUGIN)
  add_subdirectory(plugins)
endif()
if(VSX7_BUILD_WEB)
  add_subdirectory(web)
endif()
