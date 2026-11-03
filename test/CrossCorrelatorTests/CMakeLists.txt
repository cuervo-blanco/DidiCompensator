cmake_minimum_required(VERSION 3.22)

project(CrossCorrelatorTests)

enable_testing()

add_executable(${PROJECT_NAME}
    src/CrossCorrelatorTest.cpp
    src/CrossCorrelatorCharacterizationTest.cpp
)

target_include_directories(${PROJECT_NAME}
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../plugin/include
        ${JUCE_SOURCE_DIR}/modules)

target_link_libraries(${PROJECT_NAME}
    PRIVATE
        DidiAlignment
        doctest::doctest_with_main)

add_test(NAME ${PROJECT_NAME} COMMAND ${PROJECT_NAME})
didicompensator_headless_test(${PROJECT_NAME})

if (MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /W4 /WX)
else()
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wpedantic)
endif()
