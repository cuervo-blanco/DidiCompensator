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
}

void AudioPluginAudioProcessorEditor::resized() {
    auto area = getLocalBounds().reduced(20);

    auto meterWidth = 30;
    auto meterSpacing = 10;

    auto inputArea = area.removeFromLeft(meterWidth);
    inputMeter.setBounds(inputArea);

    area.removeFromLeft(meterSpacing); 

    auto outputArea = area.removeFromLeft(meterWidth);
    outputMeter.setBounds(outputArea);
}


void AudioPluginAudioProcessorEditor::timerCallback() {
    inputMeter.setLevel(processorRef.inputLevel());
    outputMeter.setLevel(processorRef.outputLevel());
}

} // namespace audio_plugin
