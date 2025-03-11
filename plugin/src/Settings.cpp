#include "DidiCompensate/Settings.h"

Settings::Settings(RingBuffer* ringBufferSystem)
    : didiCompensationSettings({0.05f, true, 0, 500, 0, 800, 4096}),
      didiBufferSettings({512, 44100, {44100, 48000}, {256, 512, 1024}}),
      didiInputChannels(2),
      didiOutputChannels(2),
      didiRingBuffer(ringBufferSystem) {}

Settings::~Settings() {}

DelayCompensationSettings& Settings::compensationSettings() {
    return didiCompensationSettings;
}

AudioBufferSettings& Settings::bufferSettings() {
    return didiBufferSettings;
}

AudioDeviceConfig& Settings::deviceConfig() {
    return didiDeviceConfig;
}

DelayAnalysisResults& Settings::analysisResults() {
    return didiAnalysisResults;
}

DelayAmplitudeResults& Settings::amplitudeResults() {
    return didiAnalysisResults.amplitudeResults;
}

DelayTrackingResults& Settings::trackingResults() {
    return didiAnalysisResults.trackingResults;
}

DelayCorrelationResults& Settings::correlationResults() {
    return didiAnalysisResults.correlationResults;
}

juce::Array<bool>& Settings::activeChannelsForAnalysis() {
    return didiAnalysisResults.activeChannelsForAnalysis;
}

int& Settings::inputChannels() {
    return didiInputChannels;
}

int& Settings::outputChannels() {
    return didiOutputChannels;
}

RingBuffer*& Settings::ringBuffer() {
    return didiRingBuffer;
}

