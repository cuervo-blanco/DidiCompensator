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
    CHECK(plugin.delayState.detectionThreshold == doctest::Approx(0.05f).epsilon(0.01));
    CHECK(plugin.delayState.referenceTrack == doctest::Approx(0).epsilon(EPS));
}

TEST_CASE("prepareToPlay initializes correlation settings, buffer and delayLine")
{
    audio_plugin::AudioPluginAudioProcessor plugin;
    auto samplesPerBlock = 512;
    plugin.prepareToPlay(48000.0, samplesPerBlock);

    auto& xcorr = plugin.xcorr;
    auto delayState = plugin.delayState;
    auto* activeChannels = xcorr.getActiveChannelsForAnalysis();
    auto totalNumInputChannels = plugin.getTotalNumInputChannels();

    CHECK(plugin.correlationWindowSize == 4096);
    CHECK(plugin.bufferLength == samplesPerBlock);
    CHECK(plugin.samplesPerBlockExpected == samplesPerBlock);
    CHECK(plugin.maxDelayInSpl == 800);

    CHECK(delayState.numInterpolationSamples == 500);
    CHECK(delayState.inChannels == totalNumInputChannels);
    for(int ch = 0; ch < totalNumInputChannels; ch++) {
        bool isActive = activeChannels->getReference(ch + 1);
        CHECK(isActive);
        CHECK(delayState.currentDelayValues[ch] == 0);
        CHECK(delayState.previousDelayValues[ch] == 0);
        CHECK(delayState.instantMaxAmplitude[ch] == doctest::Approx(delayState.detectionThreshold).epsilon(EPS));
        CHECK(delayState.maxGlobalAmplitude[ch] == doctest::Approx(delayState.detectionThreshold).epsilon(EPS));
        CHECK(delayState.averageAmplitude[ch] == doctest::Approx(0.0f).epsilon(EPS));
        CHECK(delayState.correlationSumIndices[ch] == doctest::Approx(0.0f).epsilon(EPS));
    }

    auto expectedDelay =
        juce::nextPowerOfTwo(plugin.maxDelayInSpl + (2 * samplesPerBlock) + delayState.numInterpolationSamples);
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

    CHECK(plugin.xcorr.delayBuffer.dataBuffer.getNumChannels() == channels);
    CHECK(plugin.xcorr.delayBuffer.dataBuffer.getNumSamples() >= 10);
    CHECK(plugin.xcorr.delayBuffer.dataBuffer.getSample(0, 10) == doctest::Approx(10.0f));
}
} //namespace
