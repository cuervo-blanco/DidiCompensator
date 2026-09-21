enable_testing()
add_subdirectory(EngineTests)
add_subdirectory(PluginProcessorTests)
add_subdirectory(RingBufferTests)
add_subdirectory(CrossCorrelatorTests)
add_subdirectory(ModuleBehaviorTests)
add_subdirectory(ReliabilityTests)
add_subdirectory(PerformanceTests)
add_subdirectory(StandaloneTests)
if(APPLE)
    add_test(NAME ReleasePackagingTests
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/ReleasePackagingTests/check.sh
            ${CMAKE_SOURCE_DIR} ${CMAKE_PROJECT_VERSION})
endif()
