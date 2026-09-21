add_executable(EngineTests src/EngineTest.cpp)
target_link_libraries(EngineTests PRIVATE DidiAlignment doctest::doctest_with_main)
add_test(NAME EngineTests COMMAND EngineTests)
