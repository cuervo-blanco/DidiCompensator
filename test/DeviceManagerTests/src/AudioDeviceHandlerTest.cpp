#include <doctest/doctest.h>

#include "DidiCompensate/DeviceManager.h"

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>

struct TestAudioDeviceManager : public juce::AudioDeviceManager {
    TestAudioDeviceManager() {
        initialise(2, 2, nullptr, true);
    }
};

TEST_CASE("AudioDeviceHandler retrieves device list") {
  std::shared_ptr<TestAudioDeviceManager> deviceManager = std::make_shared<TestAudioDeviceManager>();
    audio_plugin::AudioDeviceHandler handler(deviceManager);

    auto devices = handler.getDeviceList();
    
    CHECK(devices.size() > 0);
}

TEST_CASE("AudioDeviceHandler retrieves sample rates") {
    std::shared_ptr<TestAudioDeviceManager> deviceManager = std::make_shared<TestAudioDeviceManager>();
    audio_plugin::AudioDeviceHandler handler(deviceManager);

    auto sampleRates = handler.getAvailableSampleRatesList();

    CHECK(sampleRates.size() > 0);
}

TEST_CASE("AudioDeviceHandler retrieves buffer sizes") {
    std::shared_ptr<TestAudioDeviceManager> deviceManager = std::make_shared<TestAudioDeviceManager>();
    audio_plugin::AudioDeviceHandler handler(deviceManager);

    auto bufferSizes = handler.getAvailableBufferSizesList();

    CHECK(bufferSizes.size() > 0);
}

TEST_CASE("AudioDeviceHandler retrieves input and output device names") {
    std::shared_ptr<TestAudioDeviceManager> deviceManager = std::make_shared<TestAudioDeviceManager>();
    audio_plugin::AudioDeviceHandler handler(deviceManager);

    CHECK_FALSE(handler.getInputDeviceName().isEmpty());
    CHECK_FALSE(handler.getOutputDeviceName().isEmpty());
}

TEST_CASE("AudioDeviceHandler changes device setup") {
    std::shared_ptr<TestAudioDeviceManager> deviceManager = std::make_shared<TestAudioDeviceManager>();
    audio_plugin::AudioDeviceHandler handler(deviceManager);

    audio_plugin::IOSetup setup(1, 2);

    handler.initialize(setup);

    CHECK(handler.getInputChannelCount() == 1);
    CHECK(handler.getOutputChannelCount() == 2);
}

TEST_CASE("AudioDeviceHandler changes input and output channels") {
    std::shared_ptr<TestAudioDeviceManager> deviceManager = std::make_shared<TestAudioDeviceManager>();
    audio_plugin::AudioDeviceHandler handler(deviceManager);

    handler.setNumInputs(2);
    CHECK(handler.getInputChannelCount() == 2);

    handler.setNumOutputs(1);
    CHECK(handler.getOutputChannelCount() == 1);
}

