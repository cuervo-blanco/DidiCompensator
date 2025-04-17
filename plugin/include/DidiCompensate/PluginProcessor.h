#pragma once

#include "PluginEditor.h"
#include "Core/DelayState.h"
#include "Core/RingBuffer.h"
#include "DSP/XCorr.h"
#include "DSP/LMSFilter.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_events/juce_events.h>

namespace audio_plugin {

class AudioPluginAudioProcessor : public juce::AudioProcessor {
public:
    AudioPluginAudioProcessor();
    ~AudioPluginAudioProcessor() override;

    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    bool hasEditor() const override;
    juce::AudioProcessorEditor* createEditor() override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

#ifdef UNIT_TESTING
public:
#else
private:
#endif
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    core::DelayState delayState;
    core::RingBuffer ringBuffer;
    dsp::XCorr xCorr;
    dsp::LMSFilter lmsFilter;

    int samplesPerBlockExpected = 512;
    int bufferLength = 512;
    int maxDelayInSpl = 800;
    int correlationWindowSize = 4096;

    struct BufferWrapper {
        juce::AudioBuffer<float>* buffer = nullptr;
    } bufferToFill;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioPluginAudioProcessor)
};

} // namespace audio_plugin
