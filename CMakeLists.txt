cmake_minimum_required(VERSION 3.22)

if(CMAKE_VERSION VERSION_GREATER_EQUAL "4.0")
  set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
endif()

project(DidiCompensate VERSION 0.5.13)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(LIB_DIR ${CMAKE_CURRENT_SOURCE_DIR}/libs)
set(DIDICOMPENSATE_CXX23_COMPAT_HEADER "${CMAKE_CURRENT_SOURCE_DIR}/cmake/juce_cxx23_compat.h")
set(DIDICOMPENSATE_VST2_SDK_PATH
    ""
    CACHE PATH
          "Absolute path to the legacy VST2 SDK. When set, the project builds VST alongside VST3 where supported.")

add_compile_options(
  "$<$<COMPILE_LANGUAGE:CXX>:-include${DIDICOMPENSATE_CXX23_COMPAT_HEADER}>"
  "$<$<COMPILE_LANGUAGE:OBJCXX>:-include${DIDICOMPENSATE_CXX23_COMPAT_HEADER}>"
)

include(cmake/cpm.cmake)

cpmaddpackage(
  NAME JUCE
  GIT_TAG 8.0.13
  VERSION 8.0.13
  GITHUB_REPOSITORY juce-framework/JUCE
  SOURCE_DIR ${LIB_DIR}/juce
)

cpmaddpackage(
  NAME DOCTEST
  GIT_TAG v2.4.11
  VERSION 2.4.11
  GITHUB_REPOSITORY doctest/doctest
  SOURCE_DIR ${LIB_DIR}/doctest
)

if(DIDICOMPENSATE_VST2_SDK_PATH)
  juce_set_vst2_sdk_path(${DIDICOMPENSATE_VST2_SDK_PATH})
endif()

enable_testing()

add_subdirectory(plugin)
add_subdirectory(test)

find_package(Doxygen QUIET)

if(DOXYGEN_FOUND)
  set(DIDICOMPENSATE_DOXYGEN_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/docs")
  configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/docs/Doxyfile.in"
    "${CMAKE_CURRENT_BINARY_DIR}/docs/Doxyfile"
    @ONLY
  )

  add_custom_target(
    docs
    COMMAND "${DOXYGEN_EXECUTABLE}" "${CMAKE_CURRENT_BINARY_DIR}/docs/Doxyfile"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    COMMENT "Generate Doxygen documentation"
    VERBATIM
  )
endif()
