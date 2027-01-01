# Browser module: vsx7_core + vsx7_bridge + worklet.cpp -> ui/public/vsx7.{js,wasm,aw.js}
# (SPEC §15.2). Configure only with Emscripten; web/build.sh does this.
if(NOT EMSCRIPTEN)
  message(FATAL_ERROR "VSX7_BUILD_WEB requires Emscripten (use web/build.sh)")
endif()
set(VSX7_WEB_OUT "${CMAKE_SOURCE_DIR}/ui/public" CACHE PATH "Output directory of the web module")
add_executable(vsx7_web worklet.cpp)
target_link_libraries(vsx7_web PRIVATE vsx7_bridge vsx7_core)
vsx7_set_strict_fp(vsx7_web)
set_target_properties(vsx7_web PROPERTIES OUTPUT_NAME vsx7 SUFFIX ".js" RUNTIME_OUTPUT_DIRECTORY "${VSX7_WEB_OUT}")
target_link_options(vsx7_web PRIVATE
  -O3 -msimd128
  -pthread -sAUDIO_WORKLET=1 -sWASM_WORKERS=1 -sPTHREAD_POOL_SIZE=0
  -sENVIRONMENT=web,worker,worklet
  -sMODULARIZE=1 -sEXPORT_NAME=createVsx7Module
  -sINITIAL_MEMORY=67108864 -sSTACK_SIZE=1048576
  -sEXPORTED_RUNTIME_METHODS=UTF8ToString,stringToNewUTF8,HEAPU8,emscriptenRegisterAudioObject,emscriptenGetAudioObject
  -sEXPORTED_FUNCTIONS=_free,_malloc
  -sALLOW_MEMORY_GROWTH=0)
