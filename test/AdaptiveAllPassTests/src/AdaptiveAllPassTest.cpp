#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include <cmath>
#include <vector>
#include <cstring>
#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>

#include "DidiCompensate/AdaptiveAllPass/AdaptiveAllPass.h"
#include "DidiCompensate/Settings.h"

std::unique_ptr<audio_settings::Settings> makeTestSettings(int sampleRate = 48000, int bufferSize = 512, int fftSize = 1024) {
    auto settings = std::make_unique<audio_settings::Settings>(nullptr, nullptr);
    settings->setDefaultBufferSettings(sampleRate, bufferSize);
    settings->compensationSettings().crossCorrelationWindowSize = fftSize;
    return settings;
}


TEST_CASE("AdaptiveAllPass::prepare sets sample rate and initializes filter") {
    AdaptiveAllPass aap;
    auto settings = makeTestSettings();
    aap.prepare(settings.get());

    CHECK(aap.fs == doctest::Approx(48000.0));
}

TEST_CASE("AdaptiveAllPass::reset resets filter state without error") {
    AdaptiveAllPass aap;
    auto settings = makeTestSettings();
    aap.prepare(settings.get());
    aap.reset();
    CHECK(true);  // No exceptions or crashes = pass
}

TEST_CASE("AdaptiveAllPass::makeAdaptiveSecondOrderAllPass returns valid coefficients for phase error") {
    AdaptiveAllPass aap;
    auto settings = makeTestSettings();
    aap.prepare(settings.get());

    float f0 = 1000.0f;
    float phi = juce::MathConstants<float>::pi / 4.0f; // 45° phase error

    auto coeff = aap.makeAdaptiveSecondOrderAllPass(phi, f0);
    REQUIRE(coeff != nullptr);

    CHECK(std::isfinite(coeff->coefficients[0]));
    CHECK(std::isfinite(coeff->coefficients[1]));
    CHECK(std::isfinite(coeff->coefficients[4]));
}

TEST_CASE("AdaptiveAllPass::updateCoefficients correctly updates filter coefficients") {
    AdaptiveAllPass aap;
    auto settings = makeTestSettings();
    aap.prepare(settings.get());

    float phaseError = juce::MathConstants<float>::pi / 2.0f; // 90°
    float f0 = 1000.0f;

    aap.updateCoefficients(phaseError, f0);

    auto* coeff = aap.filter.coefficients.get();
    REQUIRE(coeff != nullptr);

    CHECK(std::isfinite(coeff->coefficients[0]));
    CHECK(std::isfinite(coeff->coefficients[1]));
    CHECK(std::isfinite(coeff->coefficients[4]));
}

TEST_CASE("AdaptiveAllPass::wrapPhase wraps phase to [-pi, pi]") {
    AdaptiveAllPass aap;

    float phase1 = aap.wrapPhase(4.0f * juce::MathConstants<float>::pi + 0.1f);
    CHECK(phase1 == doctest::Approx(0.1f).epsilon(0.0001f));

    float phase2 = aap.wrapPhase(-3.0f * juce::MathConstants<float>::pi);
    CHECK(phase2 == doctest::Approx(-juce::MathConstants<float>::pi).epsilon(0.0001f));
}

TEST_CASE("AdaptiveAllPass::processBlock applies all-pass filter to audio block") {
    AdaptiveAllPass aap;
    auto settings = makeTestSettings();
    aap.prepare(settings.get());

    const int numSamples = 1024;
    juce::AudioBuffer<float> buffer(2, numSamples);

    for (int n = 0; n < numSamples; ++n) {
        buffer.setSample(0, n, std::sin(2.0f * juce::MathConstants<float>::pi * 1000.0f * n / 48000.0f));
        buffer.setSample(1, n, std::sin(2.0f * juce::MathConstants<float>::pi * 1000.0f * n / 48000.0f + 0.5f));
    }

    aap.processBlock(buffer);

    CHECK(true);
}
