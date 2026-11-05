enable_testing()

# Marks a suite that needs only the headless libraries (DidiAlignment, DidiPersistence), not the plugin wrapper.
function(didicompensator_headless_test name)
    set_tests_properties(${name} PROPERTIES LABELS headless)
    set_property(GLOBAL APPEND PROPERTY DIDICOMPENSATOR_HEADLESS_TESTS ${name})
endfunction()

add_subdirectory(EngineTests)
add_subdirectory(PersistenceTests)
add_subdirectory(RecordedAudioTests)
add_subdirectory(PluginProcessorTests)
add_subdirectory(RingBufferTests)
add_subdirectory(CrossCorrelatorTests)
add_subdirectory(ModuleBehaviorTests)
add_subdirectory(ReliabilityTests)
add_subdirectory(PerformanceTests)
add_subdirectory(StandaloneTests)

# Pull-request validation builds and runs exactly the registered suites.
get_property(didicompensator_headless_tests GLOBAL PROPERTY DIDICOMPENSATOR_HEADLESS_TESTS)
add_custom_target(HeadlessTests)
add_dependencies(HeadlessTests ${didicompensator_headless_tests})

find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
# Needs no build artifacts, only this build directory's CTest registration, so PR CI runs it under the headless label.
add_test(NAME DocumentationTests
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/DocumentationTests/test_documentation.py
        --ctest ${CMAKE_CTEST_COMMAND} --build-dir ${CMAKE_BINARY_DIR} --config=$<CONFIG>)
set_tests_properties(DocumentationTests PROPERTIES LABELS headless)
add_test(NAME ReleaseReadinessTests
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/ReleaseReadinessTests/test_release.py)
if(APPLE)
    add_test(NAME ReleasePackagingTests
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/ReleasePackagingTests/check.sh
            ${CMAKE_SOURCE_DIR} ${CMAKE_PROJECT_VERSION})
endif()
