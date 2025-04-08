#include "DidiCompensate/PluginProcessor.h"
#include "DidiCompensate/PluginEditor.h"

namespace audio_plugin {
AudioPluginAudioProcessorEditor::AudioPluginAudioProcessorEditor(
    AudioPluginAudioProcessor& p)
    : AudioProcessorEditor(&p), processorRef(p), didiVisualizer() {
    setSize(800, 600);
    addAndMakeVisible(didiVisualizer);
    didiVisualizer.configureVisualizer(&processorRef.getSettings());
}

AudioPluginAudioProcessorEditor::~AudioPluginAudioProcessorEditor() {}

void AudioPluginAudioProcessorEditor::paint(juce::Graphics& g) {
    g.fillAll(
        getLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId));

    g.setColour(juce::Colours::white);
    g.setFont(15.0f);
    g.drawFittedText("Didi Compensate 0.3.0", getLocalBounds(), juce::Justification::centred, 1);
}

void AudioPluginAudioProcessorEditor::resized() {
    didiVisualizer.setBounds(getLocalBounds().reduced(5));
}

Visualizer& AudioPluginAudioProcessorEditor::getVisualizer() {
    return didiVisualizer;
}

} // namespace audio_plugin
