#pragma once
#include <juce_core/juce_core.h>

namespace audio_plugin::core {
struct DelayHistory {
    juce::Array<int> currentDelayValues; // updateCorrelationStats, prepareToPlay, processBlock
    juce::Array<int> previousDelayValues;
};
} // namespace audio_plugin::core
