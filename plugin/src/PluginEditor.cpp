#include "DidiCompensate/PluginProcessor.h"
#include "DidiCompensate/PluginEditor.h"
#include "DidiCompensate/Components/LevelMeter.h"

namespace audio_plugin {
AudioPluginAudioProcessorEditor::AudioPluginAudioProcessorEditor(
    AudioPluginAudioProcessor& p)
    : AudioProcessorEditor(&p), processorRef(p) {
    setSize(800, 600);
    addAndMakeVisible(inputMeter);
    addAndMakeVisible(outputMeter);

    startTimerHz(30); 
}

AudioPluginAudioProcessorEditor::~AudioPluginAudioProcessorEditor() {}

void AudioPluginAudioProcessorEditor::paint(juce::Graphics& g) {
    g.fillAll(juce::Colours::black);

    g.setColour(juce::Colours::white);
    g.setFont(15.0f);
    g.drawFittedText("Didi Compensate", getLocalBounds(), juce::Justification::centred, 1);
}

void AudioPluginAudioProcessorEditor::resized() {
  auto area = getLocalBounds().reduced(20);
  inputMeter.setBounds(area.removeFromLeft(area.getWidth() / 2).reduced(10));
  outputMeter.setBounds(area.reduced(10));
}

void AudioPluginAudioProcessorEditor::timerCallback() {
    inputMeter.setLevel(processorRef.inputLevel());
    outputMeter.setLevel(processorRef.outputLevel());
}

} // namespace audio_plugin
