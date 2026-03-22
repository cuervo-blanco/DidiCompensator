#pragma once

#include <juce_core/juce_core.h>

namespace audio_plugin::core {
struct DelayHistory {
    void resize(int channelCount)
    {
        targetDelaySamples.resize(channelCount);
        appliedDelaySamples.resize(channelCount);

        for(int channel = 0; channel < channelCount; ++channel) {
            targetDelaySamples.set(channel, 0.0f);
            appliedDelaySamples.set(channel, 0.0f);
        }
    }

    juce::Array<float> targetDelaySamples;
    juce::Array<float> appliedDelaySamples;
};
} // namespace audio_plugin::core
