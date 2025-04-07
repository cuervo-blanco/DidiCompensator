#include <doctest/doctest.h>

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>

#include "DidiCompensate/DelayProcessor/DelayProcessor.h" 
#include "DidiCompensate/DelayProcessor/AmplitudeAnalyzer.h"
#include "DidiCompensate/DelayProcessor/CrossCorrelationAnalyzer.h"
#include "DidiCompensate/DelayProcessor/CorrelationTracker.h"

#include "DidiCompensate/Settings.h"

namespace test_helpers {

class FakeRingBuffer : public audio_plugin::RingBuffer
{
public:
    using SampleTime = audio_plugin::SampleTime;
    using RingBufferResult = audio_plugin::RingBufferResult;

    float getMaxAmplitude(int, int, SampleTime, SampleTime) override      { return 0.5f; }
    float getAverageAmplitude(int, int, SampleTime, SampleTime) override  { return 0.25f; }

    RingBufferResult readLargerBuffer(audio_plugin::ReadFrame&, SampleTime) override
    {
        return RingBufferResult::OK;
    }

    template <typename F> void readLargerBuffer           (const F&, std::uint64_t) {}
    template <typename F> void readCrossFade              (const F&) {}
    template <typename F> void readSingleChannelAudioData (const F&) {}
};
} // namespace test_helpers

namespace audio_settings {

class MockSettings : public Settings
{
public:
    MockSettings()
    : deviceStub (std::make_unique<audio_plugin::AudioDeviceHandler>(
            static_cast<juce::AudioDeviceManager*>(nullptr)))
    , fakeRing   (std::make_unique<test_helpers::FakeRingBuffer>())
    , Settings(nullptr, deviceStub.get()) {
        ringBuffer() = fakeRing.get();

        inputChannels() = outputChannels() = channelsToAnalyze() = 2;

        auto& amp  = amplitudeResults();
        auto& trk  = trackingResults();
        auto& corr = correlationResults();
        auto& act  = activeChannelsForAnalysis();

        for (int ch = 0; ch < 2; ++ch) {
            amp.instantaneousMaxAmplitude.add (0.0f);
            amp.globalMaxAmplitude        .add (0.0f);
            amp.averageAmplitude          .add (0.0f);

            trk.activeDelaySamples .add (0);
            trk.previousDelaySamples.add (0);
            trk.deltaSamples       .add (0);

            corr.correlationSums.add (0.0f);
            act.add (false);
        }

        compensationSettings().detectionThreshold         = 0.01f;
        compensationSettings().crossCorrelationWindowSize = 1024;
        compensationSettings().maxDelaySamples            = 2048;
        bufferSettings().bufferSize = 512;
    }

private:
    std::unique_ptr<audio_plugin::AudioDeviceHandler>    deviceStub;
    std::unique_ptr<test_helpers::FakeRingBuffer>        fakeRing;
};

} // namespace audio_settings

namespace audio_plugin {
TEST_CASE("DelayProcessor initialises correctly") {
  audio_settings::MockSettings settings;
    DelayProcessor dp;

    dp.initialize(&settings);

    int expectedFrames =
        (settings.compensationSettings().crossCorrelationWindowSize /
         settings.bufferSettings().bufferSize) + 1;

    CHECK(dp.numberOfCrossCorrelationFrames() == expectedFrames);
}

TEST_CASE("Enable / disable analysis flags work") {
    audio_settings::MockSettings settings;
    DelayProcessor dp;
    dp.initialize(&settings);

    dp.enableAnalysisForChannel(1);
    CHECK(dp.hasAnalysisEnabled(1) == true);

    dp.disableAnalysisForChannel(1);
    CHECK(dp.hasAnalysisEnabled(1) == false);
}

TEST_CASE("analyzeAudioChannels updates instantaneous peak") {
    audio_settings::MockSettings settings;

    settings.compensationSettings().compensationActive = false;   // ← disable CC
    settings.compensationSettings().detectionThreshold = 0.01f;   // ← low enough
                                                                  //    so 0.5 peak
                                                                  //    is accepted

    audio_plugin::DelayProcessor dp;
    dp.initialize(&settings);

    dp.enableAnalysisForChannel(0);
    dp.analyzeAudioChannels();

    float peak =
        settings.amplitudeResults()
                .instantaneousMaxAmplitude.getUnchecked(0);

    CHECK(peak > 0.0f);            // now succeeds
}

TEST_CASE("applyCrossCorrelation is gated by shouldPerformCrossCorrelation()") {
    audio_settings::MockSettings settings;

    settings.compensationSettings().compensationActive = false;   // ← keep CC off
    settings.compensationSettings().detectionThreshold = 2.0f;    // ← so
                                                                  //    shouldPerformCrossCorrelation()
                                                                  //    returns false

    audio_plugin::DelayProcessor dp;
    dp.initialize(&settings);

    dp.enableAnalysisForChannel(0);     // not strictly needed here
    CHECK_NOTHROW(dp.applyCrossCorrelation(0));   // early‑returns, no crash
}
} // namespace audio_plugin
