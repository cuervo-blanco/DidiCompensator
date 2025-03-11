#include "DidiCompensate/PluginProcessor.h"
#include "DidiCompensate/PluginEditor.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace audio_plugin {
AudioPluginAudioProcessor::AudioPluginAudioProcessor()
  : AudioProcessor (
    BusesProperties()
#if ! JucePlugin_IsMidiEffect
  #if ! JucePlugin_IsSynth
      .withInput ("Input", juce::AudioChannelSet::stereo(), true)
  #endif
      .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
#endif
  ), ringBuffer(), didiSettings(&ringBuffer) {

  audioDeviceHandler.initialize(&deviceManager, didiSettings.inputChannels(), didiSettings.outputChannels());

  auto& deviceConfig = didiSettings.deviceConfig();
  auto& bufferSettings = didiSettings.bufferSettings();

  deviceConfig.deviceManager = &deviceManager;
  deviceConfig.availableAudioDevices = audioDeviceHandler.getDeviceList();

  if (deviceConfig.availableAudioDevices.size() == 0) {
    DBG ("No audio devices found!");
    deviceConfig.availableAudioDevices.add("No Device");
  }

  bufferSettings.availableSampleRates = audioDeviceHandler.getAvailableSampleRates();
  bufferSettings.availableBufferSizes = audioDeviceHandler.getAvailableBufferSizes();
  deviceConfig.inputDeviceIndex = audioDeviceHandler.getInputDeviceIndex();
  deviceConfig.outputDeviceIndex = audioDeviceHandler.getOutputDeviceIndex();

  if (audioDeviceHandler.getMaxInputChannelCount() < didiSettings.inputChannels()) {
    didiSettings.inputChannels() = audioDeviceHandler.getMaxInputChannelCount();
    std::cout << "Number of inputs changeg to: " << audioDeviceHandler.getMaxInputChannelCount() << "\n";
  }

  if (audioDeviceHandler.getMaxOutputChannelCount() < didiSettings.outputChannels()) {
    didiSettings.outputChannels() = audioDeviceHandler.getMaxOutputChannelCount();
    std::cout << "Number of outputs changeg to: " << audioDeviceHandler.getMaxOutputChannelCount() << "\n";
  }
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

void AudioPluginAudioProcessor::setCurrentProgram (int index) {
  juce::ignoreUnused (index);
}

const juce::String AudioPluginAudioProcessor::getProgramName (int index) {
  juce::ignoreUnused (index);
  return {};
}

void AudioPluginAudioProcessor::changeProgramName (int index,
                                                   const juce::String& newName) {
  juce::ignoreUnused (index, newName);
}

void AudioPluginAudioProcessor::prepareToPlay (double sampleRate,
                                               int samplesPerBlock) {
  for (int ch = 0; ch < didiSettings.inputChannels(); ch++) {
    auto& compensationSettings = didiSettings.compensationSettings();
    didiSettings.trackingResults().activeDelaySamples.set (ch, 0);
    didiSettings.trackingResults().previousDelaySamples.set (ch, 0);
    didiSettings.amplitudeResults().instantaneousMaxAmplitude.set (ch, compensationSettings.detectionThreshold);
    didiSettings.amplitudeResults().globalMaxAmplitude.set (ch, compensationSettings.detectionThreshold);
    didiSettings.amplitudeResults().averageAmplitude.set (ch, 0.0f);
    didiSettings.correlationResults().correlationSums.set (ch, 0.0f);
  }

  didiSettings.bufferSettings().bufferSize = samplesPerBlock;
  didiSettings.bufferSettings().sampleRate = static_cast<int>(sampleRate);

  delayProcessor.initialize(&didiSettings);
  delayProcessor.enableChannelForAnalysis(1);
  delayProcessor.enableChannelForAnalysis(2);

  DBG ("Allocating Ring Buffer: Channels=" + juce::String (didiSettings.inputChannels()) + " Frames=65536");
  ringBuffer.allocateBuffer(didiSettings.inputChannels(), 65536);
}

void AudioPluginAudioProcessor::releaseResources() {}

bool AudioPluginAudioProcessor::isBusesLayoutSupported (
  const BusesLayout& layouts) const {
#if JucePlugin_IsMidiEffect
  juce::ignoreUnused (layouts);
  return true;
#else
  // Two Channels: ReferenceChannel & CompensatedChannel
  if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
    return false;

  #if ! JucePlugin_IsSynth
  if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
    return false;
  #endif

  return true;
#endif
}

void AudioPluginAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                              juce::MidiBuffer& midiMessages) {
  juce::ignoreUnused (midiMessages);

  juce::ScopedNoDenormals noDenormals;
  auto totalNumInputChannels = getTotalNumInputChannels();
  auto totalNumOutputChannels = getTotalNumOutputChannels();
  DBG ("Processing Block: Channels=" + juce::String (didiSettings.inputChannels()));

  // This is here to avoid people getting screaming feedback
  for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i) {
    buffer.clear (i, 0, buffer.getNumSamples());
  }

  ringBuffer.storeAudioData(&buffer, static_cast<uint32_t> (buffer.getNumSamples()), 0);

  if (didiSettings.compensationSettings().compensationActive) {
    for (int Ch = 0; Ch < didiSettings.inputChannels(); Ch++) {
      int delayNuevo = didiSettings.trackingResults().activeDelaySamples.getUnchecked (Ch);
      int delayViejo = didiSettings.trackingResults().previousDelaySamples.getUnchecked (Ch);

      if (delayNuevo > delayViejo + 15 || delayNuevo < delayViejo - 15) {
        buffer.clear (Ch, 0, buffer.getNumSamples());
        ringBuffer.fetchCrossFade(&buffer, static_cast<uint32_t> (buffer.getNumSamples()), delayViejo, delayNuevo, Ch, Ch, didiSettings.compensationSettings().interpolationSamples);

        didiSettings.trackingResults().previousDelaySamples.set (Ch, delayNuevo);
      } else {
        ringBuffer.fetchAudioData(&buffer, static_cast<uint32_t> (buffer.getNumSamples()), delayViejo, Ch, Ch);
      }
    }
  }
  delayProcessor.analyzeAudioChannels();
}

bool AudioPluginAudioProcessor::hasEditor() const {
  return true;
}

juce::AudioProcessorEditor* AudioPluginAudioProcessor::createEditor() {
  return new audio_plugin::AudioPluginAudioProcessorEditor (*this);
}

void AudioPluginAudioProcessor::getStateInformation (
  juce::MemoryBlock& destData) {
  juce::ignoreUnused (destData);
}

void AudioPluginAudioProcessor::setStateInformation (const void* data,
                                                     int sizeInBytes) {
  juce::ignoreUnused (data, sizeInBytes);
}

Visualizer& AudioPluginAudioProcessor::getVisualizer() {
    return didiVisualizer;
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

