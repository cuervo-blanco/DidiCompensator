cmake_minimum_required(VERSION 3.22)

project(AudioPlugin VERSION ${DidiCompensator_VERSION})

set(INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/include/DidiCompensator")
set(DIDICOMPENSATOR_HEADER_LOGO_LIGHT "${CMAKE_CURRENT_SOURCE_DIR}/../assets/logo/DidiCompensator_Logo_002.png")
set(DIDICOMPENSATOR_HEADER_LOGO_DARK "${CMAKE_CURRENT_SOURCE_DIR}/../assets/logo/DidiCompensator_Logo_002_dark_mode.png")
set(DIDICOMPENSATOR_APP_ICON "${CMAKE_CURRENT_SOURCE_DIR}/../assets/logo/DidiCompensator_Logo_003_rounded.png")
set(DIDICOMPENSATOR_USER_GUIDE "${CMAKE_CURRENT_SOURCE_DIR}/../docs/UserGuide.html")

# Headless processing library: no editor, AudioProcessor, presets, or binary assets.
add_library(DidiAlignment STATIC
    src/core/Utils.cpp
    src/core/RingBuffer.cpp
    src/core/AnalysisBuffer.cpp
    src/dsp/AdaptiveFirFilter.cpp
    src/dsp/PhaseAssist.cpp
    src/dsp/CrossCorrelator.cpp
    src/dsp/correlator/AnalysisHistory.cpp
    src/dsp/correlator/GccPhatCorrelation.cpp
    src/dsp/correlator/LagTracker.cpp
    src/dsp/correlator/WaveformMatching.cpp
    src/processing/AlignmentEngine.cpp
    src/processing/TelemetryCollector.cpp)
set_target_properties(DidiAlignment PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(DidiAlignment PUBLIC include ${JUCE_SOURCE_DIR}/modules)
target_compile_definitions(DidiAlignment PUBLIC JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
    $<$<CONFIG:Debug>:DEBUG=1> $<$<CONFIG:Debug>:_DEBUG=1>)
target_link_libraries(DidiAlignment PRIVATE juce::juce_audio_basics juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# Product display name: the plugin's JucePlugin_Name and the "pluginName" persisted in saved sessions.
set(DIDICOMPENSATOR_PRODUCT_NAME "DidiCompensator")

# Session persistence: JSON format, legacy XML decoding and migrations. It needs only juce_core, which DidiAlignment
# already compiles, so it builds and tests without AudioProcessor, the editor or the plugin wrapper.
add_library(DidiPersistence STATIC src/JsonSerializer.cpp)
set_target_properties(DidiPersistence PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_definitions(DidiPersistence PRIVATE DIDICOMPENSATOR_PRODUCT_NAME="${DIDICOMPENSATOR_PRODUCT_NAME}")
target_link_libraries(DidiPersistence PUBLIC DidiAlignment)

juce_add_binary_data(DidiCompensatorGuideData
    SOURCES
        ${DIDICOMPENSATOR_HEADER_LOGO_LIGHT}
        ${DIDICOMPENSATOR_HEADER_LOGO_DARK}
        ${DIDICOMPENSATOR_USER_GUIDE}
)

set(DIDICOMPENSATOR_PLUGIN_FORMATS Standalone VST3)
set(DIDICOMPENSATOR_PLATFORM_ARGS)

if(TARGET juce_vst2_sdk)
    list(APPEND DIDICOMPENSATOR_PLUGIN_FORMATS VST)
endif()

if(APPLE)
    list(APPEND DIDICOMPENSATOR_PLUGIN_FORMATS AAX AU)
    list(APPEND DIDICOMPENSATOR_PLATFORM_ARGS
        MICROPHONE_PERMISSION_ENABLED TRUE
        MICROPHONE_PERMISSION_TEXT "DidiCompensator needs audio input access to analyze and compensate microphone delay."
    )
elseif(WIN32)
    list(APPEND DIDICOMPENSATOR_PLUGIN_FORMATS AAX)
elseif(UNIX)
    list(APPEND DIDICOMPENSATOR_PLUGIN_FORMATS LV2)
endif()

juce_add_plugin(${PROJECT_NAME}
    COMPANY_NAME DidiSounds
    # Host identity is independent of the renamed display name.
    LV2URI "urn:didisounds:didi-compensate"
    ICON_BIG "${DIDICOMPENSATOR_APP_ICON}"
    ICON_SMALL "${DIDICOMPENSATOR_APP_ICON}"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    PLUGIN_MANUFACTURER_CODE DIDI
    PLUGIN_CODE DDCP
    FORMATS ${DIDICOMPENSATOR_PLUGIN_FORMATS}
    PRODUCT_NAME "${DIDICOMPENSATOR_PRODUCT_NAME}"
    ${DIDICOMPENSATOR_PLATFORM_ARGS}
)

target_sources(${PROJECT_NAME}
    PRIVATE
        ${INCLUDE_DIR}/PluginProcessor.h
        ${INCLUDE_DIR}/PluginEditor.h
        ${INCLUDE_DIR}/AppearanceMode.h
        ${INCLUDE_DIR}/JsonSerializer.h
        ${INCLUDE_DIR}/ProductIdentity.h
        ${INCLUDE_DIR}/editor/components/AnalysisPanel.h
        ${INCLUDE_DIR}/editor/components/ChannelRow.h
        ${INCLUDE_DIR}/editor/components/ChannelTable.h
        ${INCLUDE_DIR}/editor/EditorDrawing.h
        ${INCLUDE_DIR}/editor/components/Header.h
        ${INCLUDE_DIR}/editor/components/OverviewPanel.h
        ${INCLUDE_DIR}/editor/EditorTelemetryPresenter.h
        ${INCLUDE_DIR}/editor/HoverHelp.h
        ${INCLUDE_DIR}/editor/ParameterBindings.h
        ${INCLUDE_DIR}/editor/PresetManager.h
        ${INCLUDE_DIR}/editor/EditorTheme.h
        ${INCLUDE_DIR}/core/Utils.h
        ${INCLUDE_DIR}/core/DelayHistory.h
        ${INCLUDE_DIR}/core/RingBuffer.h
        ${INCLUDE_DIR}/core/AnalysisBuffer.h
        ${INCLUDE_DIR}/dsp/AdaptiveFirFilter.h
        ${INCLUDE_DIR}/dsp/PhaseAssist.h
        ${INCLUDE_DIR}/dsp/CrossCorrelator.h
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PluginProcessor.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/PluginEditor.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/editor/components/AnalysisPanel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/editor/components/ChannelRow.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/editor/components/ChannelTable.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/editor/EditorDrawing.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/editor/components/Header.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/editor/components/OverviewPanel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/editor/EditorTelemetryPresenter.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/editor/HoverHelp.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/editor/ParameterBindings.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/editor/PresetManager.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/editor/EditorTheme.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/editor/EditorSupport.h
        ${CMAKE_CURRENT_SOURCE_DIR}/src/editor/EditorSupport.cpp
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
        DidiCompensatorGuideData
        DidiAlignment
        DidiPersistence
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

target_compile_definitions(${PROJECT_NAME}
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1
        JUCE_VST3_CAN_REPLACE_VST2=0
)

# Desktop shell code is not part of the plugin wrappers or audio engine.
add_library(DidiStandaloneSupport OBJECT
    src/standalone/Localization.cpp
    src/standalone/Preferences.cpp
    src/standalone/MenuModel.cpp
    src/standalone/Theme.cpp
    src/standalone/EditorHost.cpp
    src/standalone/AudioSettings.cpp)
target_include_directories(DidiStandaloneSupport PUBLIC include ${JUCE_SOURCE_DIR}/modules)
target_link_libraries(DidiStandaloneSupport PUBLIC AudioPlugin)

target_sources(AudioPlugin_Standalone PRIVATE src/StandaloneApp.cpp src/standalone/Window.cpp)
target_link_libraries(AudioPlugin_Standalone PRIVATE DidiStandaloneSupport)

# Group this directory's source files for IDEs as source_group(TREE) without FILES would, but only those under the
# project root: with CPM_JUCE_SOURCE, JUCE's sources may come from a checkout elsewhere, and source_group(TREE)
# rejects files outside its root.
get_filename_component(DIDICOMPENSATOR_SOURCE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
get_property(DIDICOMPENSATOR_DIRECTORY_TARGETS DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
set(DIDICOMPENSATOR_TREE_SOURCES)
foreach(target IN LISTS DIDICOMPENSATOR_DIRECTORY_TARGETS)
    get_target_property(sources_of_target ${target} SOURCES)
    if(NOT sources_of_target)
        continue()
    endif()
    foreach(source IN LISTS sources_of_target)
        if(source MATCHES "\\$<")
            continue()
        endif()
        get_filename_component(source_path "${source}" ABSOLUTE)
        get_source_file_property(source_generated "${source_path}" GENERATED)
        string(FIND "${source_path}" "${DIDICOMPENSATOR_SOURCE_ROOT}/" root_position)
        if(root_position EQUAL 0 AND NOT source_generated)
            list(APPEND DIDICOMPENSATOR_TREE_SOURCES "${source_path}")
        endif()
    endforeach()
endforeach()
list(REMOVE_DUPLICATES DIDICOMPENSATOR_TREE_SOURCES)
source_group(TREE ${DIDICOMPENSATOR_SOURCE_ROOT} FILES ${DIDICOMPENSATOR_TREE_SOURCES})
