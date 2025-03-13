#include "DidiCompensate/PluginProcessor.h"
#include "DidiCompensate/PluginEditor.h"
#include "DidiCompensate/Utilities/FrameConfig.h"
#include "DidiCompensate/Settings.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <optional>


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
    auto frameSample1 = createSampleFrame(channel, oldDelay);
    auto frameSample2 = createSampleFrame(channel, newDelay);

    if (shouldApplyCrossFade(oldDelay, newDelay)) {
        buffer.clear(channel, START_OFFSET, buffer.getNumSamples());
        applyCrossFade(frameSample1, frameSample2, buffer);
        didiSettings.trackingResults().previousDelaySamples.set(channel, newDelay);
    } else {
        auto frameSample3 = createSampleFrame(channel);
        applyStandardFetch(frameSample1, frameSample3, buffer);
    }
}

std::pair<int64_t,int64_t> AudioPluginAudioProcessor::getChannelDelays(int ch) {
    auto newDelay = didiSettings.trackingResults().activeDelaySamples.getUnchecked(ch); 
    auto oldDelay = didiSettings.trackingResults().previousDelaySamples.getUnchecked(ch);
    return std::make_pair(static_cast<int64_t>(newDelay), static_cast<int64_t>(oldDelay));
}

bool AudioPluginAudioProcessor::shouldApplyCrossFade(int oldDelay, int newDelay) {
    return std::abs(newDelay - oldDelay) > DELAY_ADJUSTMENT_THRESHOLD;
}

void AudioPluginAudioProcessor::applyCrossFade(SampleFrame frameSample1,
                                                SampleFrame frameSample2,
                                                juce::AudioBuffer<float>& buffer) {
    auto blendFactor = didiSettings.compensationSettings().interpolationSamples;
    auto duration = static_cast<uint32_t>(buffer.getNumSamples());

    auto frameMap = createFetchMap(frameSample1, frameSample2, duration, blendFactor);
    auto fetchFrame = createFetchFrame(frameMap, std::nullopt, &buffer, nullptr);

    ringBuffer.fetchCrossFade(fetchFrame);
}

void AudioPluginAudioProcessor::applyStandardFetch(SampleFrame frameSample1, 
                                                    SampleFrame frameSample2,
                                                    juce::AudioBuffer<float>& buffer){
        auto duration = static_cast<uint32_t>(buffer.getNumSamples());
        auto frameMap = createFetchMap(frameSample1, frameSample2, duration);
        auto fetchFrame = createFetchFrame(frameMap, std::nullopt, &buffer, nullptr);
        ringBuffer.fetchSingleChannelAudioData(fetchFrame);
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

audio_settings::Settings& AudioPluginAudioProcessor::getSettings() {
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
