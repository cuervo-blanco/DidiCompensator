#pragma once
#include <juce_core/juce_core.h>

namespace audio_plugin::core {
struct DelayState {
    // XCorr,  PluginProcessor
    double sampleRate;
    float detectionThreshold;
    juce::Array<float> instantMaxAmplitude;
    juce::Array<float> maxGlobalAmplitude;
    juce::Array<float> averageAmplitude;
    juce::Array<int> currentDelayValues;
    juce::Array<float> correlationSumIndices;
};
} // namespace audio_plugin::core
