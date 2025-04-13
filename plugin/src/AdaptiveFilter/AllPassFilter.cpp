#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>

#include "DidiCompensate/AdaptiveFilter/AllPassFilter.h"
#include "DidiCompensate/Settings.h"

#include <cmath>

void AllPassFilter::prepare(audio_settings::Settings* settingsConfig) {
    filterSettings = settingsConfig;
    fs = filterSettings->bufferSettings().sampleRate;

    constexpr float defaultFreq = 1000.0f;
    filter.coefficients = juce::dsp::IIR::Coefficients<float>::makeAllPass(fs, defaultFreq);
    reset();
}

void AllPassFilter::reset() {
    filter.reset();
}

juce::dsp::IIR::Coefficients<float>::Ptr AllPassFilter::makeSecondOrderAllPass(float phaseOffsetRad, float f0) const {
    if(std::abs(phaseOffsetRad) < 1e-3f || ! std::isfinite(phaseOffsetRad))
        return nullptr;

    const float omega = 2.0f * juce::MathConstants<float>::pi * f0 / static_cast<float>(fs);

    const float phi = std::abs(phaseOffsetRad);
    const float Q = juce::jlimit(0.1f, 10.0f, juce::MathConstants<float>::pi / phi);

    const float alpha = std::sin(omega) / (2.0f * Q);
    const float cosw0 = std::cos(omega);

    float b0 = 1.0f - alpha;
    float b1 = -2.0f * cosw0;
    float b2 = 1.0f + alpha;
    float a0 = 1.0f + alpha;
    float a1 = -2.0f * cosw0;
    float a2 = 1.0f - alpha;

    return new juce::dsp::IIR::Coefficients<float>(b0 / a0, b1 / a0, b2 / a0, 1.0f, a1 / a0, a2 / a0);
}

void AllPassFilter::updateCoefficients(float phaseOffsetRad, float referenceFrequency) {
    const float omega = 2.0f * juce::MathConstants<float>::pi * referenceFrequency / static_cast<float>(fs);
    const float wrappedShift = -wrapPhase(phaseOffsetRad);

    if(auto coeff = makeSecondOrderAllPass(wrappedShift, omega))
        filter.coefficients = coeff;
}

void AllPassFilter::processBlock(int channel, juce::AudioBuffer<float>& buffer) {
    juce::dsp::AudioBlock<float> block(buffer);
    auto singleChannelBlock = block.getSingleChannelBlock(static_cast<size_t>(channel));
    juce::dsp::ProcessContextReplacing<float> context(singleChannelBlock);
    filter.process(context);
}

float AllPassFilter::wrapPhase(float phase) {
    while(phase <= -juce::MathConstants<float>::pi)
        phase += 2.0f * juce::MathConstants<float>::pi;
    while(phase > juce::MathConstants<float>::pi)
        phase -= 2.0f * juce::MathConstants<float>::pi;
    return phase;
}
