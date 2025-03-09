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
  didiSettings.tresholdDetect = 0.05f;
  didiSettings.trackRef = 0;
  didiSettings.InterpNumSpls = 500;
  didiSettings.inChannels = 2;
  didiSettings.OutChannels = 2;
  didiSettings.XcorrWindowSize = 4096;
  didiSettings.maxDelayInSamples = 800;
  didiSettings.ringBuffer = &mRingBuffer;

  mRMAudioDevice.initialize (&DeviceManager, didiSettings.inChannels, didiSettings.OutChannels);

  didiSettings.DeviceManager = &DeviceManager;
  didiSettings.DisposivosDeAudioDisponibles = mRMAudioDevice.getIODevicesArray();
  if (didiSettings.DisposivosDeAudioDisponibles.size() == 0) {
    DBG("No audio devices found!");
    didiSettings.DisposivosDeAudioDisponibles.add("No Device"); // Prevent empty array access
  }
  didiSettings.FrecsMuestreoDisponibles = mRMAudioDevice.getAvailableSampleRates();
  didiSettings.TamsDeBufferDisponibles = mRMAudioDevice.getAvailableBufferSizes();
  didiSettings.IdxDispEntrada = mRMAudioDevice.getInputDeviceIdx();
  didiSettings.IdxDispSalida = mRMAudioDevice.getOutputDeviceIdx();

  if (mRMAudioDevice.getMaxInputNumberChannels() < didiSettings.inChannels) {
    didiSettings.inChannels = mRMAudioDevice.getMaxInputNumberChannels();
    std::cout << "Number of inputs changeg to: " << mRMAudioDevice.getMaxInputNumberChannels() << "\n";
  }
  if (mRMAudioDevice.getMaxOutputNumberChannels() < didiSettings.OutChannels) {
    didiSettings.OutChannels = mRMAudioDevice.getMaxOutputNumberChannels();
    std::cout << "Number of outputs changeg to: " << mRMAudioDevice.getMaxOutputNumberChannels() << "\n";
  }
}

AudioPluginAudioProcessor::~AudioPluginAudioProcessor() {
  mRingBuffer.Deallocate();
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
  for (int Ch = 0; Ch < didiSettings.inChannels; Ch++) {
    didiSettings.DelaysArrayAct.set (Ch, 0);
    didiSettings.DelaysArrayAnt.set (Ch, 0);
    didiSettings.ampMaxInst.set (Ch, didiSettings.tresholdDetect);
    didiSettings.ampMaxGlob.set (Ch, didiSettings.tresholdDetect);
    didiSettings.ampProm.set (Ch, 0.0f);
    didiSettings.CorrSumIdx.set (Ch, 0.0f);
  }

  // Processor
  didiSettings.bufferSize = samplesPerBlock;
  didiSettings.FrecMuestreo = static_cast<int>(sampleRate);
  didiProcessor.initialize (&didiSettings);
  didiProcessor.enableChannelForAnalysis (1);
  didiProcessor.enableChannelForAnalysis (2);

  // Delay Line
  DBG("Allocating Ring Buffer: Channels=" + juce::String(didiSettings.inChannels) + " Frames=65536");
  mRingBuffer.Allocate(didiSettings.inChannels, 65536);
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
  DBG("Processing Block: Channels=" + juce::String(didiSettings.inChannels));

  // This is here to avoid people getting screaming feedback
  for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i) {
    buffer.clear (i, 0, buffer.getNumSamples());
  }

  mRingBuffer.Store (&buffer, static_cast<uint32_t> (buffer.getNumSamples()), 0);

  if (didiSettings.activateCompensation) {
    for (int Ch = 0; Ch < didiSettings.inChannels; Ch++) {
      int delayNuevo = didiSettings.DelaysArrayAct.getUnchecked (Ch);
      int delayViejo = didiSettings.DelaysArrayAnt.getUnchecked (Ch);

      if (delayNuevo > delayViejo + 15 || delayNuevo < delayViejo - 15) {
        buffer.clear (Ch, 0, buffer.getNumSamples());
        mRingBuffer.FetchMovCrossFade (&buffer, static_cast<uint32_t> (buffer.getNumSamples()), delayViejo, delayNuevo, Ch, Ch, didiSettings.InterpNumSpls);

        didiSettings.DelaysArrayAnt.set (Ch, delayNuevo);
      } else {
        mRingBuffer.Fetch (&buffer, static_cast<uint32_t> (buffer.getNumSamples()), delayViejo, Ch, Ch);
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
