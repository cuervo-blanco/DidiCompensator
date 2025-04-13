#include "DidiCompensate/PluginProcessor.h"
#include "DidiCompensate/PluginEditor.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_events/juce_events.h>

namespace audio_plugin {
AudioPluginAudioProcessor::AudioPluginAudioProcessor()
    : AudioProcessor(BusesProperties()
#if ! JucePlugin_IsMidiEffect
    #if ! JucePlugin_IsSynth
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
    return 1; // NB: some hosts don't cope very well if you tell them there are 0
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

void AudioPluginAudioProcessor::changeProgramName(int index, const juce::String& newName) {
    juce::ignoreUnused(index, newName);
}

void AudioPluginAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    juce::ignoreUnused(sampleRate, samplesPerBlock);
    auto maxInputChannels = getTotalNumInputChannels();

    dlyVars.InterpNumSpls = 500;
    bufferLength = samplesPerBlockExpected;
    dlyVars.inChannels = maxInputChannels;

    XcorrWindow = 4096;
    maxDelayInSpl = 800;
    xCorr.inicializar(maxInputChannels, dlyVars.trackRef, XcorrWindow, maxDelayInSpl, bufferLength, &dlyVars);
    xCorr.activarPistaParaAnalisis(1);
    xCorr.activarPistaParaAnalisis(2);

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = static_cast<uint32_t>(samplesPerBlockExpected);
    spec.numChannels = static_cast<uint32_t>(dlyVars.inChannels);

    mDelay.reset();
    mDelay.prepare(spec);

    for(int ch = 0; ch < dlyVars.inChannels; ch++) {
        dlyVars.DelaysArrayAct.set(ch, 0);
        dlyVars.DelaysArrayAnt.set(ch, 0);
        dlyVars.ampMaxInst.set(ch, dlyVars.tresholdDetect);
        dlyVars.ampMaxGlob.set(ch, dlyVars.tresholdDetect);
        dlyVars.ampProm.set(ch, 0.0f);
        dlyVars.CorrSumIdx.set(ch, 0.0f);
    }

    mRingBuffer.Allocate(dlyVars.inChannels, 65536);
}

void AudioPluginAudioProcessor::releaseResources() {}

bool AudioPluginAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
#if JucePlugin_IsMidiEffect
    juce::ignoreUnused(layouts);
    return true;
#else
    if(layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
       && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) {
        return false;
    }

    #if ! JucePlugin_IsSynth
    if(layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet()) {
        return false;
    }
    #endif

    return true;
#endif
}

void AudioPluginAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ignoreUnused(midiMessages);

    juce::ScopedNoDenormals noDenormals;
    auto totalNumInputChannels = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();

    for(auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i) {
        buffer.clear(i, 0, buffer.getNumSamples());
    }

    xCorr.pushBuffer(&buffer);
    mRingBuffer.Store(&buffer, static_cast<uint32_t>(buffer.getNumSamples()), 0);
    if(dlyVars.activateCompensation) {
        int safeChannels = std::min(dlyVars.inChannels, buffer.getNumChannels());

        for(int ch = 0; ch < safeChannels; ++ch) {
            int dlyNuevo = dlyVars.DelaysArrayAct.getUnchecked(ch);
            int dlyViejo = dlyVars.DelaysArrayAnt.getUnchecked(ch);
            if(dlyNuevo > dlyViejo + 15 || dlyNuevo < dlyViejo - 15) {
                buffer.clear(ch, 0, buffer.getNumSamples());

                mRingBuffer.FetchMov(&buffer,
                                     static_cast<uint32_t>(buffer.getNumSamples()),
                                     dlyViejo,
                                     dlyNuevo,
                                     ch,
                                     ch,
                                     dlyVars.InterpNumSpls);

                dlyVars.DelaysArrayAnt.set(ch, dlyNuevo);
            } else {
                mRingBuffer.Fetch(&buffer, static_cast<uint32_t>(buffer.getNumSamples()), dlyViejo, ch, ch);
            }
        }
    }
    xCorr.AnalizarCanales();
}

bool AudioPluginAudioProcessor::hasEditor() const {
    return true;
}

juce::AudioProcessorEditor* AudioPluginAudioProcessor::createEditor() {
    return new audio_plugin::AudioPluginAudioProcessorEditor(*this, dlyVars);
}

void AudioPluginAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    juce::ignoreUnused(destData);
}

void AudioPluginAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    juce::ignoreUnused(data, sizeInBytes);
}
} // namespace audio_plugin

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new audio_plugin::AudioPluginAudioProcessor();
}
