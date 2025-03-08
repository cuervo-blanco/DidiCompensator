#include "DidiCompensate/MainProcessor.h"
#include "DidiCompensate/DidiEditor.h"

namespace audio_plugin {
AudioPluginAudioProcessorEditor::AudioPluginAudioProcessorEditor (
  AudioPluginAudioProcessor& p)
  : AudioProcessorEditor (&p), processorRef (p), didiVisuals() {
  juce::ignoreUnused (processorRef);
  setSize (800, 600);
  addAndMakeVisible (processorRef.didiVisuals);
  didiVisuals.ConfigurarVisu (&processorRef.didiSettings);
}

AudioPluginAudioProcessorEditor::~AudioPluginAudioProcessorEditor() {}

void AudioPluginAudioProcessorEditor::paint (juce::Graphics& g) {
  g.fillAll (
    getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));

  g.setColour (juce::Colours::white);
  g.setFont (15.0f);
  g.drawFittedText ("Didi Compensate 0.0.0", getLocalBounds(), juce::Justification::centred, 1);
}

void AudioPluginAudioProcessorEditor::resized() {
  // This is generally where you'll want to lay out the positions of any
  // subcomponents in your editor..
  didiVisuals.setBounds (getLocalBounds().reduced (5));
}
} // namespace audio_plugin
