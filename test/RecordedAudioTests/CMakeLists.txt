add_executable(RecordedAudioTests src/RecordedAudioTest.cpp)
target_link_libraries(RecordedAudioTests PRIVATE DidiAlignment doctest::doctest_with_main)
target_compile_definitions(RecordedAudioTests PRIVATE
    RECORDED_AUDIO_FIXTURE="${CMAKE_CURRENT_SOURCE_DIR}/../TestFiles/voice-for-audio-recording-test-comparison.wav")
add_test(NAME RecordedAudioTests COMMAND RecordedAudioTests)
didicompensator_headless_test(RecordedAudioTests)
