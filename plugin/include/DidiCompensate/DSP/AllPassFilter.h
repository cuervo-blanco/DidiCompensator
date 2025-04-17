#pragma once

#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>
#include "DidiCompensate/core/DelayState.h"

namespace audio_plugin::dsp {
class AllPassFilter {
public:
    void prepare(double sampleRate);
    void reset();
    void processBlock(int channel, juce::AudioBuffer<float>& buffer);
    void updateCoefficients(float phaseOffsetRad, float referenceFrequency);

private:
    juce::dsp::IIR::Filter<float> filter;
    core::DelayState* filterSettings {nullptr};
    double fs {44100.0};

    juce::dsp::IIR::Coefficients<float>::Ptr makeSecondOrderAllPass(float phaseOffsetRad, float f0) const;
    float wrapPhase(float phase);
};
} // namespace audio_plugin::dsp
