#pragma once

#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>
#include "DidiCompensate/Settings.h"

class AllPassFilter {
public:
    void prepare(audio_settings::Settings* settingsConfig);
    void reset();
    void processBlock(int channel, juce::AudioBuffer<float>& buffer);
    void updateCoefficients(float phaseOffsetRad, float referenceFrequency);

private:
    juce::dsp::IIR::Filter<float> filter;
    audio_settings::Settings* filterSettings { nullptr };
    double fs { 44100.0 };

    juce::dsp::IIR::Coefficients<float>::Ptr makeSecondOrderAllPass(float phaseOffsetRad, float f0) const;
    float wrapPhase(float phase);
};

