#include "DidiCompensate/PluginProcessor.h"
#include "DidiCompensate/PluginEditor.h"
#include "DidiCompensate/core/Utils.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_events/juce_events.h>

namespace audio_plugin {
AudioPluginAudioProcessor::AudioPluginAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "Parameters", createParameterLayout())
{
    delayState.detectionThreshold = 0.05f;
    delayState.referenceTrack = 0;
}

AudioPluginAudioProcessor::~AudioPluginAudioProcessor()
{
    ringBuffer.deallocate();
}

const juce::String AudioPluginAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool AudioPluginAudioProcessor::acceptsMidi() const
{
#if JucePlugin_WantsMidiInput
    return true;
#else
    return false;
#endif
}

bool AudioPluginAudioProcessor::producesMidi() const
{
#if JucePlugin_ProducesMidiOutput
    return true;
#else
    return false;
#endif
}

bool AudioPluginAudioProcessor::isMidiEffect() const
{
#if JucePlugin_IsMidiEffect
    return true;
#else
    return false;
#endif
}

double AudioPluginAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int AudioPluginAudioProcessor::getNumPrograms()
{
    return 1;
}

int AudioPluginAudioProcessor::getCurrentProgram()
{
    return 0;
}

void AudioPluginAudioProcessor::setCurrentProgram(int index)
{
    juce::ignoreUnused(index);
}

const juce::String AudioPluginAudioProcessor::getProgramName(int index)
{
    juce::ignoreUnused(index);
    return {};
}

void AudioPluginAudioProcessor::changeProgramName(int index, const juce::String& newName)
{
    juce::ignoreUnused(index, newName);
}

void AudioPluginAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused(sampleRate, samplesPerBlock);
    auto maxInputChannels = getTotalNumInputChannels();

    delayState.numInterpolationSamples = 500;
    delayState.inChannels = maxInputChannels;
    delayState.sampleRate = sampleRate;
    bufferLength = samplesPerBlockExpected;

    correlationWindowSize = 4096;
    maxDelayInSpl = 800;
    xcorr.initialize(
        maxInputChannels, delayState.referenceTrack, correlationWindowSize, maxDelayInSpl, bufferLength, &delayState);
    xcorr.enableAnalysisForChannel(1);
    xcorr.enableAnalysisForChannel(2);

    for(int ch = 0; ch < delayState.inChannels; ch++) {
        delayState.currentDelayValues.set(ch, 0);
        delayState.previousDelayValues.set(ch, 0);
        delayState.instantMaxAmplitude.set(ch, delayState.detectionThreshold);
        delayState.maxGlobalAmplitude.set(ch, delayState.detectionThreshold);
        delayState.averageAmplitude.set(ch, 0.0f);
        delayState.correlationSumIndices.set(ch, 0.0f);
    }

    const uint32_t block = (uint32_t) samplesPerBlock;
    const uint32_t maxDelay = (uint32_t) maxDelayInSpl;
    const uint32_t interpTail = (uint32_t) delayState.numInterpolationSamples;
    const uint32_t guard = block;

    const uint32_t need = maxDelay + block + guard + interpTail;
    uint32_t ringBufferSize = 0;
    if(core::isPow2(block)) {
        ringBufferSize = core::chooseRingSize_pow2Blocks(need, block);
    } else {
        ringBufferSize = core::nextPowerOfTwo(need);
    }
    ringBufferSize = core::nextPowerOfTwo(ringBufferSize);

    ringBuffer.allocate(delayState.inChannels, ringBufferSize);
    lmsFilter.prepare(sampleRate);
}

void AudioPluginAudioProcessor::releaseResources() {}

bool AudioPluginAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
#if JucePlugin_IsMidiEffect
    juce::ignoreUnused(layouts);
    return true;
#else
    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
           && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();

    #if ! JucePlugin_IsSynth
    if(layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet()) {
        return false;
    }
    #endif

    return true;

#endif
}

void AudioPluginAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused(midiMessages);

    juce::ScopedNoDenormals noDenormals;
    auto totalNumInputChannels = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();

    // this is here to avoid screaming feedback
    for(auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i) {
        buffer.clear(i, 0, buffer.getNumSamples());
    }

    xcorr.pushBuffer(&buffer);
    ringBuffer.store(&buffer, 0);
    int safeChannels = std::min(delayState.inChannels, buffer.getNumChannels());

    const int refCh = delayState.referenceTrack;
    for(int ch = 0; ch < safeChannels; ++ch) {
        if(ch == refCh) {
            continue;
        }
        int dlyNuevo = delayState.currentDelayValues.getUnchecked(ch);
        int dlyViejo = delayState.previousDelayValues.getUnchecked(ch);
        if(dlyNuevo > dlyViejo + 15 || dlyNuevo < dlyViejo - 15) {
            buffer.clear(ch, 0, buffer.getNumSamples());

            ringBuffer.fetchInterpolated(&buffer,
                                         static_cast<uint32_t>(buffer.getNumSamples()),
                                         dlyViejo,
                                         dlyNuevo,
                                         ch,
                                         ch,
                                         delayState.numInterpolationSamples);

            delayState.previousDelayValues.set(ch, dlyNuevo);
        } else {
            ringBuffer.fetch(&buffer, static_cast<uint32_t>(buffer.getNumSamples()), dlyViejo, ch, ch);
        }
    }

    xcorr.analyzeChannels();

    lmsFilter.processBlock(buffer);
}

bool AudioPluginAudioProcessor::hasEditor() const
{
    return true;
}

juce::AudioProcessorEditor* AudioPluginAudioProcessor::createEditor()
{
    return new audio_plugin::AudioPluginAudioProcessorEditor(*this, delayState);
}

void AudioPluginAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    juce::ignoreUnused(destData);
}

void AudioPluginAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    juce::ignoreUnused(data, sizeInBytes);
}
juce::AudioProcessorValueTreeState::ParameterLayout AudioPluginAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterBool>("compensationEnabled", "Compensation", false));

    return {params.begin(), params.end()};
}
} // namespace audio_plugin

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new audio_plugin::AudioPluginAudioProcessor();
}
