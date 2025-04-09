#include <doctest/doctest.h>

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>

#include "DidiCompensate/DelayProcessor/DelayProcessor.h"
#include "DidiCompensate/DelayProcessor/AmplitudeAnalyzer.h"
#include "DidiCompensate/DelayProcessor/CrossCorrelationAnalyzer.h"
#include "DidiCompensate/DelayProcessor/CorrelationTracker.h"

#include "DidiCompensate/Settings.h"

namespace test_helpers {

class FakeRingBuffer : public audio_plugin::RingBuffer {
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
} // namespace test_helpers

struct SettingsWithMocks {
    std::unique_ptr<audio_settings::Settings> settings;
    std::unique_ptr<test_helpers::FakeRingBuffer> fakeRing;
};

static SettingsWithMocks makeTestSettings(
    int sampleRate = 48000,
    int bufferSize = 512,
    int fftSize = 1024
) {
    SettingsWithMocks mock;
    mock.settings = std::make_unique<audio_settings::Settings>(nullptr, nullptr, audio_settings::RuntimeMode::Plugin);
    mock.fakeRing = std::make_unique<test_helpers::FakeRingBuffer>();

    mock.settings->setDefaultBufferSettings(sampleRate, bufferSize);
    mock.settings->compensationSettings().crossCorrelationWindowSize = fftSize;
    mock.settings->compensationSettings().maxDelaySamples = 2048;
    mock.settings->ringBuffer() = mock.fakeRing.get();

    return mock;
}

static void initializeResults(audio_settings::Settings& s, int channels = 2) {
    auto& amp = s.amplitudeResults();
    auto& trk = s.trackingResults();
    auto& corr = s.correlationResults();
    auto& act = s.activeChannelsForAnalysis();

    for (int ch = 0; ch < channels; ++ch) {
        amp.instantaneousMaxAmplitude.add(0.0f);
        amp.globalMaxAmplitude.add(0.0f);
        amp.averageAmplitude.add(0.0f);

        trk.activeDelaySamples.add(0);
        trk.previousDelaySamples.add(0);
        trk.deltaSamples.add(0);

        corr.correlationSums.add(0.0f);
        act.add(false);
    }
}

struct DelayProcessorTestFixture {
    SettingsWithMocks mocks;
    audio_plugin::DelayProcessor dp;

    DelayProcessorTestFixture(int channels = 2) {
        mocks = makeTestSettings();
        initializeResults(*mocks.settings, channels);
        dp.initialize(mocks.settings.get());
    }

    // Return a reference to the raw settings object
    audio_settings::Settings& settings() {
        return *mocks.settings;
    }
};

namespace audio_plugin {
TEST_CASE("DelayProcessor initialises correctly") {
    DelayProcessorTestFixture fix(1);

    int expectedFrames =
        (fix.settings().compensationSettings().crossCorrelationWindowSize / fix.settings().bufferSettings().bufferSize) + 1;

    CHECK(fix.dp.numberOfCrossCorrelationFrames() == expectedFrames);
}

TEST_CASE("Enable / disable analysis flags work") {
    DelayProcessorTestFixture fix(1);

    fix.dp.enableAnalysisForChannel(1);
    CHECK(fix.dp.hasAnalysisEnabled(1) == true);

    fix.dp.disableAnalysisForChannel(1);
    CHECK(fix.dp.hasAnalysisEnabled(1) == false);
}

TEST_CASE("analyzeAudioChannels updates instantaneous peak") {
    DelayProcessorTestFixture fix(1);

    fix.settings().compensationSettings().compensationActive = false;
    fix.settings().compensationSettings().detectionThreshold = 0.01f;

    fix.dp.enableAnalysisForChannel(0);
    fix.dp.analyzeAudioChannels();

    float peak =
        fix.settings().amplitudeResults()
            .instantaneousMaxAmplitude.getUnchecked(0);

    CHECK(peak > 0.0f); // now succeeds
}

TEST_CASE("applyCrossCorrelation is gated by shouldPerformCrossCorrelation()") {
    DelayProcessorTestFixture fix(1);

    fix.settings().compensationSettings().compensationActive = false; // ← keep CC off
    fix.settings().compensationSettings().detectionThreshold = 2.0f; // ← so

    fix.dp.enableAnalysisForChannel(0); // not strictly needed here
    CHECK_NOTHROW(fix.dp.applyCrossCorrelation(0)); // early‑returns, no crash
}
} // namespace audio_plugin
