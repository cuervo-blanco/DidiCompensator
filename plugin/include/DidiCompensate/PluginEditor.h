#pragma once

#include "DelayProcessor.h"
#include "Visualizer.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace audio_plugin {

class AudioPluginAudioProcessorEditor : public juce::AudioProcessorEditor {
  public:
  explicit AudioPluginAudioProcessorEditor (AudioPluginAudioProcessor&);
  ~AudioPluginAudioProcessorEditor() override;

  void paint (juce::Graphics&) override;
  void resized() override;
  Visualizer& getVisualizer();

  private:
  AudioPluginAudioProcessor& processorRef;

  Visualizer& didiVisualizer;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioPluginAudioProcessorEditor)
};
} // namespace audio_plugin
