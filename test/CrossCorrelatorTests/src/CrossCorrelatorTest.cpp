#define UNIT_TESTING
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN

#include "doctest/doctest.h"

#include "DidiCompensate/core/DelayHistory.h"
#include "DidiCompensate/dsp/CrossCorrelator.h"
#include "Global.h"

using didi_compensate::dsp::CrossCorrelator;
namespace core = didi_compensate::core;

namespace {
using namespace cross_correlator_test;

void writeImpulseWithDelay(juce::AudioBuffer<float>& buffer, int globalOffset, int referenceSample, int delaySamples)
{
    buffer.clear();

    const auto referenceLocalSample = referenceSample - globalOffset;
    if(referenceLocalSample >= 0 && referenceLocalSample < buffer.getNumSamples()) {
        buffer.setSample(0, referenceLocalSample, 1.0f);
    }

    const auto targetSample = referenceSample + delaySamples;
    const auto targetLocalSample = targetSample - globalOffset;
    if(targetLocalSample >= 0 && targetLocalSample < buffer.getNumSamples()) {
        buffer.setSample(1, targetLocalSample, 1.0f);
    }
}

void initializeEstimator(CrossCorrelator& estimator,
                         core::DelayHistory& delayHistory,
                         std::atomic<float>& referenceChannel,
                         std::atomic<float>& threshold,
                         std::atomic<float>& minimumConfidence,
                         std::atomic<float>& reverbRobust,
                         int maximumDelaySamples = kMaxDelay,
                         int analysisWindowSamples = kWindowSize)
{
    estimator.initialize(kSampleRate);
    estimator.setDelayHistory(&delayHistory, maximumDelaySamples);
    estimator.setAnalysisSize(kBufferSize, analysisWindowSamples, kChannelCount);
    estimator.setParameters(&referenceChannel, &threshold, &minimumConfidence, &reverbRobust);
    estimator.clear();
    estimator.enableAnalysisForChannel(1);
}
} // namespace

TEST_CASE("CrossCorrelator configures GCC-PHAT analysis buffers")
{
    core::DelayHistory delayHistory;
    std::atomic<float> referenceChannel = 0.0f;
    std::atomic<float> threshold = 0.001f;
    std::atomic<float> minimumConfidence = 0.1f;
    std::atomic<float> reverbRobust = 0.0f;
    CrossCorrelator estimator;

    initializeEstimator(estimator, delayHistory, referenceChannel, threshold, minimumConfidence, reverbRobust);

    CHECK(estimator.analysisWindowSize == kWindowSize);
    CHECK(estimator.fftSize >= (2 * kWindowSize));
    CHECK(estimator.getActiveChannelsForAnalysis()->size() == kChannelCount);
    CHECK_FALSE(estimator.getActiveChannelsForAnalysis()->getUnchecked(0));
    CHECK(estimator.getActiveChannelsForAnalysis()->getUnchecked(1));
}

TEST_CASE("enableAnalysisForChannel / disableAnalysisForChannel toggles channel state")
{
    core::DelayHistory delayHistory;
    std::atomic<float> referenceChannel = 0.0f;
    std::atomic<float> threshold = 0.001f;
    std::atomic<float> minimumConfidence = 0.1f;
    std::atomic<float> reverbRobust = 0.0f;
    CrossCorrelator estimator;

    initializeEstimator(estimator, delayHistory, referenceChannel, threshold, minimumConfidence, reverbRobust);
    estimator.disableAnalysisForChannel(1);
    CHECK_FALSE(estimator.getActiveChannelsForAnalysis()->getUnchecked(1));

    estimator.enableAnalysisForChannel(1);
    CHECK(estimator.getActiveChannelsForAnalysis()->getUnchecked(1));
}

TEST_CASE("GCC-PHAT estimates a late target channel and delays the reference")
{
    constexpr int testDelay = 30;

    core::DelayHistory delayHistory;
    std::atomic<float> referenceChannel = 0.0f;
    std::atomic<float> threshold = 0.001f;
    std::atomic<float> minimumConfidence = 0.1f;
    std::atomic<float> reverbRobust = 0.0f;
    CrossCorrelator estimator;
    initializeEstimator(estimator, delayHistory, referenceChannel, threshold, minimumConfidence, reverbRobust);

    juce::AudioBuffer<float> block(kChannelCount, kBufferSize);
    const int impulseSample = 320;
    for(int globalOffset = 0; globalOffset < kWindowSize; globalOffset += kBufferSize) {
        writeImpulseWithDelay(block, globalOffset, impulseSample, testDelay);
        estimator.pushBuffer(&block);
    }

    float confidence = 0.0f;
    const auto lag = estimator.estimateLagForChannel(0, 1, &confidence);
    estimator.updateDelayHistory();

    CHECK(lag == doctest::Approx(static_cast<float>(testDelay)).epsilon(0.05f));
    CHECK(confidence > 0.9f);
    CHECK(delayHistory.targetDelaySamples[0] == doctest::Approx(static_cast<float>(testDelay)).epsilon(0.05f));
    CHECK(delayHistory.targetDelaySamples[1] == doctest::Approx(0.0f).epsilon(0.05f));
}

TEST_CASE("GCC-PHAT estimates an early target channel and delays that target")
{
    constexpr int testDelay = -24;

    core::DelayHistory delayHistory;
    std::atomic<float> referenceChannel = 0.0f;
    std::atomic<float> threshold = 0.001f;
    std::atomic<float> minimumConfidence = 0.1f;
    std::atomic<float> reverbRobust = 0.0f;
    CrossCorrelator estimator;
    initializeEstimator(estimator, delayHistory, referenceChannel, threshold, minimumConfidence, reverbRobust);

    juce::AudioBuffer<float> block(kChannelCount, kBufferSize);
    const int impulseSample = 320;
    for(int globalOffset = 0; globalOffset < kWindowSize; globalOffset += kBufferSize) {
        writeImpulseWithDelay(block, globalOffset, impulseSample, testDelay);
        estimator.pushBuffer(&block);
    }

    float confidence = 0.0f;
    const auto lag = estimator.estimateLagForChannel(0, 1, &confidence);
    estimator.updateDelayHistory();

    CHECK(lag == doctest::Approx(static_cast<float>(testDelay)).epsilon(0.05f));
    CHECK(confidence > 0.9f);
    CHECK(delayHistory.targetDelaySamples[0] == doctest::Approx(0.0f).epsilon(0.05f));
    CHECK(delayHistory.targetDelaySamples[1] == doctest::Approx(24.0f).epsilon(0.05f));
}

TEST_CASE("GCC-PHAT estimates a long impulse delay when the range allows it")
{
    constexpr int testDelay = 700;
    constexpr int longWindowSize = 4096;
    constexpr int longMaxDelay = 2048;

    core::DelayHistory delayHistory;
    std::atomic<float> referenceChannel = 0.0f;
    std::atomic<float> threshold = 0.001f;
    std::atomic<float> minimumConfidence = 0.1f;
    std::atomic<float> reverbRobust = 0.0f;
    CrossCorrelator estimator;
    initializeEstimator(estimator,
                        delayHistory,
                        referenceChannel,
                        threshold,
                        minimumConfidence,
                        reverbRobust,
                        longMaxDelay,
                        longWindowSize);

    juce::AudioBuffer<float> block(kChannelCount, kBufferSize);
    const int impulseSample = 1024;
    for(int globalOffset = 0; globalOffset < longWindowSize; globalOffset += kBufferSize) {
        writeImpulseWithDelay(block, globalOffset, impulseSample, testDelay);
        estimator.pushBuffer(&block);
    }

    float confidence = 0.0f;
    const auto lag = estimator.estimateLagForChannel(0, 1, &confidence);
    estimator.updateDelayHistory();

    CHECK(lag == doctest::Approx(static_cast<float>(testDelay)).epsilon(0.05f));
    CHECK(confidence > 0.9f);
    CHECK(delayHistory.targetDelaySamples[0] == doctest::Approx(static_cast<float>(testDelay)).epsilon(0.05f));
    CHECK(delayHistory.targetDelaySamples[1] == doctest::Approx(0.0f).epsilon(0.05f));
}

TEST_CASE("CrossCorrelator requires repeated confirmation before committing a large lag jump")
{
    core::DelayHistory delayHistory;
    std::atomic<float> referenceChannel = 0.0f;
    std::atomic<float> threshold = 0.001f;
    std::atomic<float> minimumConfidence = 0.1f;
    std::atomic<float> reverbRobust = 0.0f;
    CrossCorrelator estimator;
    initializeEstimator(estimator, delayHistory, referenceChannel, threshold, minimumConfidence, reverbRobust);

    constexpr int trackedChannel = 1;
    constexpr float previousLagSamples = 120.0f;

    juce::AudioBuffer<float> block(kChannelCount, kBufferSize);
    const int impulseSample = 320;
    for(int globalOffset = 0; globalOffset < kWindowSize; globalOffset += kBufferSize) {
        writeImpulseWithDelay(block, globalOffset, impulseSample, 0);
        estimator.pushBuffer(&block);
    }

    estimator.committedLagSamples.set(trackedChannel, previousLagSamples);
    estimator.lastConfidenceByChannel.set(trackedChannel, 0.9f);
    estimator.lastCoherenceByChannel.set(trackedChannel, 0.8f);
    estimator.trackedLagInitializedByChannel.set(trackedChannel, true);
    estimator.lastReferenceChannel = 0;
    estimator.lastRobustModeEnabled = false;

    for(int attempt = 0; attempt < 5; ++attempt) {
        estimator.updateDelayHistory();
        CHECK(estimator.committedLagSamples.getUnchecked(trackedChannel)
              == doctest::Approx(previousLagSamples).epsilon(0.05f));
        CHECK(delayHistory.targetDelaySamples[0] == doctest::Approx(previousLagSamples).epsilon(0.05f));
        CHECK(estimator.pendingRepeatCountByChannel.getUnchecked(trackedChannel) == attempt + 1);
    }

    estimator.updateDelayHistory();

    CHECK(estimator.committedLagSamples.getUnchecked(trackedChannel) == doctest::Approx(0.0f).epsilon(0.05f));
    CHECK(delayHistory.targetDelaySamples[0] == doctest::Approx(0.0f).epsilon(0.05f));
    CHECK(delayHistory.targetDelaySamples[1] == doctest::Approx(0.0f).epsilon(0.05f));
    CHECK(estimator.pendingRepeatCountByChannel.getUnchecked(trackedChannel) == 0);
}
