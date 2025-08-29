#pragma once
#include <juce_core/juce_core.h>
namespace audio_plugin::core {
struct AmplitudeStats {
    juce::Array<float> instantMaxAmplitude;
    juce::Array<float> maxGlobalAmplitude;
    juce::Array<float> averageAmplitude;
};
} // namespace audio_plugin::core
