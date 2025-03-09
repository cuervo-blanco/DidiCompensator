#pragma once

#include "RayRingBuffer.h"
#include "AudioDeviceManager.h"

#include <juce_core/juce_core.h>
#include <memory>

class RMRingBuffer;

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
    std::unique_ptr<RMRingBuffer> buffer;

    RingBuffer(size_t size)
        : buffer(std::make_unique<RMRingBuffer>(size)) {}
};
*/

class Settings {
  /*
  DelayCompensationSettings compensationSettings;
  DelayAnalysisResults analysisResults;
  AudioBufferSettings bufferSettings;
  AudioDeviceConfig deviceConfig;
  RingBuffer ringBuffer;
  */

  public:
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

  RMRingBuffer* ringBuffer;

  private:
};
