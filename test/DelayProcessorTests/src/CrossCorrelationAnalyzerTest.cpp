#define UNIT_TESTING
#include "doctest/doctest.h"
#include "DidiCompensate/Settings.h"
#include "DidiCompensate/DelayProcessor/CrossCorrelationAnalyzer.h"

using namespace audio_plugin;

TEST_CASE("computeNormalizationGain computes correct gain") {
    juce::AudioBuffer<float> buffer(1, 4);
    buffer.setSample(0, 0, 0.5f);
    buffer.setSample(0, 1, -0.25f);
    buffer.setSample(0, 2, 0.1f);
    buffer.setSample(0, 3, -0.9f);

    CrossCorrelationAnalyzer analyzer;
    float gain = analyzer.computeNormalizationGain(&buffer, 0);

    CHECK(gain == doctest::Approx(1.0f / 0.9f));
}

TEST_CASE("normalizeAudioBuffer applies gain correctly") {
    juce::AudioBuffer<float> buffer(1, 2);
    buffer.setSample(0, 0, 0.5f);
    buffer.setSample(0, 1, -1.0f);

    CrossCorrelationAnalyzer analyzer;
    analyzer.normalizeAudioBuffer(&buffer);

    CHECK(buffer.getSample(0, 0) == doctest::Approx(0.5f / 1.0f));
    CHECK(buffer.getSample(0, 1) == doctest::Approx(-1.0f / 1.0f));
}

TEST_CASE("computeCorrelationAtDelay calculates correct value") {
    float ref[5] = { 1, 2, 3, 4, 5 };
    float tgt[5] = { 5, 4, 3, 2, 1 };

    CrossCorrelationAnalyzer analyzer;
    float corr0 = analyzer.computeCorrelationAtDelay(ref, tgt, 5, 0);
    float corrNeg2 = analyzer.computeCorrelationAtDelay(ref, tgt, 5, -2);
    float corrPos2 = analyzer.computeCorrelationAtDelay(ref, tgt, 5, 2);

    CHECK(corr0 == doctest::Approx(35.0f));
    CHECK(corrNeg2 == doctest::Approx(10.0f));
    CHECK(corrPos2 == doctest::Approx(10.0f));
}

TEST_CASE("computeCrossCorrelation fills expected result size") {
    juce::AudioBuffer<float> buffer(2, 10);
    buffer.clear();
    buffer.setSample(0, 5, 1.0f); // Impulse
    buffer.setSample(1, 5, 1.0f); // Matched impulse

    CrossCorrelationAnalyzer analyzer;
    analyzer.computeCrossCorrelation(&buffer, 5, false);

    CHECK(analyzer.crossCorrelationResults.size() == 10); // -5 to +4
    CHECK(analyzer.crossCorrelationResults[5] == doctest::Approx(1.0f));
}

TEST_CASE("computeCrossCorrelationVectorized matches scalar version") {
    juce::AudioBuffer<float> buffer(2, 10);
    buffer.clear();
    buffer.setSample(0, 5, 1.0f);
    buffer.setSample(1, 5, 1.0f);

    CrossCorrelationAnalyzer analyzer;
    analyzer.computeCrossCorrelation(&buffer, 5, false);
    auto scalarResult = analyzer.crossCorrelationResults;

    analyzer.computeCrossCorrelationVectorized(&buffer, 5, false);
    auto vectorResult = analyzer.crossCorrelationResultsVector;

    CHECK(vectorResult.size() == scalarResult.size());
    for (size_t i = 0; i < scalarResult.size(); ++i) {
        CHECK(vectorResult[i] == doctest::Approx(scalarResult[i]));
    }
}

TEST_CASE("findPeaks finds highest peaks") {
    CrossCorrelationAnalyzer analyzer;
    analyzer.crossCorrelationResultsVector = { 0.0f, 5.0f, 0.0f };

    CAPTURE(analyzer.crossCorrelationResultsVector);
    for (size_t i = 0; i < analyzer.crossCorrelationResultsVector.size(); ++i) {
        std::cout << "CC[" << i << "] = " << analyzer.crossCorrelationResultsVector[i] << "\n";
    }

    auto peaks = analyzer.findPeaks();
    REQUIRE(peaks.size() >= 1);
    CHECK(peaks[0] == 1);
}

TEST_CASE("extractPeakInformation returns correct offsets and diff") {
    CrossCorrelationAnalyzer analyzer;
    analyzer.crossCorrelationResults = { 0.1f, 0.2f, 0.8f, 0.3f, 0.5f };

    audio_settings::Settings dummy(nullptr, nullptr, audio_settings::RuntimeMode::Plugin);
    dummy.compensationSettings().maxDelaySamples = 2;
    analyzer.initialize(&dummy, 1); // set delaySettings

    auto info = analyzer.extractPeakInformation({2, 4});
    CHECK(info.primaryPeakOffset == 0); // 2 - 2
    CHECK(info.secondaryPeakOffset == 2); // 4 - 2
    CHECK(info.peakAmplitudeDiff > 30.0f); // (0.8 - 0.5)/0.8 * 100
}

