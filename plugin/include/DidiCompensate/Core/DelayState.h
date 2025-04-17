#pragma once
#include <juce_core/juce_core.h>

namespace audio_plugin::core {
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
} // namespace audio_plugin::core
