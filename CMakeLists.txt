cmake_minimum_required(VERSION 3.22)

if(CMAKE_VERSION VERSION_GREATER_EQUAL "4.0")
  set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
endif()

project(DidiCompensate VERSION 0.3.10)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(LIB_DIR ${CMAKE_CURRENT_SOURCE_DIR}/libs)

include(cmake/cpm.cmake)

cpmaddpackage(
  NAME JUCE
  GIT_TAG 8.0.2
  VERSION 8.0.2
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

enable_testing()

add_subdirectory(plugin)
add_subdirectory(test)
