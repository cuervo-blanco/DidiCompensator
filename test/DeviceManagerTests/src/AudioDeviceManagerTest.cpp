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

TEST_CASE("AudioDeviceGUI initializes correctly") {
  audio_plugin::AudioDeviceGUI gui;
    
    CHECK(gui.getInputDeviceSelector().getNumItems() == 1);
    CHECK(gui.getOutputDeviceSelector().getNumItems() == 1);
    CHECK(gui.getSampleRateSelector().getNumItems() == 1);
    CHECK(gui.getBufferSizeSelector().getNumItems() == 1);
}

TEST_CASE("AudioDeviceGUI updates device lists") {
    TestAudioDeviceManager deviceManager;
    audio_plugin::AudioDeviceGUI gui;

    juce::StringArray inputs{ "Microphone", "USB Audio" };
    juce::StringArray outputs{ "Speakers", "Headphones" };
    
    gui.setInputDevices(&deviceManager, inputs);
    gui.setOutputDevices(&deviceManager, outputs);

    CHECK(gui.getInputDeviceSelector().getNumItems() == 2);
    CHECK(gui.getOutputDeviceSelector().getNumItems() == 2);
}

TEST_CASE("AudioDeviceGUI updates device configuration") {
    TestAudioDeviceManager deviceManager;
    audio_plugin::AudioDeviceGUI gui;

    juce::StringArray inputs{ "Microphone", "USB Audio" };
    juce::StringArray outputs{ "Speakers", "Headphones" };
    juce::StringArray sampleRates{ "44100", "48000" };
    juce::StringArray bufferSizes{ "128", "256" };

    gui.setDeviceConfiguration(&deviceManager, inputs, outputs, sampleRates, bufferSizes);

    CHECK(gui.getInputDeviceSelector().getNumItems() == 2);
    CHECK(gui.getOutputDeviceSelector().getNumItems() == 2);
    CHECK(gui.getSampleRateSelector().getNumItems() == 2);
    CHECK(gui.getBufferSizeSelector().getNumItems() == 2);
}

