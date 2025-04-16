#pragma once
#include <juce_core/juce_core.h>

struct DelayState {
    // Visu, PluginProcessor
    bool compensationEnabled {true};
    // PluginProcessor, Visu
    juce::Array<int> DelaysArrayAnt;

    // XCorr, PluginProcessor
    juce::Array<float> ampMaxInst;
    // XCorr, PluginProcessor, Visu
    float detectionThreshold;
    // XCorr, Visu, PluginProcessor
    juce::Array<float> ampMaxGlob;
    // XCorr, Visu, PluginProcessor
    juce::Array<float> ampProm;
    // XCorr, Visu, PluginProcessor
    juce::Array<int> DelaysArrayAct;
    // XCorr, Visu, PluginProcessor
    juce::Array<float> CorrSumIdx;

    // PluginProcessor
    int inChannels;
    // PluginProcessor, Visu
    int trackRef;
    // PluginProcessor, Visu
    int InterpNumSpls;

    //XCorr, Visu
    juce::Array<float> resultCorr;
    // XCorr, Visu
    juce::Array<float> resultFase;
    // XCorr, Visu
    juce::Array<float> resultSum;
    // XCorr, Visu
    juce::Array<float> resultDly;
    // XCorr
    juce::Array<float> deltaPicoMax;
    // XCorr, Visu
    juce::Array<int> deltaSamples;
    // XCorr, Visu
    juce::Array<bool> pistasActivasParaAnalisis;
    // XCorr, Visu
    int MinDlySplVal;
};
struct DelayAnalysisState {
    // Control Flags & Settings
    bool compensationEnabled {true};
    float detectionThreshold = 0.05f;
    int inputChannelCount = 0;
    int referenceChannel = 0;
    int interpolationSampleCount = 500;

    // Amplitude Analysis
    juce::Array<float> peakInstant; // formerly ampMaxInst
    juce::Array<float> peakSmoothed; // formerly ampMaxGlob
    juce::Array<float> amplitudeMean; // formerly ampProm

    // Delay Tracking
    juce::Array<int> delayPrevious; // formerly DelaysArrayAnt
    juce::Array<int> delayCurrent; // formerly DelaysArrayAct
    juce::Array<int> rawDelaySamples; // formerly deltaSamples
    int minObservedDelay = 800; // formerly MinDlySplVal

    // Cross-Correlation Grids
    juce::Array<float> correlationScores; // formerly resultCorr
    juce::Array<float> phaseOffsets; // formerly resultFase
    juce::Array<float> correlationVotes; // formerly resultSum
    juce::Array<float> delayEstimates; // formerly resultDly
    juce::Array<float> peakSharpness; // formerly deltaPicoMax
    juce::Array<float> scoreStability; // formerly CorrSumIdx

    // Channel State
    juce::Array<bool> channelEnabled; // formerly pistasActivasParaAnalisis
};
