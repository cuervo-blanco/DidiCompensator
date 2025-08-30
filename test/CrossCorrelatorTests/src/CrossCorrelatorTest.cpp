#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#define UNIT_TESTING

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include <DidiCompensate/PluginProcessor.h>
#include "DidiCompensate/dsp/CrossCorrelator.h"
#include "DidiCompensate/core/DelayHistory.h"

using audio_plugin::dsp::CrossCorrelator;
namespace core = audio_plugin::core;

static constexpr double sampleRate = 48000.0;
static constexpr int bufferSize = 256;
static constexpr int windowSize = 1024;
static constexpr int maxDelay = 128;
static constexpr int channelCount = 2;

static void generateSineWithDelay(juce::AudioBuffer<float>& buf, int globalOffset, int delaySamples)
{
    const double freq = 440.0;
    const double twoPiOverSR = juce::MathConstants<double>::twoPi * freq / sampleRate;

    for(int i = 0; i < buf.getNumSamples(); ++i) {
        const int n = globalOffset + i;
        const float s = std::sin(twoPiOverSR * n);
        buf.setSample(0, i, s);

        const int m = n - delaySamples;
        const float delayedSample = m >= 0 ? std::sin(twoPiOverSR * m) : 0.0f;
        buf.setSample(1, i, delayedSample);
    }
}

static void initializeDelayHistory(core::DelayHistory& delayHistory, int inputChannels)
{
    delayHistory.currentDelayValues.resize(inputChannels);
    for(int ch = 0; ch < inputChannels; ch++) {
        delayHistory.currentDelayValues.set(ch, 0);
    }
}

static void initializeDeltaSamples(CrossCorrelator& xcorr, int inputChannels)
{
    xcorr.amplitudeStats.averageAmplitude.resize(inputChannels);
    xcorr.amplitudeStats.instantMaxAmplitude.resize(inputChannels);
    xcorr.amplitudeStats.maxGlobalAmplitude.resize(inputChannels);
    xcorr.results.deltaSamples.resize(inputChannels);
    xcorr.correlationSumIndices.resize(inputChannels);
    for(int ch = 0; ch < inputChannels; ch++) {
        xcorr.results.deltaSamples.set(ch, 0);
        xcorr.amplitudeStats.averageAmplitude.set(ch, 0.0f);
        xcorr.amplitudeStats.instantMaxAmplitude.set(ch, 0.0f);
        xcorr.amplitudeStats.maxGlobalAmplitude.set(ch, 0.0f);
        xcorr.correlationSumIndices.set(ch, 0.0f);
    }
}

TEST_CASE("CrossCorrelator initialises its internal state")
{
    core::DelayHistory dh;
    CrossCorrelator xcorr;
    const std::atomic<float> threshold = 0.5f;

    xcorr.setDelay(&dh, maxDelay);
    xcorr.setSize(bufferSize, windowSize, channelCount);
    xcorr.setParameters(0, &threshold);
    xcorr.makeAnalysisBandPassCoeff(sampleRate);
    xcorr.clear();

    CHECK_EQ(xcorr.minDelay, maxDelay);
    CHECK_EQ(xcorr.results.channelsEnabledForAnalysis.size(), channelCount);
    for(int ch = 0; ch < channelCount; ++ch) {
        CHECK_FALSE(xcorr.results.channelsEnabledForAnalysis[ch]);
    }
}

TEST_CASE("enableAnalysisForChannel / disableAnalysisForChannel")
{
    core::DelayHistory dh;
    CrossCorrelator xcorr;
    const std::atomic<float> threshold = 0.5f;

    xcorr.setDelay(&dh, maxDelay);
    xcorr.setSize(bufferSize, windowSize, channelCount);
    xcorr.setParameters(0, &threshold);
    xcorr.makeAnalysisBandPassCoeff(sampleRate);
    xcorr.clear();

    xcorr.enableAnalysisForChannel(1);
    CHECK(xcorr.results.channelsEnabledForAnalysis[1]);

    xcorr.disableAnalysisForChannel(1);
    CHECK_FALSE(xcorr.results.channelsEnabledForAnalysis[1]);
}

TEST_CASE("normalize brings peak to ±1.0")
{
    juce::AudioBuffer<float> b(1, 8);
    // ramp 0.0 … 7.0
    for(int i = 0; i < 8; ++i) {
        b.setSample(0, i, (float) i);
    }

    CrossCorrelator tmp;
    tmp.normalize(&b);

    float max = 0.f;
    for(int i = 0; i < 8; ++i) {
        max = std::max(max, std::abs(b.getSample(0, i)));
    }

    CHECK(max == doctest::Approx(1.0f));
}

TEST_CASE("computeCrossCorrelatorVector findh the correct peak lag")
{
    constexpr int testDelay = 30;

    audio_plugin::AudioPluginAudioProcessor plugin;
    auto samplesPerBlock = 512;
    plugin.prepareToPlay(48000.0, samplesPerBlock);

    core::DelayHistory dh = plugin.delayHistory;
    CrossCorrelator xcorr;
    const std::atomic<float> threshold = 0.5f;

    initializeDelayHistory(dh, 2);
    initializeDeltaSamples(xcorr, 2);

    xcorr.setDelay(&dh, maxDelay);
    xcorr.setSize(bufferSize, windowSize, channelCount);
    xcorr.setParameters(0, &threshold);
    xcorr.makeAnalysisBandPassCoeff(sampleRate);
    xcorr.clear();

    xcorr.enableAnalysisForChannel(1);

    juce::AudioBuffer<float> block(channelCount, bufferSize);

    int globalSample = 0;
    const int totalSamples = windowSize + bufferSize;
    while(globalSample < totalSamples) {
        generateSineWithDelay(block, globalSample, testDelay);
        xcorr.pushBuffer(&block);
        globalSample += bufferSize;
    }

    xcorr.analyzeChannels(); // will internally call computeCrossCorrelatorVector()

    CHECK(dh.currentDelayValues[1] == doctest::Approx(testDelay).epsilon(1.0)); // allow ±1 sample
}

TEST_CASE("estimateSubSampleDelay gives zero offset for symmetrical parabola")
{
    std::vector<float> corr {1.0f, 4.0f, 9.0f, 16.0f, 9.0f, 4.0f, 1.0f};
    const int peakIndex = 3;
    const int maxDelay = 10;

    CrossCorrelator dummy;
    float refined = dummy.estimateSubSampleDelay(corr, peakIndex, maxDelay);

    const float expected = (float) (peakIndex - maxDelay);
    CHECK(refined == doctest::Approx(expected).epsilon(1e-5f));
}

TEST_CASE("getDeltaPeaks and getMaxPeak produce correct metrics")
{
    std::vector<float> in {0.0f, 5.0f, 10.0f, 3.0f, 8.0f};
    std::vector<int> idx {2, 4, 1};

    CrossCorrelator helper;
    CHECK(helper.getMaxPeak(in, idx) == doctest::Approx(10.0f));
    CHECK(helper.getDeltaPeaks(in, idx) == doctest::Approx((10.0f - 8.0f) * 100.0f / 10.0f));
}
