#pragma once

#include "RingBuffer.h"
#include "DeviceManager.h"

#include <juce_core/juce_core.h>
#include <memory>

class RingBuffer;

namespace DidiCompensate {

struct DelayCompensationSettings {
  float detectionThreshold { 0.0f };
  bool compensationActive { true };
  int referenceTrack { 0 };
  int interpolationSamples { 0 };
  int minDelaySamples { 0 };
  int maxDelaySamples { 0 };
  int crossCorrelationWindowSize { 0 };
};

struct DelayAmplitudeResults {
  juce::Array<float> instantaneousMaxAmplitude;
  juce::Array<float> globalMaxAmplitude;
  juce::Array<float> averageAmplitude;
};

struct DelayTrackingResults {
  juce::Array<int> activeDelaySamples;
  juce::Array<int> previousDelaySamples;
  juce::Array<int> deltaSamples;
};

struct DelayCorrelationResults {
  juce::Array<float> correlationSums;
  juce::Array<float> correlationResults;
  juce::Array<float> phaseResults;
  juce::Array<float> summedResults;
  juce::Array<float> delayResults;
  juce::Array<float> deltaPeakMaxValues;
};

struct DelayAnalysisResults {
  DelayAmplitudeResults amplitudeResults;
  DelayTrackingResults trackingResults;
  DelayCorrelationResults correlationResults;
  juce::Array<bool> activeChannelsForAnalysis;
};

struct AudioBufferSettings {
  int bufferSize { 0 };
  int sampleRate { 44100 };
  juce::Array<int> availableSampleRates;
  juce::Array<int> availableBufferSizes;

};

struct AudioDeviceConfig {
  int inputDeviceIndex { 0 };
  int outputDeviceIndex { 0 };

  juce::StringArray availableAudioDevices;

  juce::AudioDeviceManager* deviceManager = nullptr;

  AudioDeviceConfig() = default;
};
} // namespace DidiCompensate

class Settings {
  public:
  Settings(RingBuffer* ringBufferSystem, AudioDeviceHandler* audioDeviceHandler);
  ~Settings();

  DidiCompensate::DelayCompensationSettings& compensationSettings();
  DidiCompensate::AudioBufferSettings& bufferSettings();
  DidiCompensate::AudioDeviceConfig& deviceConfig();
  DidiCompensate::DelayAnalysisResults& analysisResults();

  DidiCompensate::DelayAmplitudeResults& amplitudeResults();
  DidiCompensate::DelayTrackingResults& trackingResults();
  DidiCompensate::DelayCorrelationResults& correlationResults();
  juce::Array<bool>& activeChannelsForAnalysis();

  void setDefaultResults();
  void setDefaultBufferSettings(double sampleRate, int samplesPerBlock);
  void setDeviceConfig(juce::AudioDeviceManager& deviceManager);

  int& inputChannels();
  int& outputChannels();
  int& channelsToAnalyze();

  [[nodiscard]] RingBuffer*& ringBuffer();

  private:
  void initializeDeviceConfig(juce::AudioDeviceManager* deviceManager);
  void initializeBufferSettings();
  void updateDeviceIndices();
  void validateChannelCounts();

  DidiCompensate::DelayCompensationSettings didiCompensationSettings;
  DidiCompensate::AudioBufferSettings didiBufferSettings;
  DidiCompensate::AudioDeviceConfig didiDeviceConfig;
  DidiCompensate::DelayAnalysisResults didiAnalysisResults;

  int didiInputChannels;
  int didiOutputChannels;
  int didiChannelsToAnalyze;

  AudioDeviceHandler* didiDeviceHandler;
  RingBuffer* didiRingBuffer;
};
