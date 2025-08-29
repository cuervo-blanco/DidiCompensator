#pragma once
#include <juce_core/juce_core.h>
namespace audio_plugin::core {
struct Results {
    juce::Array<float> correlationResults;
    juce::Array<float> phaseResults;
    juce::Array<float> sumResults;
    juce::Array<float> delayResults;
    juce::Array<float> deltaPicoMax;
    juce::Array<int> deltaSamples;
    juce::Array<bool> channelsEnabledForAnalysis;
    int minimumDelayInSamples;
};
} // namespace audio_plugin::core
