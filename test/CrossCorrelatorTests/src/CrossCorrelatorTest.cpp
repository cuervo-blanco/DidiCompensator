#include "../../support/DspAccess.h"
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN

#include "doctest/doctest.h"

#include "DidiCompensator/core/DelayHistory.h"
#include "DidiCompensator/dsp/CrossCorrelator.h"
#include "Global.h"

using CrossCorrelator = didi_compensator::testing::CorrelatorAccess;
namespace core = didi_compensator::core;

namespace {
using namespace cross_correlator_test;
constexpr float kAnalysisThresholdDb = -80.0f;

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
                         int maximumDelaySamples = kMaxDelay,
                         int analysisWindowSamples = kWindowSize)
{
    estimator.initialize(kSampleRate);
    estimator.prepare(analysisWindowSamples, kChannelCount);
    delayHistory.resize(kChannelCount);
    estimator.setMaximumDelay(maximumDelaySamples);
    estimator.setAnalysisSize(kBufferSize, analysisWindowSamples, kChannelCount);
    estimator.setConfiguration(juce::roundToInt(referenceChannel.load()), threshold.load(), minimumConfidence.load());
    estimator.clear();
    estimator.enableAnalysisForChannel(0);
    estimator.enableAnalysisForChannel(1);
}
void updateTargets(CrossCorrelator& estimator, core::DelayHistory& history, int maximumDelay = kMaxDelay)
{
    if(! estimator.analyze())
        return;
    std::array<didi_compensator::dsp::CrossCorrelator::ChannelAnalysisState, 2> states {
        estimator.getChannelAnalysisState(0), estimator.getChannelAnalysisState(1)};
    const auto targets = didi_compensator::processing::DelayPlanner::targets(states, maximumDelay);
    for(int i = 0; i < 2; ++i)
        history.targetDelaySamples.set(i, targets[static_cast<size_t>(i)]);
}
} // namespace

TEST_CASE("CrossCorrelator configures GCC-PHAT analysis buffers")
{
    core::DelayHistory delayHistory;
    std::atomic<float> referenceChannel = 0.0f;
    std::atomic<float> threshold = kAnalysisThresholdDb;
    std::atomic<float> minimumConfidence = 0.1f;
    CrossCorrelator estimator;

    initializeEstimator(estimator, delayHistory, referenceChannel, threshold, minimumConfidence);

    CHECK(estimator.analysisWindowSize == kWindowSize);
    CHECK(estimator.fftSize >= (2 * kWindowSize));
    CHECK(estimator.getActiveChannelsForAnalysis().size() == kChannelCount);
    CHECK(estimator.getActiveChannelsForAnalysis().getUnchecked(0));
    CHECK(estimator.getActiveChannelsForAnalysis().getUnchecked(1));
}

TEST_CASE("enableAnalysisForChannel / disableAnalysisForChannel toggles channel state")
{
    core::DelayHistory delayHistory;
    std::atomic<float> referenceChannel = 0.0f;
    std::atomic<float> threshold = kAnalysisThresholdDb;
    std::atomic<float> minimumConfidence = 0.1f;
    CrossCorrelator estimator;

    initializeEstimator(estimator, delayHistory, referenceChannel, threshold, minimumConfidence);
    estimator.disableAnalysisForChannel(1);
    CHECK_FALSE(estimator.getActiveChannelsForAnalysis().getUnchecked(1));

    estimator.enableAnalysisForChannel(1);
    CHECK(estimator.getActiveChannelsForAnalysis().getUnchecked(1));
}

TEST_CASE("GCC-PHAT estimates a late target channel and delays the reference")
{
    constexpr int testDelay = 30;
    constexpr int analysisMaximumDelay = testDelay == 700 ? 2048 : kMaxDelay;

    core::DelayHistory delayHistory;
    std::atomic<float> referenceChannel = 0.0f;
    std::atomic<float> threshold = kAnalysisThresholdDb;
    std::atomic<float> minimumConfidence = 0.1f;
    CrossCorrelator estimator;
    initializeEstimator(estimator, delayHistory, referenceChannel, threshold, minimumConfidence);

    juce::AudioBuffer<float> block(kChannelCount, kBufferSize);
    const int impulseSample = 320;
    for(int globalOffset = 0; globalOffset < kWindowSize; globalOffset += kBufferSize) {
        writeImpulseWithDelay(block, globalOffset, impulseSample, testDelay);
        estimator.pushBuffer(&block);
    }

    float confidence = 0.0f;
    const auto lag = estimator.estimateLagForChannel(0, 1, &confidence);
    updateTargets(estimator, delayHistory, analysisMaximumDelay);

    CHECK(lag == doctest::Approx(static_cast<float>(testDelay)).epsilon(0.05f));
    CHECK(confidence > 0.9f);
    CHECK(delayHistory.targetDelaySamples[0] == doctest::Approx(static_cast<float>(testDelay)).epsilon(0.05f));
    CHECK(delayHistory.targetDelaySamples[1] == doctest::Approx(0.0f).epsilon(0.05f));
}

TEST_CASE("GCC-PHAT estimates an early target channel and delays that target")
{
    constexpr int testDelay = -24;
    constexpr int analysisMaximumDelay = testDelay == 700 ? 2048 : kMaxDelay;

    core::DelayHistory delayHistory;
    std::atomic<float> referenceChannel = 0.0f;
    std::atomic<float> threshold = kAnalysisThresholdDb;
    std::atomic<float> minimumConfidence = 0.1f;
    CrossCorrelator estimator;
    initializeEstimator(estimator, delayHistory, referenceChannel, threshold, minimumConfidence);

    juce::AudioBuffer<float> block(kChannelCount, kBufferSize);
    const int impulseSample = 320;
    for(int globalOffset = 0; globalOffset < kWindowSize; globalOffset += kBufferSize) {
        writeImpulseWithDelay(block, globalOffset, impulseSample, testDelay);
        estimator.pushBuffer(&block);
    }

    float confidence = 0.0f;
    const auto lag = estimator.estimateLagForChannel(0, 1, &confidence);
    updateTargets(estimator, delayHistory, analysisMaximumDelay);

    CHECK(lag == doctest::Approx(static_cast<float>(testDelay)).epsilon(0.05f));
    CHECK(confidence > 0.9f);
    CHECK(delayHistory.targetDelaySamples[0] == doctest::Approx(0.0f).epsilon(0.05f));
    CHECK(delayHistory.targetDelaySamples[1] == doctest::Approx(24.0f).epsilon(0.05f));
}

TEST_CASE("GCC-PHAT estimates a long impulse delay when the range allows it")
{
    constexpr int testDelay = 700;
    constexpr int analysisMaximumDelay = testDelay == 700 ? 2048 : kMaxDelay;
    constexpr int longWindowSize = 4096;
    constexpr int longMaxDelay = 2048;

    core::DelayHistory delayHistory;
    std::atomic<float> referenceChannel = 0.0f;
    std::atomic<float> threshold = kAnalysisThresholdDb;
    std::atomic<float> minimumConfidence = 0.1f;
    CrossCorrelator estimator;
    initializeEstimator(
        estimator, delayHistory, referenceChannel, threshold, minimumConfidence, longMaxDelay, longWindowSize);

    juce::AudioBuffer<float> block(kChannelCount, kBufferSize);
    const int impulseSample = 1024;
    for(int globalOffset = 0; globalOffset < longWindowSize; globalOffset += kBufferSize) {
        writeImpulseWithDelay(block, globalOffset, impulseSample, testDelay);
        estimator.pushBuffer(&block);
    }

    float confidence = 0.0f;
    const auto lag = estimator.estimateLagForChannel(0, 1, &confidence);
    updateTargets(estimator, delayHistory, analysisMaximumDelay);

    CHECK(lag == doctest::Approx(static_cast<float>(testDelay)).epsilon(0.05f));
    CHECK(confidence > 0.9f);
    CHECK(delayHistory.targetDelaySamples[0] == doctest::Approx(static_cast<float>(testDelay)).epsilon(0.05f));
    CHECK(delayHistory.targetDelaySamples[1] == doctest::Approx(0.0f).epsilon(0.05f));
}

TEST_CASE("CrossCorrelator requires repeated confirmation before committing a large lag jump")
{
    core::DelayHistory delayHistory;
    std::atomic<float> referenceChannel = 0.0f;
    std::atomic<float> threshold = kAnalysisThresholdDb;
    std::atomic<float> minimumConfidence = 0.1f;
    CrossCorrelator estimator;
    initializeEstimator(estimator, delayHistory, referenceChannel, threshold, minimumConfidence);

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

    // Confirmation advances with elapsed audio, not calls with no new samples.
    estimator.analysisStepSeconds = 128.0 / 48000.0;
    const CrossCorrelator::LagEstimate candidate {
        .lagSamples = 0.0f, .confidence = 0.9f, .coherence = 0.8f, .valid = true};
    for(int attempt = 0; attempt < 5; ++attempt) {
        const auto held = estimator.stabilizeLagEstimate(trackedChannel, candidate);
        CHECK(held.lagSamples == doctest::Approx(previousLagSamples));
        CHECK(estimator.trackingMemoryByChannel[trackedChannel].observations() == attempt + 1);
    }
    const auto accepted = estimator.stabilizeLagEstimate(trackedChannel, candidate);
    CHECK(accepted.lagSamples == doctest::Approx(0.0f));
    CHECK(accepted.valid);
    CHECK(estimator.trackingMemoryByChannel[trackedChannel].observations() == 0);
}

TEST_CASE("interrupted proposals and reacquisition cannot bypass tracking confirmation")
{
    for(int mode = 0; mode < 5; ++mode)
        for(int interruption = 0; interruption < 4; ++interruption) {
            CrossCorrelator estimator;
            estimator.initialize(48000);
            estimator.prepare(1024, 2);
            estimator.setAnalysisSize(128, 1024, 2);
            const auto response = didi_compensator::dsp::trackingResponseFromIndex(mode);
            estimator.setConfiguration(0, -80, 0.1f, response);
            juce::AudioBuffer<float> audio(2, 1024);
            audio.clear();
            audio.setSample(0, 500, 1);
            audio.setSample(1, 500, 1);
            estimator.pushBuffer(&audio);
            estimator.committedLagSamples.set(1, 120);
            estimator.lastConfidenceByChannel.set(1, 0.9f);
            estimator.trackedLagInitializedByChannel.set(1, true);
            estimator.reacquiringByChannel.set(1, true);
            estimator.analysisStepSeconds = 128.0 / 48000.0;
            const auto required = didi_compensator::dsp::trackingProfile(response).confirmationSeconds;
            const int attempts = std::max(2, static_cast<int>(std::ceil(required / estimator.analysisStepSeconds)));
            const CrossCorrelator::LagEstimate candidate {0, 0.9f, 0.9f, true, false};
            for(int n = 0; n < attempts - 1; ++n)
                CHECK(estimator.stabilizeLagEstimate(1, candidate).lagSamples == doctest::Approx(120));
            audio.clear();
            estimator.pushBuffer(&audio);
            switch(interruption) {
                case 0:
                    (void) estimator.stabilizeLagEstimate(1, {});
                    break;
                case 1:
                    (void) estimator.stabilizeLagEstimate(1, {120, 0.5f, 0.5f, true, true});
                    break;
                case 2:
                    (void) estimator.stabilizeLagEstimate(1, {120, 0.9f, 0.9f, true, false});
                    break;
                case 3:
                    estimator.invalidateTracking();
                    break;
            }
            CHECK(estimator.trackingMemoryByChannel[1].observations() == 0);
            CHECK(estimator.committedLagSamples[1] == doctest::Approx(120));
            audio.setSample(0, 500, 1);
            audio.setSample(1, 500, 1);
            estimator.pushBuffer(&audio);
            for(int n = 0; n < attempts - 1; ++n)
                CHECK(estimator.stabilizeLagEstimate(1, candidate).lagSamples == doctest::Approx(120));
            CHECK(estimator.stabilizeLagEstimate(1, candidate).lagSamples == doctest::Approx(0));
        }
}

TEST_CASE("an equally convincing periodic alias does not replace established timing")
{
    for(int mode = 0; mode < 5; ++mode) {
        CrossCorrelator estimator;
        estimator.prepare(4096, 2);
        estimator.setAnalysisSize(128, 4096, 2);
        estimator.setConfiguration(0, -80, 0, didi_compensator::dsp::trackingResponseFromIndex(mode));
        juce::AudioBuffer<float> audio(2, 4096);
        for(int n = 0; n < 4096; ++n) {
            const auto value = static_cast<float>(std::sin(juce::MathConstants<double>::twoPi * (n % 343) / 343));
            audio.setSample(0, n, value);
            audio.setSample(1, n, value);
        }
        estimator.pushBuffer(&audio);
        estimator.committedLagSamples.set(1, 343);
        estimator.trackedLagInitializedByChannel.set(1, true);
        for(int attempt = 0; attempt < 200; ++attempt)
            CHECK(estimator.stabilizeLagEstimate(1, {0, 0.9f, 1, true, false}).lagSamples == doctest::Approx(343));
    }
}

TEST_CASE("fresh waveform evidence can confirm a pending delay when peak contrast becomes ambiguous")
{
    CrossCorrelator estimator;
    estimator.prepare(1024, 2);
    estimator.setAnalysisSize(128, 1024, 2);
    estimator.setConfiguration(0, -80, 0.5f);
    juce::AudioBuffer<float> audio(2, 1024);
    audio.clear();
    audio.setSample(0, 500, 1);
    audio.setSample(1, 500, 1);
    estimator.pushBuffer(&audio);
    estimator.committedLagSamples.set(1, 120);
    estimator.trackedLagInitializedByChannel.set(1, true);
    estimator.analysisStepSeconds = 128.0 / 48000.0;
    CHECK(estimator.stabilizeLagEstimate(1, {0, 0.8f, 1, true, false}).lagSamples == doctest::Approx(120));
    for(int n = 0; n < 4; ++n) {
        estimator.pushBuffer(&audio);
        CHECK(estimator.stabilizeLagEstimate(1, {}).lagSamples == doctest::Approx(120));
    }
    estimator.pushBuffer(&audio);
    const auto accepted = estimator.stabilizeLagEstimate(1, {});
    CHECK(accepted.lagSamples == doctest::Approx(0));
    CHECK(accepted.confidence == doctest::Approx(0.8));
    CHECK_FALSE(accepted.held);
}

TEST_CASE("changing tracking speed discards pending evidence but retains known delay")
{
    CrossCorrelator estimator;
    estimator.prepare(1024, 2);
    estimator.setAnalysisSize(128, 1024, 2);
    estimator.committedLagSamples.set(1, 120);
    estimator.trackedLagInitializedByChannel.set(1, true);
    CHECK_FALSE(estimator.trackingMemoryByChannel[1].confirm(0, 0.01, 0.5, 10));
    estimator.setConfiguration(0, -80, 0.1f, didi_compensator::dsp::TrackingResponse::slow);
    CHECK(estimator.trackingMemoryByChannel[1].observations() == 0);
    CHECK(estimator.getChannelAnalysisState(1).trackedLagSamples == doctest::Approx(120));
}

TEST_CASE("held lag reports real coherence instead of manufacturing a perfect measurement")
{
    CrossCorrelator estimator;
    estimator.prepare(1024, 2);
    estimator.setAnalysisSize(128, 1024, 2);
    estimator.setConfiguration(0, -80.0f, 0.1f);
    estimator.committedLagSamples.set(1, 42.0f);
    estimator.lastConfidenceByChannel.set(1, 0.6f);
    estimator.lastCoherenceByChannel.set(1, 0.4f);
    estimator.trackedLagInitializedByChannel.set(1, true);
    const auto held = estimator.stabilizeLagEstimate(1, {});
    CHECK(held.valid);
    CHECK(held.held);
    CHECK(held.lagSamples == doctest::Approx(42.0f));
    CHECK(held.coherence > 0.3f);
    CHECK(held.coherence <= 0.4f);
}

TEST_CASE("a repeated strong peak without a waveform match cannot erase known timing")
{
    CrossCorrelator estimator;
    estimator.prepare(1024, 2);
    estimator.setAnalysisSize(128, 1024, 2);
    estimator.setConfiguration(0, -80, 0);
    juce::AudioBuffer<float> audio(2, 1024);
    juce::Random random(917);
    for(int ch = 0; ch < 2; ++ch)
        for(int n = 0; n < 1024; ++n)
            audio.setSample(ch, n, random.nextFloat() - 0.5f);
    estimator.pushBuffer(&audio);
    estimator.committedLagSamples.set(1, 120);
    estimator.lastConfidenceByChannel.set(1, 0.6f);
    estimator.trackedLagInitializedByChannel.set(1, true);
    estimator.analysisStepSeconds = 128.0 / 48000.0;
    const CrossCorrelator::LagEstimate misleading {0.0f, 0.65f, 0.5f, true, false};
    for(int attempt = 0; attempt < 20; ++attempt) {
        const auto result = estimator.stabilizeLagEstimate(1, misleading);
        CHECK(result.lagSamples == doctest::Approx(120));
        CHECK(result.held);
        CHECK(estimator.trackingMemoryByChannel[1].observations() == 0);
    }
}
