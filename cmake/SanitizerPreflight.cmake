# Fail before compiling the plugin if even a small threaded program cannot run.
# A broken runtime is not a passing test, and is not repaired by suppressing reports.
if(CMAKE_CROSSCOMPILING)
  message(FATAL_ERROR "Sanitizer validation requires a native build that can run its tests")
endif()
set(probe "${CMAKE_BINARY_DIR}/sanitizer-preflight")
try_compile(sanitizer_compiles "${CMAKE_BINARY_DIR}/sanitizer-check"
  "${CMAKE_CURRENT_LIST_DIR}/sanitizer_probe.cpp"
  COMPILE_DEFINITIONS "-fsanitize=${DIDICOMPENSATOR_SANITIZER}"
  LINK_OPTIONS "-fsanitize=${DIDICOMPENSATOR_SANITIZER}"
  COPY_FILE "${probe}"
  OUTPUT_VARIABLE sanitizer_compile_log)
if(NOT sanitizer_compiles)
  message(FATAL_ERROR "Sanitizer probe did not compile:\n${sanitizer_compile_log}")
endif()
execute_process(COMMAND "${probe}" TIMEOUT 15
  RESULT_VARIABLE sanitizer_result OUTPUT_VARIABLE sanitizer_output ERROR_VARIABLE sanitizer_error)
file(WRITE "${CMAKE_BINARY_DIR}/sanitizer-preflight.log"
  "Compiler: ${CMAKE_CXX_COMPILER}\nSystem: ${CMAKE_SYSTEM}\n"
  "Result: ${sanitizer_result}\n${sanitizer_output}\n${sanitizer_error}\n")
if(NOT "${sanitizer_result}" STREQUAL "0")
  message(FATAL_ERROR
    "${DIDICOMPENSATOR_SANITIZER} runtime cannot start on this toolchain/OS (${sanitizer_result}). "
    "No plugin code ran. See sanitizer-preflight.log. Use a compatible toolchain/OS or the "
    "manual Sanitizers workflow; do not treat an uninstrumented run as sanitizer validation.")
endif()
message(STATUS "${DIDICOMPENSATOR_SANITIZER} runtime preflight passed")
