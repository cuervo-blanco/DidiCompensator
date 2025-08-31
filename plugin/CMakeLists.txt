cmake_minimum_required(VERSION 3.22)

project(AudioPlugin VERSION 0.2.1)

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
        ${INCLUDE_DIR}/PluginProcessor.h
        ${INCLUDE_DIR}/PluginEditor.h
        ${INCLUDE_DIR}/core/Utils.h
        ${INCLUDE_DIR}/core/DelayHistory.h
        ${INCLUDE_DIR}/core/ChannelFormat.h
        ${INCLUDE_DIR}/core/RingBuffer.h
        ${INCLUDE_DIR}/core/AnalysisBuffer.h
        ${INCLUDE_DIR}/core/Interpolation.h
        ${INCLUDE_DIR}/dsp/CrossCorrelator.h
        ${INCLUDE_DIR}/dsp/PeakFinder.h
        ${INCLUDE_DIR}/dsp/Results.h
        ${INCLUDE_DIR}/dsp/Config.h
        ${INCLUDE_DIR}/dsp/Clock.h
        ${INCLUDE_DIR}/dsp/AmplitudeStats.h
        ${INCLUDE_DIR}/dsp/LMSFilter.h
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PluginProcessor.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PluginEditor.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/core/Utils.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/core/RingBuffer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/core/AnalysisBuffer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/core/Interpolation.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/dsp/CrossCorrelator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/dsp/PeakFinder.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/dsp/LMSFilter.cpp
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

target_compile_definitions(${PROJECT_NAME}
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR}/..)


