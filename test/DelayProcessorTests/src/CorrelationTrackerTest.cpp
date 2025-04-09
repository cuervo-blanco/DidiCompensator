#include "doctest/doctest.h"

#include "DidiCompensate/DelayProcessor/CorrelationTracker.h"
#include "DidiCompensate/Settings.h"

using namespace audio_plugin;
using namespace audio_settings;

class MockRingBuffer : public audio_plugin::RingBuffer {
public:
    using SampleTime = audio_plugin::SampleTime;
    using RingBufferResult = audio_plugin::RingBufferResult;

    float getMaxAmplitude(int, int, SampleTime, SampleTime) override {
        return 0.5f;
    }
    float getAverageAmplitude(int, int, SampleTime, SampleTime) override {
        return 0.25f;
    }

    RingBufferResult readLargerBuffer(audio_plugin::ReadFrame&, SampleTime) override {
        return RingBufferResult::OK;
    }

    template <typename F>
    void readLargerBuffer(const F&, std::uint64_t) {}
    template <typename F>
    void readCrossFade(const F&) {}
    template <typename F>
    void readSingleChannelAudioData(const F&) {}
};

class MockSettings : public Settings {
public:
    MockSettings()
        : Settings(&mockRingBuffer, nullptr, audio_settings::RuntimeMode::Plugin) {
        const int numChannels = 2;
        const int ringBufferSize = 32;
        const int tableSize = numChannels * ringBufferSize;

        inputChannels() = numChannels;

        correlationResults().correlationResults.resize(tableSize);
        correlationResults().phaseResults.resize(tableSize);
        correlationResults().summedResults.resize(tableSize);
        correlationResults().delayResults.resize(tableSize);
        correlationResults().deltaPeakMaxValues.resize(tableSize);
        correlationResults().correlationSums.resize(numChannels);

        trackingResults().deltaSamples.resize(numChannels);
        trackingResults().activeDelaySamples.resize(numChannels);

        trackingResults().previousDelaySamples.resize(numChannels);
    }
    private:
    MockRingBuffer mockRingBuffer;
};

TEST_CASE("CorrelationTracker initialize() fills tables with 0s") {
    MockSettings settings;
    CorrelationTracker tracker;
    tracker.initialize(&settings, 32);

    const auto& results = settings.correlationResults();
    CHECK(results.delayResults.size() == 64);
    for (int i = 0; i < results.delayResults.size(); ++i) {
        CHECK(results.delayResults[i] == doctest::Approx(0.0f));
    }
}

TEST_CASE("insertCorrelationObservation creates a new entry when none match") {
    MockSettings settings;
    CorrelationTracker tracker;
    tracker.initialize(&settings, 32);

    settings.correlationResults().delayResults.set(0, 999.0f);
    settings.correlationResults().summedResults.set(0, 1.0f);

    tracker.insertCorrelationObservation(0, 0.7f, 0.5f, 10.0f, 0.01f);

    const auto& r = settings.correlationResults();
    bool found = false;

    REQUIRE(r.delayResults.size() >= 32);

    for (int i = 0; i < 32; ++i) {
        if (doctest::Approx(r.delayResults[i]).epsilon(0.01f) == 10.0f) {
            found = true;
            CHECK(r.correlationResults[i] == doctest::Approx(0.7f));
            CHECK(r.phaseResults[i] == doctest::Approx(0.5f));
        }
    }
    for (int i = 0; i < 32; ++i) {
        CAPTURE(i);
        CAPTURE(r.delayResults[i]);
        CAPTURE(r.correlationResults[i]);
        CAPTURE(r.phaseResults[i]);
    }
    CHECK(found);
}

TEST_CASE("tryUpdateExistingStatisticalEntry modifies existing value") {
    MockSettings settings;
    CorrelationTracker tracker;
    tracker.initialize(&settings, 32);

    auto& results = settings.correlationResults();
    // Pre-fill one entry
    results.delayResults.set(0, 10.0f);
    results.correlationResults.set(0, 0.5f);
    results.deltaPeakMaxValues.set(0, 0.2f);
    results.summedResults.set(0, 1.0f);

    tracker.insertCorrelationObservation(0, 0.6f, 0.0f, 10.0f);

    CHECK(results.delayResults[0] > 10.0f - 0.01f);
    CHECK(results.correlationResults[0] > 0.5f);
    CHECK(results.summedResults[0] > 1.0f);
}

TEST_CASE("updateTrackingResultsIfBetter updates tracking when sum improves") {
    MockSettings settings;
    CorrelationTracker tracker;
    tracker.initialize(&settings, 32);

    auto& results = settings.correlationResults();
    auto& tracking = settings.trackingResults();
    results.summedResults.set(0, 5.0f);
    results.delayResults.set(0, 42.0f);
    results.correlationResults.set(0, 0.9f);

    results.correlationSums.set(0, 1.0f);
    tracker.insertCorrelationObservation(0, 0.9f, 0.0f, 42.0f);

    CHECK(tracking.deltaSamples[0] == 42);
    CHECK(tracking.activeDelaySamples[0] >= 0);
    CHECK(results.correlationSums[0] > 1.0f);
}

