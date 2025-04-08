#include <doctest/doctest.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "DidiCompensate/Visualizer.h"
#include "DidiCompensate/Settings.h"
#include "DidiCompensate/RingBuffer.h"

class MockAudioDeviceHandler : public audio_plugin::AudioDeviceHandler {
public:
    MockAudioDeviceHandler(std::shared_ptr<juce::AudioDeviceManager> m)
        : audio_plugin::AudioDeviceHandler(std::move(m)) {}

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

TEST_CASE("Visualizer - Initialization and Tab Setup") {
    auto manager = std::make_shared<juce::AudioDeviceManager>();
    manager->initialise(2, 2, nullptr, true);

    audio_plugin::RingBuffer ringBuffer;
    MockAudioDeviceHandler handler(manager);
    audio_settings::Settings settings(&ringBuffer, &handler);

    Visualizer visualizer;
    visualizer.setSize(800, 600);

    juce::DocumentWindow window("Test", juce::Colours::darkgrey, juce::DocumentWindow::closeButton);
    window.setContentNonOwned(&visualizer, false);
    window.setVisible(true);

    visualizer.configureVisualizer(&settings);

    CHECK(visualizer.getNumChildComponents() >= 1);
    CHECK(visualizer.isVisible());
}
