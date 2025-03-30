cmake_minimum_required(VERSION 3.22)

project(GUITests)

enable_testing()

add_executable(${PROJECT_NAME}
  src/main.cpp
  src/PluginEditorTest.cpp
  src/ConfigSummaryTest.cpp
  src/DSPConfigTest.cpp
  src/InputMeterTest.cpp
  src/SourceConfigTest.cpp
  src/VisualizerTest.cpp)

target_include_directories(${PROJECT_NAME}
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../../plugin/include
        ${JUCE_SOURCE_DIR}/modules)

target_link_libraries(${PROJECT_NAME}
    PRIVATE
        AudioPlugin
        juce::juce_audio_processors
        juce::juce_gui_basics
        doctest::doctest)


if (MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /W4 /WX)
else()
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wpedantic)
endif()

