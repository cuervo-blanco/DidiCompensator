#include "DidiCompensate/PluginEditor.h"
#include "DidiCompensate/PluginProcessor.h"

#include <juce_gui_extra/juce_gui_extra.h>

namespace audio_plugin {
AudioPluginAudioProcessorEditor::AudioPluginAudioProcessorEditor(AudioPluginAudioProcessor& p)
    : juce::AudioProcessorEditor(&p), processorRef(p)
{
    juce::ignoreUnused(processorRef);
    setSize(800, 600);
}

AudioPluginAudioProcessorEditor::~AudioPluginAudioProcessorEditor() {}

void AudioPluginAudioProcessorEditor::paint(juce::Graphics& g) {}

void AudioPluginAudioProcessorEditor::resized() {}
} // namespace audio_plugin
