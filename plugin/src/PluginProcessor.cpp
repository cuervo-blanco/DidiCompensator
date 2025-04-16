#include "DidiCompensate/PluginProcessor.h"
#include "DidiCompensate/PluginEditor.h"
#include "DidiCompensate/AdaptiveFilter/LMSFilter.h"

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
                         ),
      apvts(*this, nullptr, "Parameters", createParameterLayout()) {
    delayState.detectionThreshold = 0.05f;
    delayState.trackRef = 0;
}

AudioPluginAudioProcessor::~AudioPluginAudioProcessor() {
    ringBuffer.deallocate();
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

void AudioPluginAudioProcessor::changeProgramName(int index, const juce::String& newName) {
    juce::ignoreUnused(index, newName);
}

void AudioPluginAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    juce::ignoreUnused(sampleRate, samplesPerBlock);
    auto maxInputChannels = getTotalNumInputChannels();

    delayState.InterpNumSpls = 500;
    delayState.inChannels = maxInputChannels;
    bufferLength = samplesPerBlockExpected;

    XcorrWindow = 4096;
    maxDelayInSpl = 800;
    xCorr.initialize(maxInputChannels, delayState.trackRef, XcorrWindow, maxDelayInSpl, bufferLength, &delayState);
    xCorr.activarPistaParaAnalisis(1);
    xCorr.activarPistaParaAnalisis(2);

    for(int ch = 0; ch < delayState.inChannels; ch++) {
        delayState.DelaysArrayAct.set(ch, 0);
        delayState.DelaysArrayAnt.set(ch, 0);
        delayState.ampMaxInst.set(ch, delayState.detectionThreshold);
        delayState.ampMaxGlob.set(ch, delayState.detectionThreshold);
        delayState.ampProm.set(ch, 0.0f);
        delayState.CorrSumIdx.set(ch, 0.0f);
    }

    ringBuffer.allocate(delayState.inChannels, 65536);
    lmsFilter.prepare(sampleRate);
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

    // this is here to avoid screaming feedback
    for(auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i) {
        buffer.clear(i, 0, buffer.getNumSamples());
    }

    xCorr.pushBuffer(&buffer);
    ringBuffer.store(&buffer, static_cast<uint32_t>(buffer.getNumSamples()), 0);
    if(delayState.compensationEnabled) {
        int safeChannels = std::min(delayState.inChannels, buffer.getNumChannels());

        for(int ch = 0; ch < safeChannels; ++ch) {
            int dlyNuevo = delayState.DelaysArrayAct.getUnchecked(ch);
            int dlyViejo = delayState.DelaysArrayAnt.getUnchecked(ch);
            if(dlyNuevo > dlyViejo + 15 || dlyNuevo < dlyViejo - 15) {
                buffer.clear(ch, 0, buffer.getNumSamples());

                ringBuffer.fetchInterpolated(&buffer,
                                             static_cast<uint32_t>(buffer.getNumSamples()),
                                             dlyViejo,
                                             dlyNuevo,
                                             ch,
                                             ch,
                                             delayState.InterpNumSpls);

                delayState.DelaysArrayAnt.set(ch, dlyNuevo);
            } else {
                ringBuffer.fetch(&buffer, static_cast<uint32_t>(buffer.getNumSamples()), dlyViejo, ch, ch);
            }
        }
    }
    xCorr.analyzeChannels();
    lmsFilter.processBlock(buffer);
}

bool AudioPluginAudioProcessor::hasEditor() const {
    return true;
}

juce::AudioProcessorEditor* AudioPluginAudioProcessor::createEditor() {
    return new audio_plugin::AudioPluginAudioProcessorEditor(*this, delayState);
}

void AudioPluginAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    juce::ignoreUnused(destData);
}

void AudioPluginAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    juce::ignoreUnused(data, sizeInBytes);
}
juce::AudioProcessorValueTreeState::ParameterLayout AudioPluginAudioProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterBool>("compensationEnabled", "Compensation", false));

    return {params.begin(), params.end()};
}
} // namespace audio_plugin

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new audio_plugin::AudioPluginAudioProcessor();
}
