#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>

#include "DidiCompensate/AdaptiveFilter/LMSFilter.h"
#include "DidiCompensate/Settings.h"

#include <cmath>

void LMSFilter::prepare(audio_settings::Settings* settingsConfig) {
    filterSettings = settingsConfig;
    fs = filterSettings->bufferSettings().sampleRate;

    auto order = 64.0f;
    mu = 0.001f;
    weights.assign(static_cast<size_t>(order), 0.0f);
    history.assign(static_cast<size_t>(order), 0.0f);

    reset();
}

void LMSFilter::reset() {
    std::fill(weights.begin(), weights.end(), 0.0f);
    std::fill(history.begin(), history.end(), 0.0f);
}

float LMSFilter::processSample(float input, float desired) {
    // Shift history
    for(size_t i = static_cast<size_t>(history.size()) - 1; i > 0; --i) {
        history[i] = history[i - 1];
    }
    history[0] = input;

    // Estimate output
    float y = 0.0f;
    for(size_t i = 0; i < static_cast<size_t>(weights.size()); ++i) {
        y += weights[i] * history[i];
    }

    // Calculate error
    float e = desired - y;

    // Update weights
    for(size_t i = 0; i < static_cast<size_t>(weights.size()); ++i) {
        weights[i] += mu * e * history[i];
    }

    return y;
}

void LMSFilter::processBlock(juce::AudioBuffer<float>& buffer) {
    auto* ref = buffer.getReadPointer(0);
    auto* tgt = buffer.getReadPointer(1);
    auto* out = buffer.getWritePointer(1);
    int numSamples = buffer.getNumSamples();

    for(int i = 0; i < numSamples; ++i) {
        out[i] = processSample(tgt[i], ref[i]);
    }
}

float LMSFilter::wrapPhase(float phase) {
    while(phase <= -juce::MathConstants<float>::pi)
        phase += 2.0f * juce::MathConstants<float>::pi;
    while(phase > juce::MathConstants<float>::pi)
        phase -= 2.0f * juce::MathConstants<float>::pi;
    return phase;
}
