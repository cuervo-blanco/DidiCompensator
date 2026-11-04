cmake_minimum_required(VERSION 3.22)

if(CMAKE_VERSION VERSION_GREATER_EQUAL "4.0")
  set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
endif()

project(DidiCompensator VERSION 0.7.0)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(LIB_DIR ${CMAKE_CURRENT_SOURCE_DIR}/libs)
set(DIDICOMPENSATOR_CXX23_COMPAT_HEADER "${CMAKE_CURRENT_SOURCE_DIR}/cmake/juce_cxx23_compat.h")
set(DIDICOMPENSATOR_VST2_SDK_PATH
    ""
    CACHE PATH
          "Absolute path to the legacy VST2 SDK. When set, the project builds VST alongside VST3 where supported.")

add_compile_options(
  "$<$<COMPILE_LANGUAGE:CXX>:-include${DIDICOMPENSATOR_CXX23_COMPAT_HEADER}>"
  "$<$<COMPILE_LANGUAGE:OBJCXX>:-include${DIDICOMPENSATOR_CXX23_COMPAT_HEADER}>"
)

include(cmake/cpm.cmake)

# Each pin feeds both the fetch and the version check of an existing libs/ checkout.
set(DIDICOMPENSATOR_JUCE_VERSION 8.0.13)
set(DIDICOMPENSATOR_DOCTEST_VERSION 2.4.11)

didicompensator_guard_dependency_dir(
  JUCE ${LIB_DIR}/juce ${DIDICOMPENSATOR_JUCE_VERSION} CMakeLists.txt
  "project\\(JUCE VERSION ([0-9]+\\.[0-9]+\\.[0-9]+)"
)
cpmaddpackage(
  NAME JUCE
  GIT_TAG ${DIDICOMPENSATOR_JUCE_VERSION}
  VERSION ${DIDICOMPENSATOR_JUCE_VERSION}
  GITHUB_REPOSITORY juce-framework/JUCE
  SOURCE_DIR ${LIB_DIR}/juce
)

didicompensator_guard_dependency_dir(
  DOCTEST ${LIB_DIR}/doctest ${DIDICOMPENSATOR_DOCTEST_VERSION} scripts/version.txt
  "^([0-9]+\\.[0-9]+\\.[0-9]+)"
)
cpmaddpackage(
  NAME DOCTEST
  GIT_TAG v${DIDICOMPENSATOR_DOCTEST_VERSION}
  VERSION ${DIDICOMPENSATOR_DOCTEST_VERSION}
  GITHUB_REPOSITORY doctest/doctest
  SOURCE_DIR ${LIB_DIR}/doctest
)

if(DIDICOMPENSATOR_VST2_SDK_PATH)
  juce_set_vst2_sdk_path(${DIDICOMPENSATOR_VST2_SDK_PATH})
endif()

set(DIDICOMPENSATOR_SANITIZER "" CACHE STRING "Development instrumentation: address, thread or undefined")
set_property(CACHE DIDICOMPENSATOR_SANITIZER PROPERTY STRINGS "" address thread undefined)
if(DIDICOMPENSATOR_SANITIZER)
  if(MSVC OR NOT DIDICOMPENSATOR_SANITIZER MATCHES "^(address|thread|undefined)$")
    message(FATAL_ERROR "Select address, thread or undefined with a Clang/GCC toolchain")
  endif()
  include(cmake/SanitizerPreflight.cmake)
  add_compile_options(-fsanitize=${DIDICOMPENSATOR_SANITIZER} -fno-omit-frame-pointer)
  add_link_options(-fsanitize=${DIDICOMPENSATOR_SANITIZER})
  if(DIDICOMPENSATOR_SANITIZER STREQUAL "undefined")
    add_compile_options(-fno-sanitize-recover=all)
  endif()
endif()

enable_testing()

add_subdirectory(plugin)
add_subdirectory(test)

find_package(Doxygen QUIET)

if(DOXYGEN_FOUND)
  find_program(DIDICOMPENSATOR_DOT_EXECUTABLE dot)
  if(DIDICOMPENSATOR_DOT_EXECUTABLE)
    get_filename_component(DIDICOMPENSATOR_DOT_DIR "${DIDICOMPENSATOR_DOT_EXECUTABLE}" DIRECTORY)
  endif()
  find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
  set(DIDICOMPENSATOR_DOXYGEN_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/docs")
  configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/docs/Doxyfile.in"
    "${CMAKE_CURRENT_BINARY_DIR}/docs/Doxyfile"
    @ONLY
  )

  if(DIDICOMPENSATOR_DOT_EXECUTABLE)
    add_custom_target(
      docs
      COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/check_developer_docs.py"
              --source "${CMAKE_CURRENT_SOURCE_DIR}/docs"
      COMMAND "${DOXYGEN_EXECUTABLE}" "${CMAKE_CURRENT_BINARY_DIR}/docs/Doxyfile"
      COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/prepare_developer_site.py"
              --source "${CMAKE_CURRENT_SOURCE_DIR}/docs" --html "${DIDICOMPENSATOR_DOXYGEN_OUTPUT_DIR}/html"
      COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/check_developer_docs.py"
              --source "${CMAKE_CURRENT_SOURCE_DIR}/docs" --html "${DIDICOMPENSATOR_DOXYGEN_OUTPUT_DIR}/html"
      WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
      COMMENT "Generate and check illustrated developer documentation"
      VERBATIM
    )
  else()
    add_custom_target(docs
      COMMAND "${CMAKE_COMMAND}" -E echo "Developer diagrams require Graphviz (dot). Install it and rerun CMake."
      COMMAND "${CMAKE_COMMAND}" -E false
      VERBATIM
    )
  endif()
endif()
