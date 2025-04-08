#include <doctest/doctest.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "DidiCompensate/Visualizer.h"

class MockAudioDeviceHandler : public audio_plugin::AudioDeviceHandler {
public:
    MockAudioDeviceHandler()
        : audio_plugin::AudioDeviceHandler(nullptr) {}

    juce::StringArray getDeviceList() override {
        return { "Device A", "Device B" };
    }

    juce::Array<int> getAvailableSampleRates() override {
        return { 44100, 48000 };
    }

    juce::Array<int> getAvailableBufferSizes() override {
        return { 256, 512, 1024 };
    }

    int getInputDeviceIndex() override {
        return 0;
    }
    int getOutputDeviceIndex() override {
        return 1;
    }

    int getMaxInputChannelCount() override {
        return 2;
    }
    int getMaxOutputChannelCount() override {
        return 2;
    }
};

TEST_CASE("DSPConfig - Initialization populates combo boxes") {
    juce::MessageManager::getInstance();
    juce::MessageManagerLock mmLock;

    auto* config = new DSPConfig();
    config->setSize(800, 600);

    juce::DocumentWindow window("TestWindow", juce::Colours::lightgrey, juce::DocumentWindow::closeButton);
    window.setContentOwned(config, true);
    window.setVisible(true);
    window.centreWithSize(config->getWidth(), config->getHeight());

    MockAudioDeviceHandler handler;
    audio_plugin::RingBuffer ringBuffer;
    audio_settings::Settings settings(&ringBuffer, &handler);

    config->initialize(&settings);

    CHECK(config->isVisible());
    CHECK(config->getNumChildComponents() > 0);
}
