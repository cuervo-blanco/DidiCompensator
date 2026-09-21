add_executable(PerformanceSummaryTests src/SummaryTest.cpp)
target_link_libraries(PerformanceSummaryTests PRIVATE doctest::doctest_with_main)
add_test(NAME PerformanceSummaryTests COMMAND PerformanceSummaryTests)

# Opt-in: timing thresholds are machine-dependent, not ordinary CTest assertions.
option(DIDICOMPENSATOR_BUILD_BENCHMARK "Build the full-processor performance matrix" OFF)
if(DIDICOMPENSATOR_BUILD_BENCHMARK)
    if(DIDICOMPENSATOR_SANITIZER OR NOT CMAKE_BUILD_TYPE STREQUAL "Release")
        message(FATAL_ERROR "Use a separate, uninstrumented Release build for timing")
    endif()
    if(NOT UNIX)
        message(FATAL_ERROR "The benchmark requires CLOCK_THREAD_CPUTIME_ID (macOS/Linux)")
    endif()
    execute_process(COMMAND git describe --always --dirty
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} OUTPUT_VARIABLE benchmark_revision OUTPUT_STRIP_TRAILING_WHITESPACE)
    add_executable(CallbackBenchmark src/CallbackBenchmark.cpp)
    target_link_libraries(CallbackBenchmark PRIVATE AudioPlugin)
    target_include_directories(CallbackBenchmark PRIVATE ${JUCE_SOURCE_DIR}/modules)
    target_compile_definitions(CallbackBenchmark PRIVATE
        DIDI_BENCHMARK_REVISION="${benchmark_revision}"
        DIDI_BENCHMARK_VERSION="${CMAKE_PROJECT_VERSION}")
endif()
