#pragma once

#include <vector>
#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>

namespace audio_settings { 
    struct Settings; 
}

class LMSFilter {
public:
    LMSFilter() = default;

    void prepare(audio_settings::Settings* settingsConfig);
    void reset();
    void processBlock(juce::AudioBuffer<float>& buffer);
    float processSample(float input, float desired);

private:
    std::vector<float> weights;
    std::vector<float> history;
    float mu = 0.01f;

    float wrapPhase(float phase);
    audio_settings::Settings* filterSettings { nullptr };
    double fs { 44100.0 };
};

