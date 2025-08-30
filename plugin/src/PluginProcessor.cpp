#include "DidiCompensate/PluginProcessor.h"
#include "DidiCompensate/PluginEditor.h"
#include "DidiCompensate/core/Utils.h"
#include "DidiCompensate/core/ChannelFormat.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_events/juce_events.h>

namespace audio_plugin {
AudioPluginAudioProcessor::AudioPluginAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "Parameters", createParameterLayout()),
      detectionThreshold(apvts.getRawParameterValue("detectionThreshold")),
      referenceTrack(apvts.getRawParameterValue("referenceTrack"))
{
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
    auto maxInputChannels = getTotalNumInputChannels();
    const auto refTrack = static_cast<int>(referenceTrack->load(std::memory_order_relaxed));

    const double targetMs = 2.0;
    int interp = (int) std::round(sampleRate * (targetMs / 1000.0));
    interp = juce::jlimit(16, 256, interp);
    numInterpolationSamples = interp;

    inChannels = maxInputChannels;

    samplesPerBlockExpected = samplesPerBlock > 0 ? samplesPerBlock : getBlockSize();
    if(samplesPerBlockExpected <= 0) {
        samplesPerBlockExpected = 512;
    }
    bufferLength = juce::nextPowerOfTwo(samplesPerBlockExpected);

    correlationWindowSize = 1024;

    xcorr.setDelay(&delayHistory, maxDelayInSpl);
    xcorr.setSize(bufferLength, correlationWindowSize, maxInputChannels);
    xcorr.setParameters(refTrack, detectionThreshold);
    xcorr.makeAnalysisBandPassCoeff(sampleRate);

    xcorr.clear();

    xcorr.enableAnalysisForChannel(1);
    xcorr.enableAnalysisForChannel(2);

    for(int ch = 0; ch < 2; ch++) {
        delayHistory.currentDelayValues.set(ch, 0);
        delayHistory.previousDelayValues.set(ch, 0);
    }

    const auto block = (uint32_t) samplesPerBlock;
    const auto maxDelay = (uint32_t) maxDelayInSpl;
    const auto interpTail = (uint32_t) numInterpolationSamples;
    const auto guard = block;

    const auto need = maxDelay + block + guard + interpTail;
    uint32_t ringBufferSize = 0;
    if(core::isPow2(block)) {
        ringBufferSize = core::chooseRingSize_pow2Blocks(need, block);
    } else {
        ringBufferSize = core::nextPowerOfTwo(need);
    }
    ringBufferSize = core::nextPowerOfTwo(ringBufferSize);

    ringBuffer.allocate(inChannels, ringBufferSize);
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
    int safeChannels = std::min(inChannels, buffer.getNumChannels());

    const auto refCh = static_cast<int>(referenceTrack->load(std::memory_order_relaxed));
    for(int ch = 0; ch < safeChannels; ++ch) {
        if(ch == refCh) {
            continue;
        }
        int dlyNuevo = delayHistory.currentDelayValues.getUnchecked(ch);
        int dlyViejo = delayHistory.previousDelayValues.getUnchecked(ch);
        if(dlyNuevo > dlyViejo + 15 || dlyNuevo < dlyViejo - 15) {
            buffer.clear(ch, 0, buffer.getNumSamples());

            ringBuffer.fetchInterpolated(
                &buffer, ch, ch, buffer.getNumSamples(), dlyViejo, dlyNuevo, numInterpolationSamples);

            delayHistory.previousDelayValues.set(ch, dlyNuevo);
        } else {
            ringBuffer.fetch(&buffer, ch, ch, buffer.getNumSamples(), dlyViejo);
            ringBuffer.fetch(&buffer, ch, ch, buffer.getNumSamples(), dlyViejo);
        }
        xcorr.analyzeChannel(ch);
    }

    xcorr.applyCrossCorrelation();

    lmsFilter.processBlock(buffer);
}

bool AudioPluginAudioProcessor::hasEditor() const
{
    return true;
}

juce::AudioProcessorEditor* AudioPluginAudioProcessor::createEditor()
{
    return new audio_plugin::AudioPluginAudioProcessorEditor(*this);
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
    params.push_back(std::make_unique<juce::AudioParameterInt>("referenceTrack", "Reference Track", 0, 7, 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "detectionThreshold", "Detection Threshold", juce::NormalisableRange<float>(-80.0f, 10.0f, 0.01f), 0.05f));

    return {params.begin(), params.end()};
}
} // namespace audio_plugin

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new audio_plugin::AudioPluginAudioProcessor();
}
