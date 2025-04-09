#include <doctest/doctest.h>
#include "DidiCompensate/DelayProcessor/AmplitudeAnalyzer.h"
#include "DidiCompensate/Settings.h"
#include "DidiCompensate/Utilities/PeakFinder.h"
#include "DidiCompensate/RingBuffer.h"

using namespace audio_plugin;
using namespace audio_settings;

class MockRingBuffer : public RingBuffer {
public:
    float maxAmplitude = 0.8f;
    float avgAmplitude = 0.4f;

    float getMaxAmplitude(int, int, SampleTime, SampleTime) override {
        return maxAmplitude;
    }

    float getAverageAmplitude(int, int, SampleTime, SampleTime) override {
        return avgAmplitude;
    }
};

struct MockSettings : public audio_settings::Settings {
    DelayAnalysisResults mockResults;
    MockRingBuffer mockBuffer;

    MockSettings() : Settings(&mockBuffer, nullptr, audio_settings::RuntimeMode::Plugin) {
        setDefaultBufferSettings(44100, 512);
        compensationSettings().detectionThreshold = 0.1f;
        compensationSettings().crossCorrelationWindowSize = 256;
        compensationSettings().referenceTrack = 0;
        analysisResults() = mockResults;

        amplitudeResults().instantaneousMaxAmplitude.resize(2);
        amplitudeResults().globalMaxAmplitude.resize(2);
        amplitudeResults().averageAmplitude.resize(2);

        activeChannelsForAnalysis().resize(2);
        activeChannelsForAnalysis().fill(true);
    }
};

TEST_CASE("AmplitudeAnalyzer initializes properly") {
    AmplitudeAnalyzer analyzer;
    MockSettings settings;
    analyzer.initialize(&settings);
    CHECK(true); // if we got here, it didn't crash
}

TEST_CASE("updateGlobalMaxAmplitude updates value if new > old") {
    AmplitudeAnalyzer analyzer;
    MockSettings settings;
    settings.amplitudeResults().globalMaxAmplitude.set(0, 0.5f);
    analyzer.initialize(&settings);
    analyzer.updateGlobalMaxAmplitude(0);
    CHECK(settings.amplitudeResults().globalMaxAmplitude[0] == doctest::Approx(0.8f));
}

TEST_CASE("updateGlobalMaxAmplitude decays value if new <= old") {
    AmplitudeAnalyzer analyzer;
    MockSettings settings;
    settings.mockBuffer.maxAmplitude = 0.4f;
    settings.amplitudeResults().globalMaxAmplitude.set(0, 0.5f);
    analyzer.initialize(&settings);
    analyzer.updateGlobalMaxAmplitude(0);
    CHECK(settings.amplitudeResults().globalMaxAmplitude[0] == doctest::Approx(0.4995f));
}

TEST_CASE("updateAverageAmplitude blends old and new average") {
    AmplitudeAnalyzer analyzer;
    MockSettings settings;
    settings.mockBuffer.avgAmplitude = 0.6f;
    settings.amplitudeResults().averageAmplitude.set(0, 0.4f);
    analyzer.initialize(&settings);
    analyzer.updateAverageAmplitude(0);
    CHECK(settings.amplitudeResults().averageAmplitude[0] == doctest::Approx(0.5f));
}

TEST_CASE("updateInstantaneousPeak sets new peak if above threshold") {
    AmplitudeAnalyzer analyzer;
    MockSettings settings;
    settings.amplitudeResults().globalMaxAmplitude.set(0, 0.8f);
    analyzer.initialize(&settings);
    analyzer.updateInstantaneousPeak(0);
    CHECK(settings.amplitudeResults().instantaneousMaxAmplitude[0] == doctest::Approx(0.8f));
}

TEST_CASE("findChannelWithMaxPeak returns correct channel") {
    AmplitudeAnalyzer analyzer;
    MockSettings settings;
    settings.amplitudeResults().instantaneousMaxAmplitude.set(0, 0.1f);
    settings.amplitudeResults().instantaneousMaxAmplitude.set(1, 0.9f);
    settings.activeChannelsForAnalysis().set(0, true);
    settings.activeChannelsForAnalysis().set(1, true);
    analyzer.initialize(&settings);
    int ch = analyzer.findChannelWithMaxPeak(settings.activeChannelsForAnalysis());
    CHECK(ch == 1);
}

TEST_CASE("validateAmplitudeResults checks bounds") {
    AmplitudeAnalyzer analyzer;
    MockSettings settings;
    settings.amplitudeResults().instantaneousMaxAmplitude.resize(1);
    analyzer.initialize(&settings);
    CHECK(analyzer.validateAmplitudeResults(0));
    CHECK_FALSE(analyzer.validateAmplitudeResults(1));
}

TEST_CASE("shouldPerformCrossCorrelation returns true if ref > threshold * sens") {
    AmplitudeAnalyzer analyzer;
    MockSettings settings;
    settings.mockBuffer.maxAmplitude = 0.7f; // > 0.1 * 0.8
    analyzer.initialize(&settings);
    analyzer.updateGlobalMaxAmplitude(0); // ensures delayInSamples is set
    CHECK(analyzer.shouldPerformCrossCorrelation());
}

TEST_CASE("getDeltaPeak calculates correct peak delta percentage") {
    AmplitudeAnalyzer analyzer;
    std::vector<float> input = {0.3f, 0.8f, 0.4f, 0.7f};
    std::vector<int> indices = {0, 1, 2, 3};
    float delta = analyzer.getDeltaPeak(input, indices);
    CHECK(delta == doctest::Approx(12.5f)); // (0.8 - 0.7) * 100 / 0.8 = 12.5
}

TEST_CASE("getMaximumPeak returns the highest peak") {
    AmplitudeAnalyzer analyzer;
    std::vector<float> input = {0.2f, 0.7f, 0.4f, 0.6f};
    std::vector<int> indices = {0, 1, 2, 3};
    CHECK(analyzer.getMaximumPeak(input, indices) == doctest::Approx(0.7f));
}

