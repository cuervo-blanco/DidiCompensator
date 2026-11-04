add_executable(EngineTests src/EngineTest.cpp src/LookaheadTest.cpp src/TrackingResponseTest.cpp src/OptionMappingTest.cpp)
target_link_libraries(EngineTests PRIVATE DidiAlignment doctest::doctest_with_main)
add_test(NAME EngineTests COMMAND EngineTests)
didicompensator_headless_test(EngineTests)
