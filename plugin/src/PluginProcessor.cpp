#include "DidiCompensate/PluginProcessor.h"
#include "DidiCompensate/PluginEditor.h"

#include <juce_audio_processors/juce_audio_processors.h> // AudioProcessor, BusesProperties, etc.
#include <juce_audio_basics/juce_audio_basics.h>         // AudioBuffer, MidiBuffer
#include <juce_dsp/juce_dsp.h>                           // ProcessSpec
#include <juce_events/juce_events.h>                     // RuntimePermissions


namespace audio_plugin {
AudioPluginAudioProcessor::AudioPluginAudioProcessor()
    : AudioProcessor(
          BusesProperties()
#if !JucePlugin_IsMidiEffect
#if !JucePlugin_IsSynth
              .withInput("Input", juce::AudioChannelSet::stereo(), true)
#endif
              .withOutput("Output", juce::AudioChannelSet::stereo(), true)
#endif
      ) {
    dlyVars.tresholdDetect = 0.05f;
    dlyVars.trackRef = 0;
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
  return 1;  // NB: some hosts don't cope very well if you tell them there are 0
             // programs, so this should be at least 1, even if you're not
             // really implementing programs.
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
    int activeInputChannels = getTotalNumInputChannels();
    int activeOutputChannels = getTotalNumOutputChannels();
    auto maxInputChannels = getTotalNumInputChannels();

    // Vars Delayline
    dlyVars.InterpNumSpls = 500;
    bufferLength = samplesPerBlockExpected;
    dlyVars.inChannels = maxInputChannels;

    // Vars Xcorr
    XcorrWindow = 4096;
    maxDelayInSpl = 800;
    xCorr.inicializar(maxInputChannels, dlyVars.trackRef, XcorrWindow, maxDelayInSpl, bufferLength, &dlyVars );
    xCorr.activarPistaParaAnalisis(1);
    xCorr.activarPistaParaAnalisis(2);
    //xCorr.activarPistaParaAnalisis(3);
    //xCorr.activarPistaParaAnalisis(4);
    //xCorr.activarPistaParaAnalisis(5);
    //xCorr.activarPistaParaAnalisis(6);
    // --

    // Delay Line para interpolador

    // Spec´s for DelayLine
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = samplesPerBlockExpected;
    spec.numChannels = dlyVars.inChannels;

    mDelay.reset();
    mDelay.prepare(spec);
    // --

    // Initialise Array´s
    for (int Ch = 0; Ch < dlyVars.inChannels; Ch++)
    {
    //ultimo.set(i, slider1.getValue());  // OJOOOOO
        dlyVars.DelaysArrayAct.set(Ch, 0);
        dlyVars.DelaysArrayAnt.set(Ch, 0);
        dlyVars.ampMaxInst.set(Ch, dlyVars.tresholdDetect);
        dlyVars.ampMaxGlob.set(Ch, dlyVars.tresholdDetect);
        dlyVars.ampProm.set(Ch, 0.0f);
        dlyVars.CorrSumIdx.set(Ch, 0.0f);
    }

    //interpolation.setNumChannels(dlyVars.inChannels);
    mRingBuffer.Allocate(dlyVars.inChannels, 65536);
}

void AudioPluginAudioProcessor::releaseResources() {
  // When playback stops, you can use this as an opportunity to free up any
  // spare memory, etc.
}

bool AudioPluginAudioProcessor::isBusesLayoutSupported(
    const BusesLayout& layouts) const {
#if JucePlugin_IsMidiEffect
  juce::ignoreUnused(layouts);
  return true;
#else
  // This is the place where you check if the layout is supported.
  // In this template code we only support mono or stereo.
  // Some plugin hosts, such as certain GarageBand versions, will only
  // load plugins that support stereo bus layouts.
  if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono() &&
      layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
    return false;

  // This checks if the input layout matches the output layout
#if !JucePlugin_IsSynth
  if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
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

  for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i) {
    buffer.clear(i, 0, buffer.getNumSamples());
    }

    xCorr.pushBuffer(&buffer);
    mRingBuffer.Store(&buffer, buffer.getNumSamples(), 0);
    if (dlyVars.activateCompensation) {

    int safeChannels = std::min(dlyVars.inChannels, buffer.getNumChannels());

    for (int Ch = 0; Ch < safeChannels; ++Ch) {
        int dlyNuevo = dlyVars.DelaysArrayAct.getUnchecked(Ch);
        int dlyViejo = dlyVars.DelaysArrayAnt.getUnchecked(Ch);
        if (dlyNuevo > dlyViejo+15 || dlyNuevo < dlyViejo-15) {

            buffer.clear(Ch, 0, buffer.getNumSamples());

            mRingBuffer.FetchMov(&buffer, buffer.getNumSamples(), dlyViejo, dlyNuevo, Ch, Ch, dlyVars.InterpNumSpls);

            dlyVars.DelaysArrayAnt.set(Ch, dlyNuevo);
        }
        else {
            mRingBuffer.Fetch(&buffer, buffer.getNumSamples(), dlyViejo, Ch, Ch);
        }
    }
    }
    xCorr.AnalizarCanales();
}

bool AudioPluginAudioProcessor::hasEditor() const {
  return true;  // (change this to false if you choose to not supply an editor)
}

juce::AudioProcessorEditor* AudioPluginAudioProcessor::createEditor() {
    return new audio_plugin::AudioPluginAudioProcessorEditor(*this);
}

void AudioPluginAudioProcessor::getStateInformation(
    juce::MemoryBlock& destData) {
  // You should use this method to store your parameters in the memory block.
  // You could do that either as raw data, or use the XML or ValueTree classes
  // as intermediaries to make it easy to save and load complex data.
  juce::ignoreUnused(destData);
}

void AudioPluginAudioProcessor::setStateInformation(const void* data,
                                                    int sizeInBytes) {
  // You should use this method to restore your parameters from this memory
  // block, whose contents will have been created by the getStateInformation()
  // call.
  juce::ignoreUnused(data, sizeInBytes);
}
}  // namespace audio_plugin

// This creates new instances of the plugin.
// This function definition must be in the global namespace.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
  return new audio_plugin::AudioPluginAudioProcessor();
}

