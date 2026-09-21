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

# A runtime that starts but cannot detect a known bug is not a valid test setup.
set(control "${CMAKE_BINARY_DIR}/sanitizer-negative-control")
try_compile(control_compiles "${CMAKE_BINARY_DIR}/sanitizer-control-check"
  "${CMAKE_CURRENT_LIST_DIR}/sanitizer_negative_control.cpp"
  COMPILE_DEFINITIONS "-fsanitize=${DIDICOMPENSATOR_SANITIZER}"
    "-DDIDI_TEST_${DIDICOMPENSATOR_SANITIZER}=1"
  LINK_OPTIONS "-fsanitize=${DIDICOMPENSATOR_SANITIZER}"
  COPY_FILE "${control}"
  OUTPUT_VARIABLE control_compile_log)
if(NOT control_compiles)
  message(FATAL_ERROR "Sanitizer negative control did not compile:\n${control_compile_log}")
endif()
execute_process(COMMAND "${CMAKE_COMMAND}" -E env
    "ASAN_OPTIONS=halt_on_error=1" "TSAN_OPTIONS=halt_on_error=1"
    "UBSAN_OPTIONS=halt_on_error=1" "${control}"
  TIMEOUT 15 RESULT_VARIABLE control_result OUTPUT_VARIABLE control_output ERROR_VARIABLE control_error)
file(APPEND "${CMAKE_BINARY_DIR}/sanitizer-preflight.log"
  "Negative control (expected failure): ${control_result}\n${control_output}\n${control_error}\n")
if(DIDICOMPENSATOR_SANITIZER STREQUAL "address")
  set(expected_report "AddressSanitizer: heap-buffer-overflow")
elseif(DIDICOMPENSATOR_SANITIZER STREQUAL "thread")
  set(expected_report "ThreadSanitizer: data race")
else()
  set(expected_report "runtime error: signed integer overflow")
endif()
if(NOT "${control_result}" MATCHES "^[1-9][0-9]*$" OR NOT control_error MATCHES "${expected_report}")
  message(FATAL_ERROR "Sanitizer did not detect the negative control. See sanitizer-preflight.log")
endif()
message(STATUS "${DIDICOMPENSATOR_SANITIZER} negative control detected the expected bug")
