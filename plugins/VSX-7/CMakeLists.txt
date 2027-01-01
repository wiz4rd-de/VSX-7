# The desktop shells of VSX-7: VST3, AU (macOS), LV2 (Linux) and the standalone app (SPEC §9.3).
# The interface is drawn by JUCE components (source/ui); no web view and no browser is involved.

set(VSX7_UI_SOURCES
  source/ui/algorithms.cpp
  source/ui/algorithms.h
  source/ui/controls.cpp
  source/ui/controls.h
  source/ui/front_panel.cpp
  source/ui/front_panel.h
  source/ui/keyboard.cpp
  source/ui/keyboard.h
  source/ui/model.cpp
  source/ui/model.h
  source/ui/overlays.cpp
  source/ui/overlays.h
  source/ui/physical_keys.cpp
  source/ui/physical_keys.h
  source/ui/programmer.cpp
  source/ui/programmer.h
  source/ui/root.cpp
  source/ui/root.h
  source/ui/theme.cpp
  source/ui/theme.h
  source/ui/ui_data.inc)

add_template_plugin(VSX-7
  PRODUCT_NAME "VSX-7"
  VERSION      0.1.0
  PLUGIN_CODE  Vsxf
  TYPE         instrument
  SOURCES
    source/editor.cpp
    source/editor.h
    source/host_params.cpp
    source/host_params.h
    source/processor.cpp
    source/processor.h
    shell/persistence.cpp
    shell/persistence.h
    shell/system_scale.cpp
    shell/system_scale.h
    ${VSX7_UI_SOURCES})

# What add_template_plugin() sets differently from SPEC §9.3: VSX-7 transmits SysEx, its editor plays
# notes and takes text, and it never records audio.
set_target_properties(VSX-7 PROPERTIES
  JUCE_DESCRIPTION "6-operator FM synthesizer"
  JUCE_NEEDS_MIDI_OUTPUT TRUE
  JUCE_EDITOR_WANTS_KEYBOARD_FOCUS TRUE
  JUCE_MICROPHONE_PERMISSION_ENABLED FALSE
  JUCE_HARDENED_RUNTIME_ENABLED TRUE)

juce_add_binary_data(Vsx7Fonts NAMESPACE vsx7_fonts HEADER_NAME Vsx7Fonts.h SOURCES
  resources/BarlowCondensed-Medium.ttf
  resources/BarlowCondensed-SemiBold.ttf
  resources/Oswald-Medium.ttf)
set_target_properties(Vsx7Fonts PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_include_directories(VSX-7 PUBLIC source shell)
# Vendored code: its headers are exempt from the warnings that are errors here.
target_include_directories(VSX-7 SYSTEM PRIVATE ${PROJECT_SOURCE_DIR}/core/fm/third_party/msfa)
target_link_libraries(VSX-7
  PRIVATE Vsx7Fonts
  PUBLIC vsx7_core_internal vsx7_bridge)

# Lets the editor tests run the message loop for a while (PUBLIC: JUCE is compiled into the plugin).
target_compile_definitions(VSX-7 PUBLIC JUCE_MODAL_LOOPS_PERMITTED=1)

if(APPLE)
  target_link_libraries(VSX-7 PRIVATE "-framework Carbon")  # keyboard layout (source/ui/physical_keys.cpp)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  target_link_libraries(VSX-7 PRIVATE ${CMAKE_DL_LIBS})
endif()

# The custom standalone app (StandalonePluginHolder + DocumentWindow).
target_compile_definitions(VSX-7 PUBLIC JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)
target_sources(VSX-7_Standalone PRIVATE source/standalone_app.cpp)

if(TEMPLATE_BUILD_TESTS)
  # The interface tests open the real editor; they get a virtual screen where there is none. The
  # variable is the launcher of the targets that are created while it is set.
  if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
    set(CMAKE_CROSSCOMPILING_EMULATOR "${PROJECT_SOURCE_DIR}/scripts/with-display.sh")
  endif()
  template_add_plugin_tests(VSX-7 SOURCES
    tests/persistence_tests.cpp
    tests/plugin_tests.cpp
    tests/system_scale_tests.cpp
    tests/ui_tests.cpp)
  unset(CMAKE_CROSSCOMPILING_EMULATOR)
  target_compile_definitions(VSX-7Tests PRIVATE VSX7_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
  # AC-PL1 (pluginval, strictness 10 instead of the required 5) comes with add_template_plugin().

  # Nothing may bring a browser engine back (D-PL8).
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_test(NAME "D-PL8 no web view in the desktop builds"
      COMMAND "${PROJECT_SOURCE_DIR}/scripts/check-no-webview.sh"
        $<TARGET_FILE:VSX-7_Standalone> $<TARGET_FILE:VSX-7_VST3> $<TARGET_FILE:VSX-7_LV2>)
  endif()
endif()
