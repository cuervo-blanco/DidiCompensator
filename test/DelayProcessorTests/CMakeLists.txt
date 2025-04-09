cmake_minimum_required(VERSION 3.22)

project(DelayProcessorTests)

enable_testing()

add_executable(${PROJECT_NAME}
    src/DelayProcessorTest.cpp
    src/AmplitudeAnalyzerTest.cpp
    src/CorrelationTrackerTest.cpp
    src/CrossCorrelationAnalyzerTest.cpp
)

target_include_directories(${PROJECT_NAME}
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../../plugin/include
        ${JUCE_SOURCE_DIR}/modules)

target_link_libraries(${PROJECT_NAME}
    PRIVATE
        AudioPlugin
        doctest::doctest_with_main)

if (MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /W4 /WX)
else()
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wpedantic)
endif()
