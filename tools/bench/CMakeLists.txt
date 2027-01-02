# Benchmark (SPEC §9.1, AC-N1.1). Built natively and with Emscripten.
add_executable(vsx7_bench bench.cpp)
target_link_libraries(vsx7_bench PRIVATE vsx7_core_internal)
vsx7_set_strict_fp(vsx7_bench)
if(EMSCRIPTEN)
  target_link_options(vsx7_bench PRIVATE -sNODERAWFS=1 -sALLOW_MEMORY_GROWTH=1 -sENVIRONMENT=node -sEXIT_RUNTIME=1)
endif()

# AC-N1.1: native < 5 % and WASM < 25 % of real time (median of 5 runs).
# Not with sanitizers: their overhead makes the limit meaningless, and the linux-asan preset does not build the benchmark.
if(EMSCRIPTEN)
  add_test(NAME "AC-N1.1_bench_wasm" COMMAND node $<TARGET_FILE:vsx7_bench> --limit 25)
  set_tests_properties(AC-N1.1_bench_wasm PROPERTIES LABELS "bench" RUN_SERIAL TRUE)
elseif(NOT TEMPLATE_ENABLE_SANITIZERS)
  add_test(NAME "AC-N1.1_bench_native" COMMAND vsx7_bench --limit 5)
  set_tests_properties(AC-N1.1_bench_native PROPERTIES LABELS "bench" RUN_SERIAL TRUE)
endif()
