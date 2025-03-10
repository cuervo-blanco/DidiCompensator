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
  ) {

  didiSettings.initialize(&ringBuffer);

  audioDeviceHandler.initialize(&deviceManager, didiSettings.inputChannels, didiSettings.outputChannels);

  didiSettings.deviceConfig.deviceManager = &deviceManager;
  didiSettings.deviceConfig.availableAudioDevices = audioDeviceHandler.getDeviceList();

  if (didiSettings.deviceConfig.availableAudioDevices.size() == 0) {
    DBG ("No audio devices found!");
    didiSettings.deviceConfig.availableAudioDevices.add("No Device");
  }

  didiSettings.bufferSettings.availableSampleRates = audioDeviceHandler.getAvailableSampleRates();
  didiSettings.bufferSettings.availableBufferSizes = audioDeviceHandler.getAvailableBufferSizes();
  didiSettings.deviceConfig.inputDeviceIndex = audioDeviceHandler.getInputDeviceIndex();
  didiSettings.deviceConfig.outputDeviceIndex = audioDeviceHandler.getOutputDeviceIndex();

  if (audioDeviceHandler.getMaxInputChannelCount() < didiSettings.inputChannels) {
    didiSettings.inputChannels = audioDeviceHandler.getMaxInputChannelCount();
    std::cout << "Number of inputs changeg to: " << audioDeviceHandler.getMaxInputChannelCount() << "\n";
  }

  if (audioDeviceHandler.getMaxOutputChannelCount() < didiSettings.outputChannels) {
    didiSettings.outputChannels = audioDeviceHandler.getMaxOutputChannelCount();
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
  for (int ch = 0; ch < didiSettings.inputChannels; ch++) {
    didiSettings.analysisResults.trackingResults.activeDelaySamples.set (ch, 0);
    didiSettings.analysisResults.trackingResults.previousDelaySamples.set (ch, 0);
    didiSettings.analysisResults.amplitudeResults.instantaneousMaxAmplitude.set (ch, didiSettings.compensationSettings.detectionThreshold);
    didiSettings.analysisResults.amplitudeResults.globalMaxAmplitude.set (ch, didiSettings.compensationSettings.detectionThreshold);
    didiSettings.analysisResults.amplitudeResults.averageAmplitude.set (ch, 0.0f);
    didiSettings.analysisResults.correlationResults.correlationSums.set (ch, 0.0f);
  }

  didiSettings.bufferSettings.bufferSize = samplesPerBlock;
  didiSettings.bufferSettings.sampleRate = static_cast<int>(sampleRate);
  delayProcessor.initialize(&didiSettings);
  delayProcessor.enableChannelForAnalysis(1);
  delayProcessor.enableChannelForAnalysis(2);

  DBG ("Allocating Ring Buffer: Channels=" + juce::String (didiSettings.inputChannels) + " Frames=65536");
  ringBuffer.allocateBuffer(didiSettings.inputChannels, 65536);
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
  DBG ("Processing Block: Channels=" + juce::String (didiSettings.inputChannels));

  // This is here to avoid people getting screaming feedback
  for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i) {
    buffer.clear (i, 0, buffer.getNumSamples());
  }

  ringBuffer.storeAudioData(&buffer, static_cast<uint32_t> (buffer.getNumSamples()), 0);

  if (didiSettings.compensationSettings.compensationActive) {
    for (int Ch = 0; Ch < didiSettings.inputChannels; Ch++) {
      int delayNuevo = didiSettings.analysisResults.trackingResults.activeDelaySamples.getUnchecked (Ch);
      int delayViejo = didiSettings.analysisResults.trackingResults.previousDelaySamples.getUnchecked (Ch);

      if (delayNuevo > delayViejo + 15 || delayNuevo < delayViejo - 15) {
        buffer.clear (Ch, 0, buffer.getNumSamples());
        ringBuffer.fetchCrossFade(&buffer, static_cast<uint32_t> (buffer.getNumSamples()), delayViejo, delayNuevo, Ch, Ch, didiSettings.compensationSettings.interpolationSamples);

        didiSettings.analysisResults.trackingResults.previousDelaySamples.set (Ch, delayNuevo);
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
} // namespace audio_plugin

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
  return new audio_plugin::AudioPluginAudioProcessor();
}
