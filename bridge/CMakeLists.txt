# vsx7_bridge: JSON <-> Command/Event translation shared by the desktop editor
# and the WebAssembly module (SPEC §14 UI bridge). No JUCE.
file(GLOB VSX7_BRIDGE_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)
add_library(vsx7_bridge STATIC ${VSX7_BRIDGE_SOURCES})
target_include_directories(vsx7_bridge PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(vsx7_bridge PUBLIC vsx7_core_internal)
vsx7_set_strict_fp(vsx7_bridge)
