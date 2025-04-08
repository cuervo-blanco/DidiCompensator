#include <doctest/doctest.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include "DidiCompensate/PluginEditor.h"
#include "DidiCompensate/PluginProcessor.h"

using namespace audio_plugin;

class DummyProcessor : public AudioPluginAudioProcessor {
public:
    DummyProcessor()
        : AudioPluginAudioProcessor(), settings(nullptr, nullptr) {}
    audio_settings::Settings& getSettings() override {
        return settings;
    }

private:
    audio_settings::Settings settings;
};

TEST_CASE("PluginEditor - Initialization") {
    juce::MessageManager::getInstance();
    juce::MessageManagerLock mmLock;

    DummyProcessor dummyProcessor;

    {
        auto* editor = new AudioPluginAudioProcessorEditor(dummyProcessor);
        juce::DocumentWindow window("TestWindow", juce::Colours::lightgrey, juce::DocumentWindow::closeButton);
        window.setUsingNativeTitleBar(false);
        window.setContentOwned(editor, true);
        window.setResizable(false, false);
        window.centreWithSize(editor->getWidth(), editor->getHeight());
        window.setVisible(true);

        CHECK(editor->getWidth() >= 790);
        CHECK(editor->getHeight() >= 570);
    }
}

TEST_CASE("PluginEditor - Visualizer Configuration") {
    juce::MessageManager::getInstance();
    juce::MessageManagerLock mmLock;

    DummyProcessor dummyProcessor;
    AudioPluginAudioProcessorEditor editor(dummyProcessor);

    auto& visualizer = editor.getVisualizer();
    CHECK(&visualizer != nullptr);
}

TEST_CASE("PluginEditor - Resized sets bounds") {
    juce::MessageManager::getInstance();
    juce::MessageManagerLock mmLock;

    DummyProcessor dummyProcessor;
    auto* editor = new AudioPluginAudioProcessorEditor(dummyProcessor);

    juce::DocumentWindow window("TestWindow", juce::Colours::lightgrey, juce::DocumentWindow::closeButton);
    window.setUsingNativeTitleBar(false);
    window.setContentOwned(editor, true);
    window.setResizable(false, false);
    window.centreWithSize(editor->getWidth(), editor->getHeight());
    window.setVisible(true);

    editor->setBounds(0, 0, 800, 600);
    editor->resized();

    auto& visualizer = editor->getVisualizer();
    juce::Rectangle<int> expectedBounds = editor->getLocalBounds().reduced(5);
    CHECK(visualizer.getBounds() == expectedBounds);
}
