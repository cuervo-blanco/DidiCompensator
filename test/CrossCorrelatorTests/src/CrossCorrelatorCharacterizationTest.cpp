// Characterization tests: these pin what CrossCorrelator does today so that its
// reset and hold paths can be refactored safely. They describe current behaviour,
// not necessarily desired behaviour. A failure means behaviour changed; decide
// whether that was intended rather than updating the expected value automatically.
#include "../../support/DspAccess.h"

#include "doctest/doctest.h"

#include "DidiCompensator/dsp/CrossCorrelator.h"
#include "Global.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <limits>
#include <vector>

using CrossCorrelator = didi_compensator::testing::CorrelatorAccess;
using didi_compensator::dsp::TrackingResponse;

namespace {
using namespace cross_correlator_test;

constexpr float kThresholdDb = -80.0f;
constexpr float kMinimumConfidence = 0.1f;
constexpr double kOneDecayStep = 128.0 / 48000.0;

auto approx(double value) -> doctest::Approx
{
    return doctest::Approx(value).epsilon(1.0e-5);
}

// Hash-based noise is reproducible at any sample position, so a delayed path is
// an exact copy of the reference and no history has to be stored.
auto noiseAt(int64_t position, uint32_t seed) -> float
{
    auto x = static_cast<uint32_t>(position) * 2654435761u + seed * 40503u + 1u;
    x ^= x >> 16;
    x *= 0x85ebca6bu;
    x ^= x >> 13;
    x *= 0xc2b2ae35u;
    x ^= x >> 16;
    return static_cast<float>(x) / 4294967295.0f - 0.5f;
}

struct Path {
    float noise {1.0f};
    int delay {0};
    float tone {0.0f};
    float uncorrelated {0.0f};
    float echo {0.0f};
    int echoDelay {0};
    uint32_t seed {1};
};

const Path silent {.noise = 0.0f};

auto sampleOf(const Path& path, int64_t position, int channel) -> float
{
    const auto delayed = position - path.delay;
    auto value = path.noise * noiseAt(delayed, path.seed);
    if(path.tone != 0.0f)
        value += path.tone
                 * static_cast<float>(std::sin(juce::MathConstants<double>::twoPi
                                               * static_cast<double>(((delayed % 64) + 64) % 64) / 64.0));
    if(path.echo != 0.0f)
        value += path.echo * noiseAt(position - path.echoDelay, path.seed);
    if(path.uncorrelated != 0.0f)
        value += path.uncorrelated * noiseAt(position, 1000u + static_cast<uint32_t>(channel));
    return value;
}

class Feed
{
public:
    void push(CrossCorrelator& estimator, const std::vector<Path>& paths, int samples, int blockSize = kBufferSize)
    {
        juce::AudioBuffer<float> block(static_cast<int>(paths.size()), blockSize);
        for(int remaining = samples; remaining > 0;) {
            const auto count = std::min(remaining, blockSize);
            block.setSize(static_cast<int>(paths.size()), count, false, false, true);
            for(int channel = 0; channel < block.getNumChannels(); ++channel)
                for(int sample = 0; sample < count; ++sample)
                    block.setSample(
                        channel, sample, sampleOf(paths[static_cast<size_t>(channel)], position + sample, channel));
            estimator.pushBuffer(&block);
            position += count;
            remaining -= count;
        }
    }

private:
    int64_t position {10000};
};

void configure(CrossCorrelator& estimator,
               int channels,
               float minimumConfidence = kMinimumConfidence,
               TrackingResponse response = TrackingResponse::fast,
               double sampleRate = kSampleRate)
{
    estimator.initialize(sampleRate);
    estimator.prepare(kWindowSize, channels);
    estimator.setMaximumDelay(kMaxDelay);
    estimator.setAnalysisSize(kBufferSize, kWindowSize, channels);
    estimator.setConfiguration(0, kThresholdDb, minimumConfidence, response);
    for(int channel = 0; channel < channels; ++channel)
        estimator.enableAnalysisForChannel(channel);
}

// Establishes real tracking state through analyze() rather than assigning it.
void lock(CrossCorrelator& estimator, Feed& feed, const std::vector<Path>& paths)
{
    feed.push(estimator, paths, kWindowSize);
    REQUIRE(estimator.analyze());
    for(int round = 0; round < 2; ++round) {
        feed.push(estimator, paths, kBufferSize);
        REQUIRE(estimator.analyze());
    }
    for(size_t channel = 1; channel < paths.size(); ++channel) {
        const auto state = estimator.getChannelAnalysisState(static_cast<int>(channel));
        REQUIRE(state.estimateAccepted);
        REQUIRE_FALSE(state.estimateHeld);
        REQUIRE(state.confidence > 0.0f);
        REQUIRE(state.coherence > 0.0f);
        REQUIRE(state.trackedLagSamples == approx(paths[channel].delay));
        REQUIRE(estimator.path(static_cast<int>(channel)).trackedLagInitialized);
    }
}

// Places one channel in a known tracked state over primed, silent analysis audio.
void seedTrack(CrossCorrelator& estimator, float lag, float confidence, float coherence, double step = kOneDecayStep)
{
    estimator.path(1).committedLagSamples = lag;
    estimator.path(1).confidence = confidence;
    estimator.path(1).coherence = coherence;
    estimator.path(1).trackedLagInitialized = true;
    estimator.path(1).reacquiring = false;
    estimator.lastReferenceChannel = 0;
    estimator.analysisStepSeconds = step;
}

void addPendingProposal(CrossCorrelator& estimator, int channel, float proposal)
{
    auto& memory = estimator.path(channel).trackingMemory;
    (void) memory.confirm(proposal, 0.001, 1.0, 10.0f, 0.5f);
    REQUIRE(memory.observations() == 1);
}

auto pendingObservations(CrossCorrelator& estimator, int channel) -> int
{
    return estimator.path(channel).trackingMemory.observations();
}

auto hasCoherenceHistory(const CrossCorrelator& estimator) -> bool
{
    for(const auto& curve : estimator.smoothedReferenceAutoPowerByChannel)
        for(const auto value : curve)
            if(value != 0.0f)
                return true;
    for(const auto& curve : estimator.smoothedTargetAutoPowerByChannel)
        for(const auto value : curve)
            if(value != 0.0f)
                return true;
    for(const auto& curve : estimator.smoothedCrossPowerByChannel)
        for(const auto& value : curve)
            if(value != std::complex<float> {})
                return true;
    return false;
}

void checkHoldsPrevious(const CrossCorrelator::LagEstimate& estimate, float lag, double confidence, double coherence)
{
    CHECK(estimate.valid);
    CHECK(estimate.held);
    CHECK(estimate.lagSamples == approx(lag));
    CHECK(estimate.confidence == approx(confidence));
    CHECK(estimate.coherence == approx(coherence));
}

void checkFreshEstimate(const CrossCorrelator::LagEstimate& estimate, float lag, double confidence, double coherence)
{
    CHECK(estimate.valid);
    CHECK_FALSE(estimate.held);
    CHECK(estimate.lagSamples == approx(lag));
    CHECK(estimate.confidence == approx(confidence));
    CHECK(estimate.coherence == approx(coherence));
}
} // namespace

TEST_SUITE("characterization: resets")
{
    TEST_CASE("clear() withdraws all per-channel state, deactivates channels and empties the buffer")
    {
        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 2, kMinimumConfidence, TrackingResponse::slow);
        lock(estimator, feed, {Path {}, Path {.delay = 40}});
        addPendingProposal(estimator, 1, 90.0f);
        estimator.path(1).reacquiring = true;
        estimator.analysisStepSeconds = 0.125;
        feed.push(estimator, {Path {}, Path {.delay = 40}}, 64);
        REQUIRE(estimator.samplesSinceAnalysis > 0);
        REQUIRE(hasCoherenceHistory(estimator));
        REQUIRE(estimator.lastReferenceChannel == 0);
        REQUIRE(estimator.isAnalysisPrimed());

        estimator.clear();

        for(int channel = 0; channel < 2; ++channel) {
            CAPTURE(channel);
            const auto state = estimator.getChannelAnalysisState(channel);
            CHECK_FALSE(state.analysisEnabled);
            CHECK(state.trackedLagSamples == 0.0f);
            CHECK(state.confidence == 0.0f);
            CHECK(state.coherence == 0.0f);
            CHECK(state.rms == 0.0f);
            CHECK(state.polarityCorrelation == 0.0f);
            CHECK_FALSE(state.signalPresent);
            CHECK_FALSE(state.estimateAccepted);
            CHECK_FALSE(state.estimateHeld);
            CHECK_FALSE(state.potentialPolarityInversion);
            CHECK_FALSE(estimator.path(channel).trackedLagInitialized);
            CHECK_FALSE(estimator.path(channel).reacquiring);
            CHECK(estimator.path(channel).samplesSinceEstimate == 0);
            CHECK(pendingObservations(estimator, channel) == 0);
        }
        CHECK_FALSE(hasCoherenceHistory(estimator));
        CHECK_FALSE(estimator.isAnalysisPrimed());
        CHECK(estimator.samplesSinceAnalysis == 0);
        CHECK(estimator.nextAnalysisChannel == 0);
        CHECK(estimator.estimatesLastAnalysis == 0);
        CHECK(estimator.lastReferenceChannel == -1);

        // Configuration and the last elapsed-time step survive clear().
        CHECK(CrossCorrelator::response(estimator) == TrackingResponse::slow);
        CHECK(estimator.analysisStepSeconds == approx(0.125));
    }

    TEST_CASE("setAnalysisSize() performs a full clear, including deactivating channels")
    {
        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 2);
        lock(estimator, feed, {Path {}, Path {.delay = 40}});

        estimator.setAnalysisSize(kBufferSize, kWindowSize, 2);

        const auto state = estimator.getChannelAnalysisState(1);
        CHECK_FALSE(state.analysisEnabled);
        CHECK(state.trackedLagSamples == 0.0f);
        CHECK_FALSE(estimator.path(1).trackedLagInitialized);
        CHECK_FALSE(estimator.isAnalysisPrimed());
        CHECK_FALSE(hasCoherenceHistory(estimator));
        CHECK(estimator.lastReferenceChannel == -1);
    }

    TEST_CASE("invalidateTracking() withdraws confidence but retains timing, levels and polarity")
    {
        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 2);
        const std::vector<Path> inverted {Path {}, Path {.noise = -1.0f, .delay = 40}};
        lock(estimator, feed, inverted);
        addPendingProposal(estimator, 1, 90.0f);
        feed.push(estimator, inverted, 64);

        const auto before = estimator.getChannelAnalysisState(1);
        REQUIRE(before.potentialPolarityInversion);
        REQUIRE(before.polarityCorrelation < -0.9f);
        REQUIRE(before.rms > 0.0f);
        const auto sinceAnalysis = estimator.samplesSinceAnalysis;
        const auto sinceEstimate = estimator.path(1).samplesSinceEstimate;
        REQUIRE(sinceAnalysis == 64);
        REQUIRE(hasCoherenceHistory(estimator));

        estimator.invalidateTracking();

        for(int channel = 0; channel < 2; ++channel) {
            CAPTURE(channel);
            const auto state = estimator.getChannelAnalysisState(channel);
            CHECK(state.confidence == 0.0f);
            CHECK(state.coherence == 0.0f);
            CHECK_FALSE(state.estimateAccepted);
            CHECK_FALSE(state.estimateHeld);
            CHECK(state.analysisEnabled);
            CHECK(pendingObservations(estimator, channel) == 0);
            // The reference is flagged too, until the next analyze() restores it.
            CHECK(estimator.path(channel).reacquiring);
        }

        const auto after = estimator.getChannelAnalysisState(1);
        CHECK(after.trackedLagSamples == approx(40.0f));
        CHECK(estimator.path(1).trackedLagInitialized);
        CHECK(after.rms == approx(before.rms));
        CHECK(after.signalPresent);
        CHECK(after.polarityCorrelation == approx(before.polarityCorrelation));
        CHECK(after.potentialPolarityInversion);
        CHECK(estimator.samplesSinceAnalysis == sinceAnalysis);
        CHECK(estimator.path(1).samplesSinceEstimate == sinceEstimate);
        CHECK(hasCoherenceHistory(estimator));
        CHECK(estimator.isAnalysisPrimed());
        CHECK(estimator.lastReferenceChannel == 0);
    }

    TEST_CASE("the next matching estimate after invalidateTracking() ends reacquisition immediately")
    {
        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 2);
        const std::vector<Path> paths {Path {}, Path {.delay = 40}};
        lock(estimator, feed, paths);
        estimator.invalidateTracking();

        feed.push(estimator, paths, kBufferSize);
        REQUIRE(estimator.analyze());

        const auto reference = estimator.getChannelAnalysisState(0);
        CHECK(reference.confidence == 1.0f);
        CHECK(reference.coherence == 1.0f);
        CHECK(reference.estimateAccepted);
        CHECK_FALSE(estimator.path(0).reacquiring);

        const auto target = estimator.getChannelAnalysisState(1);
        CHECK(target.estimateAccepted);
        CHECK_FALSE(target.estimateHeld);
        CHECK(target.trackedLagSamples == approx(40.0f));
        CHECK_FALSE(estimator.path(1).reacquiring);
    }

    TEST_CASE("a reference change resets tracking of every channel before silence can retain it")
    {
        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 3);
        lock(estimator, feed, {Path {}, Path {.delay = 20}, Path {.delay = 50}});
        addPendingProposal(estimator, 2, 90.0f);
        REQUIRE(hasCoherenceHistory(estimator));

        estimator.setConfiguration(1, kThresholdDb, kMinimumConfidence);
        // Configuration alone resets nothing; analyze() notices the change.
        CHECK(estimator.getChannelAnalysisState(2).trackedLagSamples == approx(50.0f));
        CHECK(estimator.lastReferenceChannel == 0);

        feed.push(estimator, {silent, silent, silent}, kWindowSize);
        REQUIRE(estimator.analyze());

        CHECK(estimator.lastReferenceChannel == 1);
        CHECK_FALSE(hasCoherenceHistory(estimator));

        const auto reference = estimator.getChannelAnalysisState(1);
        CHECK(reference.trackedLagSamples == 0.0f);
        CHECK(reference.confidence == 1.0f);
        CHECK(reference.coherence == 1.0f);
        CHECK(reference.polarityCorrelation == 1.0f);
        CHECK_FALSE(reference.estimateAccepted); // Follows signal presence, and there is none.
        CHECK_FALSE(reference.estimateHeld);
        CHECK_FALSE(estimator.path(1).trackedLagInitialized);
        CHECK_FALSE(estimator.path(1).reacquiring);

        // Silence alone would keep this lag; the reference change discarded it first.
        const auto measured = estimator.getChannelAnalysisState(2);
        CHECK(measured.trackedLagSamples == 0.0f);
        CHECK(measured.confidence == 0.0f);
        CHECK_FALSE(estimator.path(2).trackedLagInitialized);
        CHECK(estimator.path(2).reacquiring);
        CHECK(pendingObservations(estimator, 2) == 0);
    }

    TEST_CASE("a reference change admits the next estimates without jump confirmation")
    {
        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 3);
        const std::vector<Path> paths {Path {}, Path {.delay = 20}, Path {.delay = 50}};
        lock(estimator, feed, paths);

        estimator.setConfiguration(1, kThresholdDb, kMinimumConfidence);
        feed.push(estimator, paths, kBufferSize);
        REQUIRE(estimator.analyze());

        const auto first = estimator.getChannelAnalysisState(0);
        const auto second = estimator.getChannelAnalysisState(2);
        CHECK(first.trackedLagSamples == approx(-20.0f));
        CHECK(second.trackedLagSamples == approx(30.0f));
        CHECK(first.estimateAccepted);
        CHECK(second.estimateAccepted);
        CHECK_FALSE(first.estimateHeld);
        CHECK_FALSE(second.estimateHeld);
        // One frame of restarted smoothing makes every bin perfectly coherent.
        CHECK(second.coherence == doctest::Approx(1.0f).epsilon(1.0e-3));
    }

    TEST_CASE("disabling the configured reference is a reference change to the first active channel")
    {
        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 3);
        lock(estimator, feed, {Path {}, Path {.delay = 20}, Path {.delay = 50}});

        estimator.disableAnalysisForChannel(0);
        feed.push(estimator, {silent, silent, silent}, kWindowSize);
        REQUIRE(estimator.analyze());

        CHECK(estimator.lastReferenceChannel == 1);
        CHECK_FALSE(hasCoherenceHistory(estimator));
        CHECK(estimator.getChannelAnalysisState(1).confidence == 1.0f);
        CHECK(estimator.getChannelAnalysisState(2).trackedLagSamples == 0.0f);

        const auto disabled = estimator.getChannelAnalysisState(0);
        CHECK(disabled.confidence == 0.0f);
        CHECK(disabled.coherence == 0.0f);
        CHECK(disabled.polarityCorrelation == 0.0f);
        CHECK_FALSE(disabled.analysisEnabled);
        CHECK_FALSE(estimator.path(0).reacquiring);
    }

    TEST_CASE("analysis with every channel disabled zeroes tracking but keeps reference and coherence history")
    {
        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 2);
        const std::vector<Path> paths {Path {}, Path {.delay = 40}};
        lock(estimator, feed, paths);
        addPendingProposal(estimator, 1, 90.0f);
        estimator.path(1).reacquiring = true;

        estimator.disableAnalysisForChannel(0);
        estimator.disableAnalysisForChannel(1);
        feed.push(estimator, paths, kBufferSize);
        CHECK(estimator.analyze());

        for(int channel = 0; channel < 2; ++channel) {
            CAPTURE(channel);
            const auto state = estimator.getChannelAnalysisState(channel);
            CHECK(state.trackedLagSamples == 0.0f);
            CHECK(state.confidence == 0.0f); // Including the reference.
            CHECK(state.coherence == 0.0f);
            CHECK(state.polarityCorrelation == 0.0f);
            CHECK_FALSE(state.estimateAccepted);
            CHECK_FALSE(state.estimateHeld);
            CHECK_FALSE(state.potentialPolarityInversion);
            CHECK_FALSE(estimator.path(channel).trackedLagInitialized);
            CHECK_FALSE(estimator.path(channel).reacquiring);
            CHECK(pendingObservations(estimator, channel) == 0);
            // Levels are still measured for disabled channels.
            CHECK(state.rms > 0.0f);
            CHECK(state.signalPresent);
        }
        CHECK(estimator.estimatesLastAnalysis == 0);
        CHECK(estimator.lastReferenceChannel == 0);
        CHECK(hasCoherenceHistory(estimator));
        // Elapsed time keeps counting, as it does for one disabled channel.
        CHECK(estimator.path(1).samplesSinceEstimate == kBufferSize);
    }

    TEST_CASE("a disabled measured channel forgets its timing, unlike a silent one")
    {
        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 2);
        const std::vector<Path> paths {Path {}, Path {.delay = 40}};
        lock(estimator, feed, paths);
        addPendingProposal(estimator, 1, 90.0f);

        estimator.disableAnalysisForChannel(1);
        feed.push(estimator, paths, kBufferSize);
        REQUIRE(estimator.analyze());

        const auto disabled = estimator.getChannelAnalysisState(1);
        CHECK(disabled.trackedLagSamples == 0.0f);
        CHECK(disabled.confidence == 0.0f);
        CHECK(disabled.coherence == 0.0f);
        CHECK(disabled.polarityCorrelation == 0.0f);
        CHECK_FALSE(disabled.estimateAccepted);
        CHECK_FALSE(disabled.estimateHeld);
        CHECK_FALSE(estimator.path(1).trackedLagInitialized);
        CHECK_FALSE(estimator.path(1).reacquiring);
        CHECK(pendingObservations(estimator, 1) == 0);
        CHECK(disabled.rms > 0.0f);
        CHECK(disabled.signalPresent);

        const auto reference = estimator.getChannelAnalysisState(0);
        CHECK(reference.confidence == 1.0f);
        CHECK(reference.estimateAccepted);

        // Coherence history and the elapsed-time counter are not reset by disabling.
        CHECK(hasCoherenceHistory(estimator));
        CHECK(estimator.path(1).samplesSinceEstimate == kBufferSize);
    }

    TEST_CASE("silence keeps timing and withdraws lock indicators until a fresh estimate")
    {
        const std::vector<Path> active {Path {}, Path {.delay = 40}};
        std::vector<Path> quiet;
        auto referenceSignal = false;
        auto targetSignal = false;
        SUBCASE("both channels silent")
        {
            quiet = {silent, silent};
        }
        SUBCASE("only the target silent")
        {
            quiet = {Path {}, silent};
            referenceSignal = true;
        }
        SUBCASE("only the reference silent")
        {
            quiet = {silent, Path {.delay = 40}};
            targetSignal = true;
        }

        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 2);
        lock(estimator, feed, active);
        addPendingProposal(estimator, 1, 90.0f);

        feed.push(estimator, quiet, kWindowSize);
        REQUIRE(estimator.analyze());

        const auto state = estimator.getChannelAnalysisState(1);
        CHECK(state.trackedLagSamples == approx(40.0f));
        CHECK(estimator.path(1).trackedLagInitialized);
        CHECK(estimator.path(1).reacquiring);
        CHECK(state.confidence == 0.0f);
        CHECK(state.coherence == 0.0f);
        CHECK(state.polarityCorrelation == 0.0f);
        CHECK_FALSE(state.estimateAccepted);
        CHECK_FALSE(state.estimateHeld);
        CHECK_FALSE(state.potentialPolarityInversion);
        CHECK(state.signalPresent == targetSignal);
        CHECK((state.rms > 0.0f) == targetSignal); // The level is still published.
        CHECK(pendingObservations(estimator, 1) == 0);

        const auto reference = estimator.getChannelAnalysisState(0);
        CHECK(reference.signalPresent == referenceSignal);
        CHECK(reference.estimateAccepted == referenceSignal);
        CHECK(reference.confidence == 1.0f);
        CHECK((reference.rms > 0.0f) == referenceSignal);
        CHECK_FALSE(reference.potentialPolarityInversion);

        // No estimate ran, but its elapsed time was consumed.
        CHECK(estimator.estimatesLastAnalysis == 0);
        CHECK(estimator.path(1).samplesSinceEstimate == 0);
        CHECK(estimator.analysisStepSeconds == approx(kWindowSize / kSampleRate));
        CHECK(hasCoherenceHistory(estimator));
    }

    TEST_CASE("reacquisition ends on a matching return, and only a non-held estimate ends it")
    {
        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 2);
        lock(estimator, feed, {Path {}, Path {.delay = 40}});
        feed.push(estimator, {silent, silent}, kWindowSize);
        REQUIRE(estimator.analyze());
        REQUIRE(estimator.path(1).reacquiring);

        SUBCASE("audio returns at the retained delay")
        {
            const std::vector<Path> same {Path {}, Path {.delay = 40}};
            feed.push(estimator, same, kWindowSize);
            REQUIRE(estimator.analyze());
            const auto state = estimator.getChannelAnalysisState(1);
            CHECK_FALSE(state.estimateHeld);
            CHECK(state.estimateAccepted);
            CHECK(state.trackedLagSamples == approx(40.0f));
            CHECK_FALSE(estimator.path(1).reacquiring);
        }
        SUBCASE("audio returns at a different delay")
        {
            const std::vector<Path> moved {Path {}, Path {.delay = 80}};
            feed.push(estimator, moved, kWindowSize);
            REQUIRE(estimator.analyze());

            // Confidence was withdrawn by silence, so the first hold sits on the floor.
            const auto first = estimator.getChannelAnalysisState(1);
            CHECK(first.estimateHeld);
            CHECK(first.estimateAccepted);
            CHECK(first.trackedLagSamples == approx(40.0f));
            CHECK(first.confidence == approx(kMinimumConfidence));
            CHECK(first.coherence > 0.0f);
            CHECK(estimator.path(1).reacquiring);
            CHECK(pendingObservations(estimator, 1) == 1);

            auto committed = false;
            for(int round = 0; round < 32 && ! committed; ++round) {
                feed.push(estimator, moved, kBufferSize);
                REQUIRE(estimator.analyze());
                const auto state = estimator.getChannelAnalysisState(1);
                committed = ! state.estimateHeld;
                if(! committed) {
                    CHECK(estimator.path(1).reacquiring);
                    CHECK(state.trackedLagSamples == approx(40.0f));
                }
            }
            REQUIRE(committed);
            CHECK(estimator.getChannelAnalysisState(1).trackedLagSamples == approx(80.0f));
            CHECK_FALSE(estimator.path(1).reacquiring);
        }
    }

    TEST_CASE("an invalid estimate for an untracked channel clears evidence but publishes its raw confidence")
    {
        CrossCorrelator estimator;
        Feed feed;
        // No candidate can reach a floor above one, so every estimate is invalid.
        configure(estimator, 2, 1.01f);
        const std::vector<Path> paths {Path {}, Path {.delay = 40}};
        feed.push(estimator, paths, kWindowSize);
        estimator.lastReferenceChannel = 0;
        estimator.path(1).committedLagSamples = 33.0f;
        estimator.path(1).coherence = 0.7f;
        estimator.path(1).polarityCorrelation = -0.7f;
        estimator.path(1).potentialPolarityInversion = true;
        estimator.path(1).reacquiring = true;

        REQUIRE(estimator.analyze());

        const auto state = estimator.getChannelAnalysisState(1);
        CHECK(estimator.estimatesLastAnalysis == 1);
        CHECK_FALSE(state.estimateAccepted);
        CHECK_FALSE(state.estimateHeld);
        CHECK(state.coherence == 0.0f);
        CHECK(state.polarityCorrelation == 0.0f);
        CHECK_FALSE(state.potentialPolarityInversion);
        CHECK(state.trackedLagSamples == approx(33.0f));
        CHECK_FALSE(estimator.path(1).trackedLagInitialized);
        CHECK(estimator.path(1).reacquiring);
        // Unlike every other reset path, confidence is not zeroed here.
        CHECK(state.confidence > 0.0f);
    }

    TEST_CASE("analysis cadence counters reset while unprimed and saturate at one second")
    {
        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 2);
        const std::vector<Path> paths {Path {}, Path {.delay = 40}};

        feed.push(estimator, paths, kBufferSize);
        REQUIRE(estimator.samplesSinceAnalysis == kBufferSize);
        REQUIRE_FALSE(estimator.isAnalysisPrimed());
        CHECK_FALSE(estimator.analyze());
        CHECK(estimator.samplesSinceAnalysis == 0);
        CHECK(estimator.path(1).samplesSinceEstimate == 0);

        feed.push(estimator, paths, kWindowSize);
        REQUIRE(estimator.analyze());
        REQUIRE(estimator.samplesSinceAnalysis == 0);

        // Below one quantum nothing happens and the elapsed samples are kept.
        feed.push(estimator, paths, 127);
        CHECK_FALSE(estimator.analyze());
        CHECK(estimator.samplesSinceAnalysis == 127);
        CHECK(estimator.path(1).samplesSinceEstimate == 127);

        estimator.disableAnalysisForChannel(1);
        feed.push(estimator, paths, 96000, 4096);
        CHECK(estimator.samplesSinceAnalysis == 48000);
        CHECK(estimator.path(1).samplesSinceEstimate == 48000);

        estimator.enableAnalysisForChannel(1);
        REQUIRE(estimator.analyze());
        CHECK(estimator.analysisStepSeconds == approx(1.0));
        CHECK(estimator.path(1).samplesSinceEstimate == 0);
    }

    TEST_CASE("each measured path decays over its own elapsed time when analysis takes turns")
    {
        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 3);
        const std::vector<Path> paths {Path {}, Path {.delay = 20}, Path {.delay = 50}};
        feed.push(estimator, paths, kWindowSize);
        REQUIRE(estimator.analyze());
        REQUIRE(estimator.estimatesLastAnalysis == 2);

        // Two measured paths share one 64-sample quantum between them.
        feed.push(estimator, paths, 64);
        REQUIRE(estimator.analyze());
        CHECK(estimator.estimatesLastAnalysis == 1);
        CHECK(estimator.analysisStepSeconds == approx(64.0 / kSampleRate));
        for(int turn = 0; turn < 4; ++turn) {
            CAPTURE(turn);
            feed.push(estimator, paths, 64);
            REQUIRE(estimator.analyze());
            CHECK(estimator.estimatesLastAnalysis == 1);
            CHECK(estimator.analysisStepSeconds == approx(128.0 / kSampleRate));
        }
    }

    TEST_CASE("every reset that withdraws a lock also clears held estimates and polarity warnings")
    {
        // Path 1 returns from silence to a fresh inverted lock and path 2 to a held
        // one at a moved delay; path 3 can take over as reference.
        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 4);
        const Path inverted {.noise = -1.0f, .delay = 20};
        lock(estimator, feed, {Path {}, inverted, Path {.delay = 50}, Path {.delay = 10}});
        feed.push(estimator, {silent, silent, silent, silent}, kWindowSize);
        REQUIRE(estimator.analyze());
        const std::vector<Path> moved {Path {}, inverted, Path {.delay = 90}, Path {.delay = 10}};
        feed.push(estimator, moved, kWindowSize);
        REQUIRE(estimator.analyze());
        REQUIRE(estimator.getChannelAnalysisState(1).potentialPolarityInversion);
        REQUIRE_FALSE(estimator.getChannelAnalysisState(1).estimateHeld);
        REQUIRE(estimator.getChannelAnalysisState(2).estimateAccepted);
        REQUIRE(estimator.getChannelAnalysisState(2).estimateHeld);
        REQUIRE_FALSE(estimator.getChannelAnalysisState(2).potentialPolarityInversion);

        auto keepsPolarityWarning = false;
        SUBCASE("clear()")
        {
            estimator.clear();
        }
        SUBCASE("invalidateTracking() clears the hold but keeps the polarity warning")
        {
            estimator.invalidateTracking();
            keepsPolarityWarning = true;
        }
        SUBCASE("silence")
        {
            feed.push(estimator, {silent, silent, silent, silent}, kWindowSize);
            REQUIRE(estimator.analyze());
        }
        SUBCASE("disabling the measured paths")
        {
            estimator.disableAnalysisForChannel(1);
            estimator.disableAnalysisForChannel(2);
            feed.push(estimator, moved, kBufferSize);
            REQUIRE(estimator.analyze());
        }
        SUBCASE("disabling every path")
        {
            for(int channel = 0; channel < 4; ++channel)
                estimator.disableAnalysisForChannel(channel);
            feed.push(estimator, moved, kBufferSize);
            REQUIRE(estimator.analyze());
        }
        SUBCASE("a reference change, before either path is measured again")
        {
            estimator.setConfiguration(3, kThresholdDb, kMinimumConfidence, TrackingResponse::fast);
            estimator.nextAnalysisChannel = 0;
            // One quantum for three measured paths: only path 0 gets an estimate.
            feed.push(estimator, moved, 43);
            REQUIRE(estimator.analyze());
            REQUIRE(estimator.estimatesLastAnalysis == 1);
            REQUIRE(estimator.nextAnalysisChannel == 1);
        }

        CHECK(estimator.getChannelAnalysisState(1).potentialPolarityInversion == keepsPolarityWarning);
        CHECK_FALSE(estimator.getChannelAnalysisState(2).estimateHeld);
    }

    TEST_CASE("disabling a reacquiring path also ends its reacquisition")
    {
        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 2);
        const std::vector<Path> paths {Path {}, Path {.delay = 40}};
        lock(estimator, feed, paths);
        estimator.invalidateTracking();
        REQUIRE(estimator.path(1).reacquiring);

        estimator.disableAnalysisForChannel(1);
        feed.push(estimator, paths, kBufferSize);
        REQUIRE(estimator.analyze());

        CHECK_FALSE(estimator.path(1).reacquiring);
        CHECK_FALSE(estimator.path(1).trackedLagInitialized);
        CHECK(estimator.getChannelAnalysisState(1).trackedLagSamples == 0.0f);
    }

    TEST_CASE("a former reference's first estimate spans all the time it spent as the reference")
    {
        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 2);
        const std::vector<Path> paths {Path {}, Path {.delay = 40}};
        lock(estimator, feed, paths);
        // The reference's elapsed time is never consumed while it is the reference.
        REQUIRE(estimator.path(0).samplesSinceEstimate == kWindowSize + 2 * kBufferSize);

        estimator.setConfiguration(1, kThresholdDb, kMinimumConfidence, TrackingResponse::fast);
        feed.push(estimator, paths, kBufferSize);
        REQUIRE(estimator.analyze());

        CHECK(estimator.estimatesLastAnalysis == 1);
        CHECK(estimator.analysisStepSeconds == approx((kWindowSize + 3 * kBufferSize) / kSampleRate));
        CHECK(estimator.path(0).samplesSinceEstimate == 0);
    }
}

TEST_SUITE("characterization: confidence decay")
{
    TEST_CASE("held confidence decays by 0.85 per 128 samples of elapsed time at 48 kHz")
    {
        struct Case {
            double stepSamples;
            float previous;
            double expected;
        };
        for(const auto& testCase : {Case {0, 0.6f, 0.6},
                                    Case {64, 0.8f, 0.737564},
                                    Case {128, 0.6f, 0.51},
                                    Case {256, 0.6f, 0.4335},
                                    Case {1280, 1.0f, 0.196874}}) {
            CAPTURE(testCase.stepSamples);
            CrossCorrelator estimator;
            Feed feed;
            configure(estimator, 2);
            feed.push(estimator, {silent, silent}, kWindowSize);
            seedTrack(estimator, 42.0f, testCase.previous, 0.0f, testCase.stepSamples / 48000.0);
            const auto held = estimator.stabilizeLagEstimate(1, {});
            CHECK(held.confidence == approx(testCase.expected));
        }
    }

    TEST_CASE("the decay rate follows elapsed seconds, not the sample rate or the number of estimates")
    {
        const auto holdOnce = [](double sampleRate, double step, float previous) {
            CrossCorrelator estimator;
            Feed feed;
            configure(estimator, 2, kMinimumConfidence, TrackingResponse::fast, sampleRate);
            feed.push(estimator, {silent, silent}, kWindowSize);
            seedTrack(estimator, 42.0f, previous, 0.0f, step);
            return estimator.stabilizeLagEstimate(1, {}).confidence;
        };
        CHECK(holdOnce(44100.0, kOneDecayStep, 0.6f) == approx(0.51));
        CHECK(holdOnce(96000.0, kOneDecayStep, 0.6f) == approx(0.51));

        auto confidence = 0.9f;
        for(int hold = 0; hold < 4; ++hold)
            confidence = holdOnce(48000.0, kOneDecayStep / 4.0, confidence);
        CHECK(confidence == approx(0.9 * 0.85));
    }

    TEST_CASE("held confidence is floored at the minimum confidence and capped below certainty")
    {
        struct Case {
            float minimum;
            float previous;
            double step;
            double expected;
        };
        for(const auto& testCase : {Case {0.1f, 0.11f, kOneDecayStep, 0.1}, // Decays below the floor.
                                    Case {0.1f, 0.0f, kOneDecayStep, 0.1}, // Nothing left to decay.
                                    Case {0.0f, 0.02f, kOneDecayStep, 0.017}, // A zero floor does not bind.
                                    Case {0.1f, 1.0f, 0.0, 0.99}, // Certainty is never reported.
                                    Case {0.1f, 1.0f, kOneDecayStep, 0.85},
                                    Case {1.01f, 0.0f, kOneDecayStep, 0.99}}) { // The cap beats the floor.
            CAPTURE(testCase.minimum);
            CAPTURE(testCase.previous);
            CrossCorrelator estimator;
            Feed feed;
            configure(estimator, 2, testCase.minimum);
            feed.push(estimator, {silent, silent}, kWindowSize);
            seedTrack(estimator, 42.0f, testCase.previous, 0.0f, testCase.step);
            CHECK(estimator.stabilizeLagEstimate(1, {}).confidence == approx(testCase.expected));
        }
    }

    TEST_CASE("repeated holds settle confidence on the floor while coherence decays past it")
    {
        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 2);
        feed.push(estimator, {silent, silent}, kWindowSize);
        seedTrack(estimator, 42.0f, 0.9f, 0.8f);

        auto expectedCoherence = 0.8;
        auto expectedConfidence = 0.9;
        for(int hold = 0; hold < 40; ++hold) {
            CAPTURE(hold);
            const auto estimate = estimator.stabilizeLagEstimate(1, {});
            expectedCoherence *= 0.85;
            expectedConfidence = std::max(0.1, expectedConfidence * 0.85);
            checkHoldsPrevious(estimate, 42.0f, expectedConfidence, expectedCoherence);
            estimator.path(1).confidence = estimate.confidence;
            estimator.path(1).coherence = estimate.coherence;
        }
        CHECK(expectedConfidence == approx(0.1));
        CHECK(expectedCoherence < 0.01);
    }

    TEST_CASE("held coherence is the larger of the decayed history and the raw measurement")
    {
        struct Case {
            float previous;
            float raw;
            double step;
            double expected;
        };
        for(const auto& testCase : {Case {0.8f, 0.0f, kOneDecayStep, 0.68},
                                    Case {0.8f, 0.9f, kOneDecayStep, 0.9},
                                    Case {0.4f, 0.3f, kOneDecayStep, 0.34},
                                    Case {0.0f, 0.0f, kOneDecayStep, 0.0},
                                    Case {0.8f, 0.0f, 2.0 * kOneDecayStep, 0.578},
                                    Case {0.8f, 0.0f, 0.0, 0.8}}) {
            CAPTURE(testCase.previous);
            CAPTURE(testCase.raw);
            CrossCorrelator estimator;
            Feed feed;
            configure(estimator, 2);
            feed.push(estimator, {silent, silent}, kWindowSize);
            seedTrack(estimator, 42.0f, 0.5f, testCase.previous, testCase.step);
            const auto held = estimator.stabilizeLagEstimate(1, {0.0f, 0.9f, testCase.raw, false, false});
            CHECK(held.coherence == approx(testCase.expected));
        }
    }
}

TEST_SUITE("characterization: held estimates")
{
    TEST_CASE("an untracked channel returns the raw estimate unchanged and drops pending evidence")
    {
        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 2);
        feed.push(estimator, {silent, silent}, kWindowSize);
        addPendingProposal(estimator, 1, 90.0f);
        estimator.path(1).committedLagSamples = 42.0f;
        estimator.path(1).confidence = 0.9f;

        CrossCorrelator::LagEstimate raw;
        SUBCASE("invalid")
        {
            raw = {7.0f, 0.05f, 0.2f, false, false};
        }
        SUBCASE("valid")
        {
            raw = {7.0f, 0.05f, 0.2f, true, false};
        }
        SUBCASE("already held")
        {
            raw = {7.0f, 0.05f, 0.2f, true, true};
        }
        const auto result = estimator.stabilizeLagEstimate(1, raw);
        CHECK(result.lagSamples == approx(raw.lagSamples));
        CHECK(result.confidence == approx(raw.confidence));
        CHECK(result.coherence == approx(raw.coherence));
        CHECK(result.valid == raw.valid);
        CHECK(result.held == raw.held);
        CHECK(pendingObservations(estimator, 1) == 0);
    }

    TEST_CASE("an out-of-range channel returns the raw estimate unchanged")
    {
        CrossCorrelator estimator;
        configure(estimator, 2);
        const CrossCorrelator::LagEstimate raw {7.0f, 0.05f, 0.2f, true, false};
        for(const auto channel : {-1, 2}) {
            const auto result = estimator.stabilizeLagEstimate(channel, raw);
            CHECK(result.lagSamples == approx(7.0f));
            CHECK_FALSE(result.held);
        }
    }

    TEST_CASE("unusable raw estimates hold the track, ignore raw confidence and drop pending evidence")
    {
        CrossCorrelator::LagEstimate raw;
        SUBCASE("invalid")
        {
            raw = {90.0f, 0.95f, 0.1f, false, false};
        }
        SUBCASE("held upstream")
        {
            raw = {90.0f, 0.95f, 0.1f, true, true};
        }
        SUBCASE("not-a-number lag")
        {
            raw = {std::numeric_limits<float>::quiet_NaN(), 0.95f, 0.1f, true, false};
        }
        SUBCASE("infinite lag")
        {
            raw = {std::numeric_limits<float>::infinity(), 0.95f, 0.1f, true, false};
        }

        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 2);
        feed.push(estimator, {silent, silent}, kWindowSize);
        seedTrack(estimator, 42.0f, 0.6f, 0.8f);
        addPendingProposal(estimator, 1, 90.0f);

        checkHoldsPrevious(estimator.stabilizeLagEstimate(1, raw), 42.0f, 0.51, 0.68);
        CHECK(pendingObservations(estimator, 1) == 0);
    }

    TEST_CASE("a raw estimate equal to the track passes through undecayed and not held")
    {
        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 2);
        feed.push(estimator, {Path {}, Path {.delay = 20}}, kWindowSize);
        seedTrack(estimator, 20.0f, 0.9f, 0.9f);
        addPendingProposal(estimator, 1, 90.0f);

        checkFreshEstimate(estimator.stabilizeLagEstimate(1, {20.0f, 0.33f, 0.22f, true, false}), 20.0f, 0.33, 0.22);
        CHECK(pendingObservations(estimator, 1) == 0);
    }

    TEST_CASE("a large jump without a waveform match holds the track and drops pending evidence")
    {
        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 2);
        feed.push(estimator, {Path {}, Path {.delay = 20}}, kWindowSize);
        seedTrack(estimator, 20.0f, 0.6f, 0.8f);
        addPendingProposal(estimator, 1, 90.0f);

        checkHoldsPrevious(estimator.stabilizeLagEstimate(1, {60.0f, 0.95f, 0.1f, true, false}), 20.0f, 0.51, 0.68);
        CHECK(pendingObservations(estimator, 1) == 0);
    }

    TEST_CASE("a worse proposal against a strong fit is a fresh validation of the old timing, not a hold")
    {
        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 2);
        float proposal = 0.0f;
        SUBCASE("large jump onto a partial periodic match")
        {
            feed.push(estimator,
                      {Path {.noise = 0.3f, .tone = 1.0f}, Path {.noise = 0.3f, .delay = 20, .tone = 1.0f}},
                      kWindowSize);
            proposal = 84.0f;
        }
        SUBCASE("small jump")
        {
            feed.push(estimator, {Path {}, Path {.delay = 20}}, kWindowSize);
            proposal = 22.0f;
        }
        seedTrack(estimator, 20.0f, 0.9f, 0.9f);
        addPendingProposal(estimator, 1, 90.0f);

        // Raw scores replace the history, so confidence may fall below the floor.
        checkFreshEstimate(estimator.stabilizeLagEstimate(1, {proposal, 0.02f, 0.22f, true, false}), 20.0f, 0.02, 0.22);
        CHECK(pendingObservations(estimator, 1) == 0);
    }

    TEST_CASE("a periodic alias that does not beat a convincing fit holds the track")
    {
        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 2);
        feed.push(estimator,
                  {Path {.noise = 0.0f, .tone = 1.0f}, Path {.noise = 0.0f, .tone = 1.0f, .uncorrelated = 1.2f}},
                  kWindowSize);
        seedTrack(estimator, 0.0f, 0.6f, 0.8f);
        addPendingProposal(estimator, 1, 90.0f);

        checkHoldsPrevious(estimator.stabilizeLagEstimate(1, {64.0f, 0.95f, 0.1f, true, false}), 0.0f, 0.51, 0.68);
        CHECK(pendingObservations(estimator, 1) == 0);
    }

    TEST_CASE("an unconfirmed large jump holds the track and keeps its pending evidence")
    {
        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 2);
        feed.push(estimator, {Path {}, Path {.delay = 40}}, kWindowSize);
        seedTrack(estimator, 0.0f, 0.6f, 0.8f);

        checkHoldsPrevious(estimator.stabilizeLagEstimate(1, {40.0f, 0.95f, 0.9f, true, false}), 0.0f, 0.51, 0.9);
        CHECK(pendingObservations(estimator, 1) == 1);
        CHECK(estimator.path(1).trackingMemory.proposal() == approx(40.0f));
    }

    TEST_CASE("the GCC stage holds with decayed confidence but undecayed coherence")
    {
        // With this floor a jump would need a confidence of at least one, so a
        // distant dominant peak cannot be selected while a track exists.
        const auto minimum = 0.8f;
        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 2, minimum);
        const std::vector<Path> paths {Path {}, Path {.delay = 100}};
        feed.push(estimator, paths, kWindowSize);
        seedTrack(estimator, 0.0f, 0.99f, 0.6f);

        SUBCASE("direct call")
        {
            checkHoldsPrevious(estimator.estimateLagGccPhat(0, 1), 0.0f, 0.8415, 0.6);
        }
        SUBCASE("the stabilizer keeps coherence, because the held raw value equals its history")
        {
            const auto raw = estimator.estimateLagGccPhat(0, 1);
            checkHoldsPrevious(estimator.stabilizeLagEstimate(1, raw), 0.0f, 0.8415, 0.6);
        }
        SUBCASE("through analyze(), confidence decays while coherence never does")
        {
            estimator.samplesSinceAnalysis = 0;
            estimator.path(1).samplesSinceEstimate = 0;
            for(const auto expectedConfidence : {0.8415, 0.8, 0.8}) {
                CAPTURE(expectedConfidence);
                feed.push(estimator, paths, 128);
                REQUIRE(estimator.analyze());
                const auto state = estimator.getChannelAnalysisState(1);
                CHECK(state.estimateHeld);
                CHECK(state.estimateAccepted);
                CHECK(state.trackedLagSamples == approx(0.0f));
                CHECK(state.confidence == approx(expectedConfidence));
                CHECK(state.coherence == approx(0.6));
                CHECK(estimator.path(1).trackedLagInitialized);
            }
        }
    }

    TEST_CASE("a reacquiring channel skips the GCC hold and proposes the distant peak")
    {
        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 2, 0.8f);
        feed.push(estimator, {Path {}, Path {.delay = 100}}, kWindowSize);
        seedTrack(estimator, 0.0f, 0.99f, 0.6f);
        estimator.path(1).reacquiring = true;

        const auto raw = estimator.estimateLagGccPhat(0, 1);
        CHECK_FALSE(raw.held);
        CHECK(raw.lagSamples == approx(100.0f));
    }

    TEST_CASE("a competitive local peak is forced valid and keeps at least the decayed confidence")
    {
        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 2, 0.8f);
        feed.push(estimator, {Path {}, Path {.delay = 100, .echo = 0.6f, .echoDelay = 5}}, kWindowSize);
        seedTrack(estimator, 5.0f, 0.99f, 0.6f);

        const auto estimate = estimator.estimateLagGccPhat(0, 1);
        CHECK(estimate.valid);
        CHECK_FALSE(estimate.held);
        CHECK(estimate.lagSamples == doctest::Approx(5.0f).epsilon(0.1));
        // The stronger distant peak drives local contrast negative, leaving only the decay term.
        CHECK(estimate.confidence == approx(0.8415));
    }

    TEST_CASE("the GCC fallback holds a reacquiring track when no candidate is valid")
    {
        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 2, 0.5f);
        feed.push(estimator, {Path {.seed = 1}, Path {.seed = 2}}, kWindowSize);
        float previous = 0.9f;
        double expected = 0.765;
        SUBCASE("decayed confidence") {}
        SUBCASE("confidence floor")
        {
            previous = 0.2f;
            expected = 0.5;
        }
        seedTrack(estimator, 42.0f, previous, 0.6f);
        estimator.path(1).reacquiring = true;

        checkHoldsPrevious(estimator.estimateLagGccPhat(0, 1), 42.0f, expected, 0.6);
    }

    TEST_CASE("a held estimate through analyze() recommits the old lag and does not end reacquisition")
    {
        CrossCorrelator estimator;
        Feed feed;
        configure(estimator, 2);
        const std::vector<Path> paths {Path {}, Path {.delay = 40}};
        feed.push(estimator, paths, kWindowSize);
        seedTrack(estimator, 0.0f, 0.6f, 0.8f);
        estimator.path(1).reacquiring = true;
        estimator.samplesSinceAnalysis = 0;
        estimator.path(1).samplesSinceEstimate = 0;

        feed.push(estimator, paths, 128);
        REQUIRE(estimator.analyze());

        const auto state = estimator.getChannelAnalysisState(1);
        CHECK(estimator.analysisStepSeconds == approx(kOneDecayStep));
        CHECK(state.estimateHeld);
        CHECK(state.estimateAccepted);
        CHECK(state.trackedLagSamples == approx(0.0f));
        CHECK(state.confidence == approx(0.51));
        CHECK(estimator.path(1).reacquiring);
        CHECK(estimator.path(1).trackedLagInitialized);
    }
}
