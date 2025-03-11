#include "DidiCompensate/Settings.h"

Settings::Settings(RingBuffer* ringBufferSystem)
  : didiCompensationSettings({ 0.05f, true, 0, 500, 0, 800, 4096 }),
    didiBufferSettings({ 512, 44100,{ 44100, 48000 }, { 256, 512, 1024 } }),
    didiInputChannels(2),
    didiOutputChannels(2),
    didiChannelsToAnalyze(2),
    didiRingBuffer(ringBufferSystem) {}

Settings::~Settings() {}

void Settings::setDefaultResults() {
  for(int ch = 0; ch < didiInputChannels; ch++) {
    trackingResults().activeDelaySamples.set(ch, 0);
    trackingResults().previousDelaySamples.set(ch, 0);

    amplitudeResults().instantaneousMaxAmplitude.set(ch, compensationSettings().detectionThreshold);
    amplitudeResults().globalMaxAmplitude.set(ch, compensationSettings().detectionThreshold);
    amplitudeResults().averageAmplitude.set(ch, 0.0f);

    correlationResults().correlationSums.set(ch, 0.0f);
  }
}

void Settings::setDefaultBufferSettings(double sampleRate, int samplesPerBlock) {
  bufferSettings().bufferSize = samplesPerBlock;
  bufferSettings().sampleRate = static_cast<int>(sampleRate);
}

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

int& Settings::channelsToAnalyze() {
  return didiChannelsToAnalyze;
}

RingBuffer*& Settings::ringBuffer() {
  return didiRingBuffer;
}
