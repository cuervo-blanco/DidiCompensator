#pragma once

#include "DeviceManager.h"
#include "RingBuffer.h"
#include "DelayProcessor/DelayProcessor.h"
#include "Settings.h"
#include "Utilities/FrameConfig.h"
#include "AdaptiveFilter/LMSFilter.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include <atomic>
#include <array>

namespace audio_plugin {
class Settings;
}

namespace audio_plugin {

class AudioPluginAudioProcessor : public juce::AudioProcessor {
public:
    AudioPluginAudioProcessor();
    ~AudioPluginAudioProcessor() override;

    static constexpr int START_OFFSET = 0;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;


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

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    virtual audio_settings::Settings& getSettings();
    RingBuffer& getRingBuffer();
    std::shared_ptr<juce::AudioDeviceManager> getDeviceManager();
    AudioDeviceHandler& getAudioDeviceHandler();
    DelayProcessor& getDelayProcessor();

    float inputLevel(size_t channel) const { return inputLevels.at(channel).load(); }
    float outputLevel(size_t channel) const { return outputLevels.at(channel).load(); }

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioPluginAudioProcessor)

    std::array<std::atomic<float>, 2> inputLevels { std::atomic<float>{0.0f}, std::atomic<float>{0.0f} };
    std::array<std::atomic<float>, 2> outputLevels { std::atomic<float>{0.0f}, std::atomic<float>{0.0f} };

    void processDelayCompensation(juce::AudioBuffer<float>& buffer);
    void processChannelCompensation(juce::AudioBuffer<float>& buffer, int channel);
    std::pair<int64_t, int64_t> getChannelDelays(int ch);
    bool shouldApplyCrossFade(int64_t oldDelay, int64_t newDelay);

    void applyCrossFade(SampleFrame frameSample1, SampleFrame frameSample2, juce::AudioBuffer<float>& buffer);
    void applyStandardRead(SampleFrame frameSample1, SampleFrame frameSample2, juce::AudioBuffer<float>& buffer);

    std::shared_ptr<juce::AudioDeviceManager> deviceManager;
    RingBuffer ringBuffer;
    AudioDeviceHandler audioDeviceHandler;
    audio_settings::Settings didiSettings;
    LMSFilter lmsFilter;

    DelayProcessor delayProcessor;
    static constexpr int DELAY_ADJUSTMENT_THRESHOLD = 15;
};
} // namespace audio_plugin
