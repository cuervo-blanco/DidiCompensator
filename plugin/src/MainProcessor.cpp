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
  dlyVars.tresholdDetect = 0.05f;
  dlyVars.trackRef = 0;
  dlyVars.InterpNumSpls = 500;
  dlyVars.inChannels = 16;
  dlyVars.OutChannels = 2;
  dlyVars.XcorrWindowSize = 4096;
  dlyVars.maxDelayInSpl = 800;
  dlyVars.ringBuffer = &mRingBuffer;

  mRMAudioDevice.Initialise (&DeviceManager, dlyVars.inChannels, dlyVars.OutChannels);

  dlyVars.DeviceManager = &DeviceManager;
  dlyVars.DisposivosDeAudioDisponibles = mRMAudioDevice.getIODevicesArray();
  dlyVars.FrecsMuestreoDisponibles = mRMAudioDevice.getAvailableSampleRates();
  dlyVars.TamsDeBufferDisponibles = mRMAudioDevice.getAvailableBufferSizes();
  dlyVars.IdxDispEntrada = mRMAudioDevice.getInputDeviceIdx();
  dlyVars.IdxDispSalida = mRMAudioDevice.getOutputDeviceIdx();

  if (mRMAudioDevice.getMaxInputNumberChannels() < dlyVars.inChannels) {
    dlyVars.inChannels = mRMAudioDevice.getMaxInputNumberChannels();
    std::cout << "Number of inputs changeg to: " << mRMAudioDevice.getMaxInputNumberChannels() << "\n";
  }
  if (mRMAudioDevice.getMaxOutputNumberChannels() < dlyVars.OutChannels) {
    dlyVars.OutChannels = mRMAudioDevice.getMaxOutputNumberChannels();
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
  // Initialise Array´s
  for (int Ch = 0; Ch < dlyVars.inChannels; Ch++) {
    //ultimo.set(i, slider1.getValue());  // OJOOOOO
    dlyVars.DelaysArrayAct.set (Ch, 0);
    dlyVars.DelaysArrayAnt.set (Ch, 0);
    dlyVars.ampMaxInst.set (Ch, dlyVars.tresholdDetect);
    dlyVars.ampMaxGlob.set (Ch, dlyVars.tresholdDetect);
    dlyVars.ampProm.set (Ch, 0.0f);
    dlyVars.CorrSumIdx.set (Ch, 0.0f);
  }

  // Initialise Processor
  dlyVars.bufferSize = samplesPerBlock;
  dlyVars.FrecMuestreo = sampleRate;
  mProc.inicializar (&dlyVars);
  mProc.activarPistaParaAnalisis (1);
  mProc.activarPistaParaAnalisis (2);

  // Initialise Delay Line
  mRingBuffer.Allocate (dlyVars.inChannels, 65536);

  // Initialise GUI
  /*  OJO
    visu.actDatosInit();
     */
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

  // This is here to avoid people getting screaming feedback
  for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i){
    buffer.clear (i, 0, buffer.getNumSamples());
  }

  mRingBuffer.Store (&buffer, static_cast<uint32_t>(buffer.getNumSamples()), 0);

  if (dlyVars.activateCompensation) {
    for (int Ch = 0; Ch < dlyVars.inChannels; Ch++) {
      int dlyNuevo = dlyVars.DelaysArrayAct.getUnchecked (Ch);
      int dlyViejo = dlyVars.DelaysArrayAnt.getUnchecked (Ch);

      if (dlyNuevo > dlyViejo + 15 || dlyNuevo < dlyViejo - 15) {
        buffer.clear(Ch, 0, buffer.getNumSamples());
        mRingBuffer.FetchMovCrossFade (&buffer, static_cast<uint32_t>(buffer.getNumSamples()), dlyViejo, dlyNuevo, Ch, Ch, dlyVars.InterpNumSpls);

        dlyVars.DelaysArrayAnt.set (Ch, dlyNuevo);
      } else {
        mRingBuffer.Fetch (&buffer, static_cast<uint32_t>(buffer.getNumSamples()), dlyViejo, Ch, Ch);
      }
    }
  }
    mProc.AnalizarCanales();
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
