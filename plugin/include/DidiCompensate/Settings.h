#pragma once

#include "RingBuffer.h"
#include "DeviceManager.h"

#include <juce_core/juce_core.h>
#include <memory>

class RingBuffer;

struct DelayCompensationSettings {
  float detectionThreshold { 0.0f };
  bool compensationActive { true };
  int referenceTrack { 0 };
  int interpolationSamples { 0 };
  int minDelaySamples { 0 };
  int crossCorrelationWindowSize { 0 };
  int maxDelaySamples { 0 };
};
struct DelayAnalysisResults {
  juce::Array<float> instantaneousMaxAmplitude;
  juce::Array<float> globalMaxAmplitude;
  juce::Array<float> averageAmplitude;

  juce::Array<int> activeDelaySamples;
  juce::Array<int> previousDelaySamples;

  juce::Array<float> correlationSums;

  juce::Array<float> correlationResults;
  juce::Array<float> phaseResults;
  juce::Array<float> summedResults;
  juce::Array<float> delayResults;
  juce::Array<float> deltaPeakMaxValues;
  juce::Array<int> deltaSamples;

  juce::Array<bool> activeTracksForAnalysis;
};

struct AudioBufferSettings {
  int bufferSize { 0 };
  int sampleRate { 44100 };
  juce::Array<int> availableSampleRates;
  juce::StringArray availableSampleRatesStr;
  juce::Array<int> availableBufferSizes;
  juce::StringArray availableBufferSizesStr;
};

struct AudioDeviceConfig {
  int inputDeviceIndex { 0 };
  int outputDeviceIndex { 0 };

  juce::StringArray availableAudioDevices;

  std::unique_ptr<juce::AudioDeviceManager> deviceManager;

  AudioDeviceConfig()
    : deviceManager (std::make_unique<juce::AudioDeviceManager>()) {}
};

/*
struct RingBuffer {
    std::unique_ptr<RingBuffer> buffer;

    RingBuffer(size_t size)
        : buffer(std::make_unique<RingBuffer>(size)) {}
};
*/

class Settings {
  public:

  /*
  DelayCompensationSettings compensationSettings;
  DelayAnalysisResults analysisResults;
  AudioBufferSettings bufferSettings;
  AudioDeviceConfig deviceConfig;
  RingBuffer ringBuffer;
  */
    
  float detectionThreshold { 0.0f };
  bool compensationActive { true };
  int referenceTrack { 0 };
  int interpolationSamples { 0 };
  int minDelaySamples { 0 };
  int crossCorrelationWindowSize { 0 };
  int maxDelaySamples { 0 };

  int bufferSize { 0 };
  int sampleRate { 44100 };
  juce::Array<int> availableSampleRates;
  juce::Array<int> availableBufferSizes;

  juce::Array<float> instantaneousMaxAmplitude;
  juce::Array<float> globalMaxAmplitude;
  juce::Array<float> averageAmplitude;

  juce::Array<int> activeDelaySamples;
  juce::Array<int> previousDelaySamples;

  juce::Array<float> correlationSums;
  juce::Array<float> correlationResults;
  juce::Array<float> phaseResults;
  juce::Array<float> summedResults;
  juce::Array<float> delayResults;
  juce::Array<float> deltaPeakMaxValues;
  juce::Array<int> deltaSamples;

  juce::Array<bool> activeChannelsForAnalysis;

  int inputDeviceIndex { 0 };
  int outputDeviceIndex { 0 };

  juce::StringArray availableAudioDevices;

  juce::AudioDeviceManager* deviceManager;

  int inputChannels;
  int outputChannels;

  RingBuffer* ringBuffer;

  void initialize(RingBuffer* initialBuffer);

  private:
};
