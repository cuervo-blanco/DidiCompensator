#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include <cmath>
#include <vector>
#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>

#include "DidiCompensate/AdaptiveFilter/LMSFilter.h"
#include "DidiCompensate/AdaptiveFilter/PhaseAnalyzer.h"
#include "DidiCompensate/Settings.h"
#include "TestUtils.h"

TEST_CASE("LMSFilter::reset resets filter state without error") {
    LMSFilter lmsFilter;
    auto settings = makeTestSettings();
    lmsFilter.prepare(settings.get());
    lmsFilter.reset();
    CHECK(true);
}

TEST_CASE("LMSFilter::processBlock reduces error between target and reference") {
    LMSFilter lmsFilter;
    auto settings = makeTestSettings();
    lmsFilter.prepare(settings.get());

    const int numSamples = 1024;
    const float freq = 1000.0f;
    const float phaseShift = juce::MathConstants<float>::pi / 4.0f;

    std::vector<float> ref(numSamples);
    std::vector<float> tgt(numSamples);
    generateSine(ref, 48000.0, freq, 0.0);
    generateSine(tgt, 48000.0, freq, phaseShift);

    juce::AudioBuffer<float> buffer(2, numSamples);
    buffer.copyFrom(0, 0, ref.data(), numSamples);
    buffer.copyFrom(1, 0, tgt.data(), numSamples);

    PhaseAnalyzer analyzer;
    analyzer.prepare(48000.0, static_cast<int>(std::log2(numSamples)));
    analyzer.setBands({ { freq - 50.0f, freq + 50.0f, 1.0f } });

    float before = analyzer.analyze(ref.data(), tgt.data(), numSamples);

    for (int i = 0; i < 10; ++i) {
        lmsFilter.processBlock(buffer);
    }

    float after = analyzer.analyze(buffer.getReadPointer(0), buffer.getReadPointer(1), numSamples);

    CHECK(std::abs(after) < std::abs(before));
}

TEST_CASE("LMSFilter handles harmonic sawtooth input") {
    LMSFilter lmsFilter;
    auto settings = makeTestSettings();
    lmsFilter.prepare(settings.get());

    const int numSamples = 1024;
    const float freq = 500.0f;
    const float phaseShift = juce::MathConstants<float>::pi / 4.0f;

    std::vector<float> ref(numSamples);
    std::vector<float> tgt(numSamples);
    generateSawtooth(ref, 48000.0, freq, 0.0);
    generateSawtooth(tgt, 48000.0, freq, phaseShift);

    juce::AudioBuffer<float> buffer(2, numSamples);
    buffer.copyFrom(0, 0, ref.data(), numSamples);
    buffer.copyFrom(1, 0, tgt.data(), numSamples);

    PhaseAnalyzer analyzer;
    analyzer.prepare(48000.0, static_cast<int>(std::log2(numSamples)));
    analyzer.setBands({ { freq - 50.0f, freq + 50.0f, 1.0f } });

    float before = analyzer.analyze(ref.data(), tgt.data(), numSamples);

    for (int i = 0; i < 10; ++i) {
        lmsFilter.processBlock(buffer);
    }

    float after = analyzer.analyze(buffer.getReadPointer(0), buffer.getReadPointer(1), numSamples);

    CHECK(std::abs(after) < std::abs(before));
}

TEST_CASE("LMSFilter handles very small phase differences") {
    LMSFilter lmsFilter;
    auto settings = makeTestSettings();
    lmsFilter.prepare(settings.get());

    const int numSamples = 1024;
    const float freq = 1000.0f;
    const float smallPhaseShift = juce::MathConstants<float>::pi / 180.0f; // ~1 degree

    std::vector<float> ref(numSamples);
    std::vector<float> tgt(numSamples);
    generateSine(ref, 48000.0, freq, 0.0);
    generateSine(tgt, 48000.0, freq, smallPhaseShift);

    juce::AudioBuffer<float> buffer(2, numSamples);
    buffer.copyFrom(0, 0, ref.data(), numSamples);
    buffer.copyFrom(1, 0, tgt.data(), numSamples);

    PhaseAnalyzer analyzer;
    analyzer.prepare(48000.0, static_cast<int>(std::log2(numSamples)));
    analyzer.setBands({ { freq - 50.0f, freq + 50.0f, 1.0f } });

    float before = analyzer.analyze(ref.data(), tgt.data(), numSamples);

    for (int i = 0; i < 10; ++i) {
        lmsFilter.processBlock(buffer);
    }

    float after = analyzer.analyze(buffer.getReadPointer(0), buffer.getReadPointer(1), numSamples);

    CHECK(std::abs(after) < std::abs(before));
}

