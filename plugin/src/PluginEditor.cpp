#include "DidiCompensate/PluginEditor.h"
#include "DidiCompensate/PluginProcessor.h"
#include "DidiCompensate/UI/Visu.h"

#include <juce_gui_extra/juce_gui_extra.h>

namespace audio_plugin {
AudioPluginAudioProcessorEditor::AudioPluginAudioProcessorEditor(AudioPluginAudioProcessor& p,
                                                                 core::DelayState& delayState)
    : AudioProcessorEditor(&p), processorRef(p), visu(&delayState, p.apvts) {
    juce::ignoreUnused(processorRef);
    setSize(800, 600);
    addAndMakeVisible(visu);
    visu.actDatosInit();
}

AudioPluginAudioProcessorEditor::~AudioPluginAudioProcessorEditor() {}

void AudioPluginAudioProcessorEditor::paint(juce::Graphics& g) {}

void AudioPluginAudioProcessorEditor::resized() {
    juce::Rectangle<int> b = getBounds();
    visu.setBounds(b.reduced(5));
}
} // namespace audio_plugin
