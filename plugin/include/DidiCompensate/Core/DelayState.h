#pragma once
#include <juce_core/juce_core.h>

namespace audio_plugin::core {
struct DelayState {
    // PluginProcessor, Visu
    bool compensationEnabled {true};
    juce::Array<int> previousDelayValues;

    // XCorr,Visu, PluginProcessor
    juce::Array<float> instantMaxAmplitude;
    float detectionThreshold;
    juce::Array<float> maxGlobalAmplitude;
    juce::Array<float> averageAmplitude;
    juce::Array<int> currentDelayValues;
    juce::Array<float> correlationSumIndices;
    double sampleRate;

    // PluginProcessor, Visu
    int inChannels;
    int referenceTrack;
    int numInterpolationSamples;

    //XCorr, Visu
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
