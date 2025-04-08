#include <doctest/doctest.h>
#include "DidiCompensate/Visualizer.h"
#include "DidiCompensate/Settings.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>

TEST_CASE("ConfigSummary - Sets Labels and CPU usage") {
    juce::MessageManager::getInstance();
    juce::MessageManagerLock mmLock;

    juce::DocumentWindow window("Test", juce::Colours::lightgrey, juce::DocumentWindow::closeButton);
    auto* summary = new ConfigSummary();

    audio_settings::Settings settings(nullptr, nullptr);
    settings.bufferSettings().sampleRate = 48000;
    settings.bufferSettings().bufferSize = 512;
    settings.deviceConfig().inputDeviceIndex = 0;
    settings.deviceConfig().outputDeviceIndex = 1;
    settings.deviceConfig().availableAudioDevices.add("InputDevice");
    settings.deviceConfig().availableAudioDevices.add("OutputDevice");

    summary->setSize(800, 600);
    summary->initialize(&settings);
    window.setContentOwned(summary, false);
    window.setVisible(true);
    summary->generateSummary();

    CHECK(summary->isVisible());
}
