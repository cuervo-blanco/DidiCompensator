
cmake_minimum_required(VERSION 3.22)

project(PluginProcessorTest)

enable_testing()

add_executable(${PROJECT_NAME}
    src/PluginProcessorTest.cpp
    src/RecordedAudioHostTest.cpp
    src/TrackingResponseHostTest.cpp
    src/LookaheadHostTest.cpp
    src/OptionSessionTest.cpp
    src/ParameterIdTest.cpp
    src/SessionSerializerTest.cpp)

target_compile_definitions(${PROJECT_NAME} PRIVATE
    RECORDED_AUDIO_FIXTURE="${CMAKE_CURRENT_SOURCE_DIR}/../TestFiles/voice-for-audio-recording-test-comparison.wav"
    SESSION_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../ReliabilityTests/fixtures")

target_include_directories(${PROJECT_NAME}
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../plugin/include
        ${JUCE_SOURCE_DIR}/modules)

target_link_libraries(${PROJECT_NAME}
    PRIVATE
        AudioPlugin
        doctest::doctest_with_main)

add_test(NAME ${PROJECT_NAME} COMMAND ${PROJECT_NAME})

if (MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /W4 /WX)
else()
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wpedantic)
endif()
