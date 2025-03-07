#pragma once

#include "DidiProcessor.h"
#include "DidiVisuals.h"
#include <juce_gui_basics/juce_gui_basics.h>


namespace audio_plugin {

class AudioPluginAudioProcessorEditor : public juce::AudioProcessorEditor {
public:
  explicit AudioPluginAudioProcessorEditor(AudioPluginAudioProcessor&);
  ~AudioPluginAudioProcessorEditor() override;

  void paint(juce::Graphics&) override;
  void resized() override;

private:
  AudioPluginAudioProcessor& processorRef;

  DlyComp_GUI mDlyComp_GUI;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioPluginAudioProcessorEditor)
};
}  // namespace audio_plugin

