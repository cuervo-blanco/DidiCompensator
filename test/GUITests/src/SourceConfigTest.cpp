#include <doctest/doctest.h>
#include "DidiCompensate/Visualizer.h"
#include "DidiCompensate/Settings.h"

TEST_CASE("SourceConfig - Initialization populates combo boxes") {
    SourceConfig config;

    juce::DocumentWindow window("Test", juce::Colours::lightgrey, juce::DocumentWindow::closeButton);
    window.setContentNonOwned(&config, false);
    window.setVisible(true);

    audio_settings::Settings settings(nullptr, nullptr);
    config.initialize(&settings);

    CHECK(config.isVisible());
    CHECK(config.getNumChildComponents() >= 1);
}
