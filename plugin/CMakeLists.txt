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
        ${INCLUDE_DIR}/UI/Visu.h
        ${INCLUDE_DIR}/Core/RingBuffer.h
        ${INCLUDE_DIR}/Core/DelayBuffer.h
        ${INCLUDE_DIR}/Core/Interpolation.h
        ${INCLUDE_DIR}/DSP/XCorr.h
        ${INCLUDE_DIR}/DSP/PeakFinder.h
        ${INCLUDE_DIR}/DSP/LMSFilter.h
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PluginProcessor.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PluginEditor.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Core/RingBuffer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Core/DelayBuffer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Core/Interpolation.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/UI/Visu.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/DSP/XCorr.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/DSP/PeakFinder.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/DSP/LMSFilter.cpp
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


