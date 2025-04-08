#include <doctest/doctest.h>

#include "DidiCompensate/AdaptiveFilter/AllPassFilter.h"
#include "DidiCompensate/Settings.h"
#include "TestUtils.h"

#include <juce_audio_basics/juce_audio_basics.h>

TEST_CASE("AllPassFilter basic initialization") {
    AllPassFilter allpassFilter;
    auto dummySettings = makeTestSettings();

    CHECK_NOTHROW(allpassFilter.prepare(dummySettings.get()));
    CHECK_NOTHROW(allpassFilter.reset());
}

TEST_CASE("AllPassFilter updates coefficients") {
    AllPassFilter allpassFilter;
    auto dummySettings = makeTestSettings();

    allpassFilter.prepare(dummySettings.get());

    // Try applying a moderate phase offset
    CHECK_NOTHROW(allpassFilter.updateCoefficients(juce::MathConstants<float>::pi / 4, 1000.0f));
}

TEST_CASE("AllPassFilter processes audio buffer") {
    AllPassFilter allpassFilter;
    auto dummySettings = makeTestSettings();

    allpassFilter.prepare(dummySettings.get());
    allpassFilter.updateCoefficients(juce::MathConstants<float>::pi / 3.0f, 1000.0f);

    const int numSamples = 128;
    juce::AudioBuffer<float> buffer(2, numSamples);
    buffer.clear();

    // Put an impulse in channel 1 to test filtering
    buffer.setSample(1, 0, 1.0f);

    CHECK(buffer.getSample(1, 0) == doctest::Approx(1.0f));

    allpassFilter.processBlock(1, buffer);

    bool hasNonZero = false;
    for (int i = 1; i < numSamples; ++i) {
        if (std::abs(buffer.getSample(1, i)) > 1e-6f) {
            hasNonZero = true;
            break;
        }
    }

    CHECK(hasNonZero);
}

TEST_CASE("AllPassFilter handles no phase shift") {
    AllPassFilter allpassFilter;
    auto dummySettings = makeTestSettings();

    allpassFilter.prepare(dummySettings.get());
    allpassFilter.updateCoefficients(0.0f, 1000.0f); // should produce no effect

    juce::AudioBuffer<float> buffer(2, 64);
    buffer.clear();
    buffer.setSample(1, 0, 1.0f);

    allpassFilter.processBlock(1, buffer);

    CHECK(std::abs(buffer.getSample(1, 0)) > 0.1f);
}

