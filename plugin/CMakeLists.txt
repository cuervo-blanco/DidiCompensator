cmake_minimum_required(VERSION 3.22)

# Version is needed by JUCE.
project(AudioPlugin VERSION 0.1.0)

# Adding a directory with the library/application name as a subfolder of the
# include folder is a good practice. It helps avoid name clashes later on.
set(INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/include/DidiCompensate")

juce_add_plugin(${PROJECT_NAME}
    COMPANY_NAME DidiSounds
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    PLUGIN_MANUFACTURER_CODE DIDI
    PLUGIN_CODE DDCP
    FORMATS Standalone VST3 AAX AU
    PRODUCT_NAME "DidiCompensate"
)

target_sources(${PROJECT_NAME}
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PluginProcessor.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PluginEditor.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/DelayProcessor/DelayProcessor.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/DelayProcessor/AmplitudeAnalyzer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/DelayProcessor/CrossCorrelationAnalyzer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/DelayProcessor/CorrelationTracker.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/DeviceManager.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/RingBuffer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Settings.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Utilities/PeakFinder.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Utilities/Interpolation.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Utilities/FrameConfig.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/AdaptiveFilter/LMSFilter.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/AdaptiveFilter/AllPassFilter.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/AdaptiveFilter/PhaseAnalyzer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Components/LevelMeter.cpp
        ${INCLUDE_DIR}/PluginProcessor.h
        ${INCLUDE_DIR}/PluginEditor.h
        ${INCLUDE_DIR}/DelayProcessor/DelayProcessor.h
        ${INCLUDE_DIR}/DelayProcessor/AmplitudeAnalyzer.h
        ${INCLUDE_DIR}/DelayProcessor/CrossCorrelationAnalyzer.h
        ${INCLUDE_DIR}/DelayProcessor/CorrelationTracker.h
        ${INCLUDE_DIR}/DeviceManager.h
        ${INCLUDE_DIR}/RingBuffer.h
        ${INCLUDE_DIR}/Settings.h
        ${INCLUDE_DIR}/Utilities/PeakFinder.h
        ${INCLUDE_DIR}/Utilities/Interpolation.h
        ${INCLUDE_DIR}/Utilities/FrameConfig.h
        ${INCLUDE_DIR}/AdaptiveFilter/LMSFilter.h
        ${INCLUDE_DIR}/AdaptiveFilter/AllPassFilter.h
        ${INCLUDE_DIR}/AdaptiveFilter/PhaseAnalyzer.h
        ${INCLUDE_DIR}/Components/LevelMeter.h
)

target_include_directories(${PROJECT_NAME}
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(${PROJECT_NAME}
    PRIVATE
        juce::juce_audio_utils
        juce::juce_gui_basics
        juce::juce_audio_devices
        juce::juce_audio_basics
        juce::juce_core
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# These definitions are recommended by JUCE.
target_compile_definitions(${PROJECT_NAME}
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

if (MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /W4 /WX)
else()
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wpedantic)
endif()

# In Visual Studio this command provides a nice grouping of source files in "filters".
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR}/..)
