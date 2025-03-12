#include "DidiCompensate/PluginProcessor.h"
#include "DidiCompensate/PluginEditor.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace audio_plugin {
AudioPluginAudioProcessor::AudioPluginAudioProcessor()
  : AudioProcessor(
    BusesProperties()
#if ! JucePlugin_IsMidiEffect
  #if ! JucePlugin_IsSynth
      .withInput("Input", juce::AudioChannelSet::stereo(), true)
  #endif
      .withOutput("Output", juce::AudioChannelSet::stereo(), true)
#endif
      ),
    ringBuffer(),
    audioDeviceHandler(&deviceManager),
    didiSettings(&ringBuffer, &audioDeviceHandler) {

    AudioDeviceHandler::IOSetup initialSetup = {
    didiSettings.inputChannels(),
    didiSettings.outputChannels()
  };
  audioDeviceHandler.initialize(initialSetup);
  didiSettings.setDeviceConfig(deviceManager);
}

AudioPluginAudioProcessor::~AudioPluginAudioProcessor() {
  ringBuffer.deallocateBuffer();
}

const juce::String AudioPluginAudioProcessor::getName() const {
  return JucePlugin_Name;
}

bool AudioPluginAudioProcessor::acceptsMidi() const {
#if JucePlugin_WantsMidiInput
  return true;
#else
  return false;
#endif
}

bool AudioPluginAudioProcessor::producesMidi() const {
#if JucePlugin_ProducesMidiOutput
  return true;
#else
  return false;
#endif
}

bool AudioPluginAudioProcessor::isMidiEffect() const {
#if JucePlugin_IsMidiEffect
  return true;
#else
  return false;
#endif
}

double AudioPluginAudioProcessor::getTailLengthSeconds() const {
  return 0.0;
}

int AudioPluginAudioProcessor::getNumPrograms() {
  return 1;
}

int AudioPluginAudioProcessor::getCurrentProgram() {
  return 0;
}

void AudioPluginAudioProcessor::setCurrentProgram(int index) {
  juce::ignoreUnused(index);
}

const juce::String AudioPluginAudioProcessor::getProgramName(int index) {
  juce::ignoreUnused(index);
  return {};
}

void AudioPluginAudioProcessor::changeProgramName(int index,
                                                  const juce::String& newName) {
  juce::ignoreUnused(index, newName);
}

void AudioPluginAudioProcessor::prepareToPlay(double sampleRate,
                                              int samplesPerBlock) {
  didiSettings.setDefaultResults();
  didiSettings.setDefaultBufferSettings(sampleRate, samplesPerBlock);
  delayProcessor.initialize(&didiSettings);
  DBG("Allocating Ring Buffer: Channels=" + juce::String(didiSettings.inputChannels()) + " Frames=65536");
  ringBuffer.allocateBuffer(didiSettings.inputChannels(), RingBuffer::RING_BUFFER_SIZE);
}

void AudioPluginAudioProcessor::releaseResources() {}

bool AudioPluginAudioProcessor::isBusesLayoutSupported(
  const BusesLayout& layouts) const {
#if JucePlugin_IsMidiEffect
  juce::ignoreUnused(layouts);
  return true;
#else
  if(layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
    return false;

  #if ! JucePlugin_IsSynth
  if(layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
    return false;
  #endif

  return true;
#endif
}

void AudioPluginAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                             juce::MidiBuffer& midiMessages) {
  juce::ignoreUnused(midiMessages);
  juce::ScopedNoDenormals noDenormals;

  auto totalNumInputChannels = getTotalNumInputChannels();
  auto totalNumOutputChannels = getTotalNumOutputChannels();
  DBG("Processing Block: Channels=" + juce::String(didiSettings.inputChannels()));

  // This is here to avoid people getting screaming feedback
  for(auto ch = totalNumInputChannels; ch < totalNumOutputChannels; ++ch) {
    buffer.clear(ch, 0, buffer.getNumSamples());
  }

  auto sizeOfBufferInFrames = static_cast<uint32_t>(buffer.getNumSamples());
  ringBuffer.storeAudioData(&buffer, sizeOfBufferInFrames, START_OFFSET);
  processDelayCompensation(buffer);

}

void AudioPluginAudioProcessor::processDelayCompensation(juce::AudioBuffer<float>& buffer) {
  if (!didiSettings.compensationSettings().compensationActive) {
      return;
  }
  for (int ch = 0; ch < didiSettings.inputChannels(); ++ch) {
      processChannelCompensation(buffer, ch);
  }
  delayProcessor.analyzeAudioChannels();
}

void AudioPluginAudioProcessor::processChannelCompensation(juce::AudioBuffer<float>& buffer, int channel) {
    auto [newDelay, oldDelay] = getChannelDelays(channel);

    if (shouldApplyCrossFade(oldDelay, newDelay)) {
        applyCrossFade(buffer, channel, oldDelay, newDelay);
        didiSettings.trackingResults().previousDelaySamples.set(channel, newDelay);
    } else {
        applyStandardFetch(buffer, channel, oldDelay);
    }
}

std::pair<int, int> AudioPluginAudioProcessor::getChannelDelays(int ch) {
    int newDelay = didiSettings.trackingResults().activeDelaySamples.getUnchecked(ch);
    int oldDelay = didiSettings.trackingResults().previousDelaySamples.getUnchecked(ch);
    return {newDelay, oldDelay};
}

bool AudioPluginAudioProcessor::shouldApplyCrossFade(int oldDelay, int newDelay) {
    return std::abs(newDelay - oldDelay) > DELAY_ADJUSTMENT_THRESHOLD;
}

void AudioPluginAudioProcessor::applyCrossFade(juce::AudioBuffer<float>& buffer, int ch, int oldDelay, int newDelay) {
    buffer.clear(ch, START_OFFSET, buffer.getNumSamples());
    ringBuffer.fetchCrossFade(&buffer, static_cast<uint32_t>(buffer.getNumSamples()), 
                              oldDelay, newDelay, ch, ch, 
                              didiSettings.compensationSettings().interpolationSamples);
}

void AudioPluginAudioProcessor::applyStandardFetch(juce::AudioBuffer<float>& buffer, int ch, int delay) {
    ringBuffer.fetchAudioData(&buffer, static_cast<uint32_t>(buffer.getNumSamples()), delay, ch, ch);
}

bool AudioPluginAudioProcessor::hasEditor() const {
  return true;
}

juce::AudioProcessorEditor* AudioPluginAudioProcessor::createEditor() {
  return new audio_plugin::AudioPluginAudioProcessorEditor(*this);
}

void AudioPluginAudioProcessor::getStateInformation(
  juce::MemoryBlock& destData) {
  juce::ignoreUnused(destData);
}

void AudioPluginAudioProcessor::setStateInformation(const void* data,
                                                    int sizeInBytes) {
  juce::ignoreUnused(data, sizeInBytes);
}

Settings& AudioPluginAudioProcessor::getSettings() {
  return didiSettings;
}

RingBuffer& AudioPluginAudioProcessor::getRingBuffer() {
  return ringBuffer;
}

juce::AudioDeviceManager& AudioPluginAudioProcessor::getDeviceManager() {
  return deviceManager;
}

AudioDeviceHandler& AudioPluginAudioProcessor::getAudioDeviceHandler() {
  return audioDeviceHandler;
}

DelayProcessor& AudioPluginAudioProcessor::getDelayProcessor() {
  return delayProcessor;
}
} // namespace audio_plugin

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
  return new audio_plugin::AudioPluginAudioProcessor();
}
