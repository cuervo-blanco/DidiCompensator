#pragma once
#include <juce_core/juce_core.h>
namespace audio_plugin::core {
struct Results {
    juce::Array<float> lagAvgSamples;
    juce::Array<float> peakContrastAvg;
    juce::Array<float> peakContrastMax;
    juce::Array<float> phaseAvg;
    juce::Array<float> slotConfidence;
    juce::Array<int> committedLagSamples;
    juce::Array<bool> channelsEnabledForAnalysis;
};
} // namespace audio_plugin::core
