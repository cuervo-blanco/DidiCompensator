#pragma once

#include "Visualizer.h"
#include "DeviceManager.h"
#include "RingBuffer.h"
#include "DelayProcessor.h"
#include "Settings.h"


#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

namespace audio_plugin {
class AudioPluginAudioProcessor : public juce::AudioProcessor {
  public:
  AudioPluginAudioProcessor();
  ~AudioPluginAudioProcessor() override;

  void prepareToPlay(double sampleRate, int samplesPerBlock) override;
  void releaseResources() override;

  bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

  void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
  using AudioProcessor::processBlock;

  juce::AudioProcessorEditor* createEditor() override;
  bool hasEditor() const override;

  const juce::String getName() const override;

  bool acceptsMidi() const override;
  bool producesMidi() const override;
  bool isMidiEffect() const override;
  double getTailLengthSeconds() const override;

  int getNumPrograms() override;
  int getCurrentProgram() override;
  void setCurrentProgram(int index) override;
  const juce::String getProgramName(int index) override;
  void changeProgramName(int index, const juce::String& newName) override;

  void getStateInformation(juce::MemoryBlock& destData) override;
  void setStateInformation(const void* data, int sizeInBytes) override;

  Settings& getSettings();
  RingBuffer& getRingBuffer();
  juce::AudioDeviceManager& getDeviceManager();
  AudioDeviceHandler& getAudioDeviceHandler();
  DelayProcessor& getDelayProcessor();

  private:
  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioPluginAudioProcessor)

  void processDelayCompensation(juce::AudioBuffer<float>& buffer);
  void processChannelCompensation(juce::AudioBuffer<float>& buffer, int channel);
  std::pair<int, int> getChannelDelays(int ch);
  bool shouldApplyCrossFade(int oldDelay, int newDelay);
  void applyCrossFade(juce::AudioBuffer<float>& buffer, int ch, int oldDelay, int newDelay);
  void applyStandardFetch(juce::AudioBuffer<float>& buffer, int ch, int delay);

  juce::AudioDeviceManager deviceManager;
  RingBuffer ringBuffer;
  AudioDeviceHandler audioDeviceHandler;
  Settings didiSettings;

  DelayProcessor delayProcessor;
  static constexpr int START_OFFSET = 0;
  static constexpr int DELAY_ADJUSTMENT_THRESHOLD = 15;
};
} // namespace audio_plugin
