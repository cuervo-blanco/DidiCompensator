enable_testing()
add_subdirectory(EngineTests)
add_subdirectory(RecordedAudioTests)
add_subdirectory(PluginProcessorTests)
add_subdirectory(RingBufferTests)
add_subdirectory(CrossCorrelatorTests)
add_subdirectory(ModuleBehaviorTests)
add_subdirectory(ReliabilityTests)
add_subdirectory(PerformanceTests)
add_subdirectory(StandaloneTests)
find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
add_test(NAME DocumentationTests
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/DocumentationTests/test_documentation.py)
add_test(NAME ReleaseReadinessTests
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/ReleaseReadinessTests/test_release.py)
if(APPLE)
    add_test(NAME ReleasePackagingTests
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/ReleasePackagingTests/check.sh
            ${CMAKE_SOURCE_DIR} ${CMAKE_PROJECT_VERSION})
endif()
