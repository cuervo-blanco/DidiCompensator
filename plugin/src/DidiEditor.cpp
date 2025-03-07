#include "DidiCompensate/PluginEditor.h"
#include "DidiCompensate/PluginProcessor.h"

namespace audio_plugin {
AudioPluginAudioProcessorEditor::AudioPluginAudioProcessorEditor (
  AudioPluginAudioProcessor& p)
  : AudioProcessorEditor (&p), processorRef (p), mDlyComp_GUI() {
  juce::ignoreUnused (processorRef);
  setSize (800, 600);
  addAndMakeVisible (processorRef.mDlyComp_GUI);
  mDlyComp_GUI.ConfigurarVisu (&processorRef.dlyVars);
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
  mDlyComp_GUI.setBounds (getLocalBounds().reduced (5));
}
} // namespace audio_plugin
