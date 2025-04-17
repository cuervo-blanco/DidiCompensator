#pragma once

#include <vector>
#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>

namespace audio_plugin::dsp {
class LMSFilter {
public:
    LMSFilter() = default;

    void prepare(double sampleRate);
    void reset();
    void processBlock(juce::AudioBuffer<float>& buffer);
    float processSample(float input, float desired);

private:
    std::vector<float> weights;
    std::vector<float> history;
    float mu = 0.01f;

    float wrapPhase(float phase);
    double fs {44100.0};
};
} // namespace audio_plugin::dsp
