cmake_minimum_required(VERSION 3.22)

project(AudioPlugin VERSION ${DidiCompensate_VERSION})

set(INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/include/DidiCompensate")
set(DIDICOMPENSATE_HEADER_LOGO_LIGHT "${CMAKE_CURRENT_SOURCE_DIR}/../assets/logo/DidiCompensate_Logo_002.png")
set(DIDICOMPENSATE_HEADER_LOGO_DARK "${CMAKE_CURRENT_SOURCE_DIR}/../assets/logo/DidiCompensate_Logo_002_dark_mode.png")
set(DIDICOMPENSATE_APP_ICON "${CMAKE_CURRENT_SOURCE_DIR}/../assets/logo/DidiCompensate_Logo_003_rounded.png")
set(DIDICOMPENSATE_USER_GUIDE "${CMAKE_CURRENT_SOURCE_DIR}/../docs/UserGuide.html")

juce_add_binary_data(DidiCompensateGuideData
    SOURCES
        ${DIDICOMPENSATE_HEADER_LOGO_LIGHT}
        ${DIDICOMPENSATE_HEADER_LOGO_DARK}
        ${DIDICOMPENSATE_USER_GUIDE}
)

set(DIDICOMPENSATE_PLUGIN_FORMATS Standalone VST3)
set(DIDICOMPENSATE_PLATFORM_ARGS)

if(TARGET juce_vst2_sdk)
    list(APPEND DIDICOMPENSATE_PLUGIN_FORMATS VST)
endif()

if(APPLE)
    list(APPEND DIDICOMPENSATE_PLUGIN_FORMATS AAX AU)
    list(APPEND DIDICOMPENSATE_PLATFORM_ARGS
        MICROPHONE_PERMISSION_ENABLED TRUE
        MICROPHONE_PERMISSION_TEXT "DidiCompensate needs audio input access to analyze and compensate microphone delay."
    )
elseif(WIN32)
    list(APPEND DIDICOMPENSATE_PLUGIN_FORMATS AAX)
elseif(UNIX)
    list(APPEND DIDICOMPENSATE_PLUGIN_FORMATS LV2)
endif()

juce_add_plugin(${PROJECT_NAME}
    COMPANY_NAME DidiSounds
    LV2URI "urn:didisounds:didi-compensate"
    ICON_BIG "${DIDICOMPENSATE_APP_ICON}"
    ICON_SMALL "${DIDICOMPENSATE_APP_ICON}"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    PLUGIN_MANUFACTURER_CODE DIDI
    PLUGIN_CODE DDCP
    FORMATS ${DIDICOMPENSATE_PLUGIN_FORMATS}
    PRODUCT_NAME "DidiCompensate"
    ${DIDICOMPENSATE_PLATFORM_ARGS}
)

target_sources(${PROJECT_NAME}
    PRIVATE
        ${INCLUDE_DIR}/PluginProcessor.h
        ${INCLUDE_DIR}/PluginEditor.h
        ${INCLUDE_DIR}/AppearanceMode.h
        ${INCLUDE_DIR}/JsonSerializer.h
        ${INCLUDE_DIR}/licensing/LicenseTypes.h
        ${INCLUDE_DIR}/licensing/LicenseService.h
        ${INCLUDE_DIR}/licensing/LicenseServiceFactory.h
        ${INCLUDE_DIR}/licensing/UnavailableLicenseService.h
        ${INCLUDE_DIR}/licensing/CryptlexLicenseService.h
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
        ${CMAKE_CURRENT_SOURCE_DIR}/src/JsonSerializer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/licensing/LicenseServiceFactory.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/licensing/UnavailableLicenseService.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/licensing/CryptlexLicenseService.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/StandaloneApp.cpp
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
        ${CMAKE_CURRENT_SOURCE_DIR}/src/core/Utils.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/core/RingBuffer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/core/AnalysisBuffer.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/dsp/AdaptiveFirFilter.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/dsp/PhaseAssist.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/dsp/CrossCorrelator.cpp
)

target_include_directories(${PROJECT_NAME}
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_BINARY_DIR}/generated
        ${DIDICOMPENSATE_LEXACTIVATOR_DIR}
)

target_link_libraries(${PROJECT_NAME}
    PRIVATE
        juce::juce_audio_utils
        juce::juce_gui_basics
        juce::juce_audio_devices
        juce::juce_audio_basics
        juce::juce_core
        juce::juce_dsp
        DidiCompensateGuideData
        ${DIDICOMPENSATE_CRYPTLEX_LINK_LIBS}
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

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR}/..)
