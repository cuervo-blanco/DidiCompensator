#pragma once

#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

#include "PhaseAnalyzer.h"
/**
 *  @brief First‑order fractional‑delay adaptive all‑pass filter.
 *
 *  After sample‑accurate delay compensation, small residual (sub‑sample)
 *  misalignment shows up as a broadband phase offset.  A first‑order
 *  all‑pass is the lightest‑weight way to realise a fractional delay of
 *  ±0.5 samples and therefore linearise the phase response over most of the
 *  audio band.  Each channel owns its own filter instance so coefficients can
 *  be updated independently.
 */
namespace audio_settings { 
    struct Settings; 
}
 
class AdaptiveAllPass {
public:
    void prepare(audio_settings::Settings* settingsConfig);
    void reset();
    void updateCoefficients (float phaseDiffRad, float referenceFrequency = 1000.0f);
    void processBlock (juce::AudioBuffer<float>& buffer);

    float phaseToFractionalDelay (float phaseDiffRad, float referenceFrequency) const;
    void resizeFilters (int numChannels, int newOrder);

    PhaseAnalyzer phaseAnalyzer;
    float wrapPhase(float phase);
    juce::dsp::IIR::Coefficients<float>::Ptr makeAdaptiveSecondOrderAllPass(float phaseError, float f0) const;
    double fs { 44100.0 };
    juce::dsp::IIR::Filter<float> filter;
    audio_settings::Settings* filterSettings { nullptr };

private:
};
