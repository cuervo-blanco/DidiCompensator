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
  didiSettings.detectionThreshold = 0.05f;
  didiSettings.referenceTrack = 0;
  didiSettings.interpolationSamples = 500;
  didiSettings.inputChannels = 2;
  didiSettings.outputChannels = 2;
  didiSettings.crossCorrelationWindowSize = 4096;
  didiSettings.maxDelaySamples = 800;
  didiSettings.ringBuffer = &ringBuffer;

  audioDeviceHandler.initialize (&deviceManager, didiSettings.inputChannels, didiSettings.outputChannels);

  didiSettings.deviceManager = &deviceManager;
  didiSettings.availableAudioDevices = audioDeviceHandler.getDeviceList();
  if (didiSettings.availableAudioDevices.size() == 0) {
    DBG ("No audio devices found!");
    didiSettings.availableAudioDevices.add ("No Device"); // Prevent empty array access
  }
  didiSettings.availableSampleRates = audioDeviceHandler.getAvailableSampleRates();
  didiSettings.availableBufferSizes = audioDeviceHandler.getAvailableBufferSizes();
  didiSettings.inputDeviceIndex = audioDeviceHandler.getInputDeviceIndex();
  didiSettings.outputDeviceIndex = audioDeviceHandler.getOutputDeviceIndex();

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
  // Array´s
  for (int Ch = 0; Ch < didiSettings.inputChannels; Ch++) {
    didiSettings.activeDelaySamples.set (Ch, 0);
    didiSettings.previousDelaySamples.set (Ch, 0);
    didiSettings.instantaneousMaxAmplitude.set (Ch, didiSettings.detectionThreshold);
    didiSettings.globalMaxAmplitude.set (Ch, didiSettings.detectionThreshold);
    didiSettings.averageAmplitude.set (Ch, 0.0f);
    didiSettings.correlationSums.set (Ch, 0.0f);
  }

  // Processor
  didiSettings.bufferSize = samplesPerBlock;
  didiSettings.sampleRate = static_cast<int> (sampleRate);
  didiProcessor.initialize (&didiSettings);
  didiProcessor.enableChannelForAnalysis (1);
  didiProcessor.enableChannelForAnalysis (2);

  // Delay Line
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

  if (didiSettings.compensationActive) {
    for (int Ch = 0; Ch < didiSettings.inputChannels; Ch++) {
      int delayNuevo = didiSettings.activeDelaySamples.getUnchecked (Ch);
      int delayViejo = didiSettings.previousDelaySamples.getUnchecked (Ch);

      if (delayNuevo > delayViejo + 15 || delayNuevo < delayViejo - 15) {
        buffer.clear (Ch, 0, buffer.getNumSamples());
        ringBuffer.fetchCrossFade(&buffer, static_cast<uint32_t> (buffer.getNumSamples()), delayViejo, delayNuevo, Ch, Ch, didiSettings.interpolationSamples);

        didiSettings.previousDelaySamples.set (Ch, delayNuevo);
      } else {
        ringBuffer.fetchAudioData(&buffer, static_cast<uint32_t> (buffer.getNumSamples()), delayViejo, Ch, Ch);
      }
    }
  }
  didiProcessor.analyzeAudioChannels();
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
