#define UNIT_TESTING
#include <doctest/doctest.h>
#include <DidiCompensate/PluginProcessor.h>

namespace {
using namespace audio_plugin::core;
const auto EPS = 0.01f;

void fillBuffer(juce::AudioBuffer<float>& buffer)
{
    for(int ch = 0; ch < buffer.getNumChannels(); ++ch) {
        for(int i = 0; i < buffer.getNumSamples(); ++i) {
            buffer.setSample(ch, i, static_cast<float>(i));
        }
    }
}

TEST_CASE("constructor sets up threshold and reference track")
{
    audio_plugin::AudioPluginAudioProcessor plugin;
    auto detectionThreshold = plugin.detectionThreshold->load(std::memory_order_relaxed);
    auto referenceTrack = plugin.referenceTrack->load();
    CHECK(detectionThreshold == doctest::Approx(0.05f).epsilon(EPS));
    CHECK(referenceTrack == doctest::Approx(0).epsilon(EPS));
}

TEST_CASE("prepareToPlay initializes correlation settings, buffer and delayLine")
{
    audio_plugin::AudioPluginAudioProcessor plugin;
    auto samplesPerBlock = 512;
    plugin.prepareToPlay(48000.0, samplesPerBlock);

    auto& xcorr = plugin.xcorr;
    auto& amplitudeStats = plugin.xcorr.amplitudeStats;
    auto delayHistory = plugin.delayHistory;
    auto* activeChannels = xcorr.getActiveChannelsForAnalysis();
    auto totalNumInputChannels = plugin.getTotalNumInputChannels();

    CHECK(plugin.correlationWindowSize == 1024);
    CHECK(plugin.bufferLength == samplesPerBlock);
    CHECK(plugin.samplesPerBlockExpected == samplesPerBlock);
    CHECK(plugin.maxDelayInSpl == 480);
    CHECK(plugin.numInterpolationSamples == 96);
    CHECK(plugin.inChannels == totalNumInputChannels);

    auto detectionThreshold = plugin.detectionThreshold->load(std::memory_order_relaxed);
    for(int ch = 0; ch < 2; ch++) {
        bool isActive = activeChannels->getReference(ch + 1);
        CHECK(isActive);
        CHECK(delayHistory.currentDelayValues[ch] == 0);
        CHECK(plugin.previousDelayValues[ch] == 0);
        CHECK(amplitudeStats.instantMaxAmplitude[ch] == doctest::Approx(detectionThreshold).epsilon(EPS));
        CHECK(amplitudeStats.maxGlobalAmplitude[ch] == doctest::Approx(detectionThreshold).epsilon(EPS));
        CHECK(amplitudeStats.averageAmplitude[ch] == doctest::Approx(0.0f).epsilon(EPS));
        CHECK(xcorr.correlationSumIndices[ch] == doctest::Approx(0.0f).epsilon(EPS));
    }

    auto expectedDelay =
        juce::nextPowerOfTwo(plugin.maxDelayInSpl + (2 * samplesPerBlock) + plugin.numInterpolationSamples);
    CHECK(plugin.ringBuffer.internalBuffer.getNumSamples() == expectedDelay);
    CHECK(plugin.ringBuffer.internalBuffer.getNumChannels() == totalNumInputChannels);
}

TEST_CASE("processBlock clears extra output channels")
{
    audio_plugin::AudioPluginAudioProcessor plugin;

    const int inputChannels = 1;
    const int outputChannels = 2;
    const int samplesPerBlock = 128;
    const auto sampleRate = 48000.0;

    plugin.setPlayConfigDetails(inputChannels, outputChannels, sampleRate, samplesPerBlock);
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    juce::AudioBuffer<float> buffer;
    buffer.setSize(outputChannels, samplesPerBlock);
    fillBuffer(buffer);

    juce::MidiBuffer midi;
    plugin.processBlock(buffer, midi);

    CHECK(buffer.getSample(1, 20) == doctest::Approx(20.0f).epsilon(EPS));
}

TEST_CASE("processBlock writes to ringBuffer and xcorr")
{
    audio_plugin::AudioPluginAudioProcessor plugin;

    const int channels = 2;
    const int samplesPerBlock = 128;
    const auto sampleRate = 48000.0;

    plugin.setPlayConfigDetails(channels, channels, sampleRate, samplesPerBlock);
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    juce::AudioBuffer<float> buffer;
    buffer.setSize(channels, samplesPerBlock);
    fillBuffer(buffer);

    juce::MidiBuffer midi;
    plugin.processBlock(buffer, midi);

    CHECK(plugin.xcorr.analysisBuffer.dataBuffer.getNumChannels() == channels);
    CHECK(plugin.xcorr.analysisBuffer.dataBuffer.getNumSamples() >= 10);
    CHECK(plugin.xcorr.analysisBuffer.dataBuffer.getSample(0, 10) == doctest::Approx(10.0f));
}
} //namespace
