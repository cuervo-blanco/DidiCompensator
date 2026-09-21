#pragma once

#include <juce_core/juce_core.h>

namespace didi_compensator::core {
/**
 * Per-channel delay targets and currently applied delays.
 *
 * Owned exclusively by AlignmentEngine. The planner returns targets by value;
 * only the engine writes target and applied delays.
 */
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
} // namespace didi_compensator::core
