#pragma once

#include "Settings.h"
#include "Visualizer.h"
#include "Utilities/PeakFinder.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

namespace DidiCompensate {
  struct DelayCorrelationResults;
}

class TestDelayProcessor;

class DelayProcessor : public juce::Component, public juce::Timer {
  public:
  DelayProcessor();
  ~DelayProcessor() override;

  void initialize(Settings* setupSettings);
  void timerCallback() override;

  void enableChannelForAnalysis(int channel);
  void disableChannelForAnalysis(int channel);
  void pushBuffer(juce::AudioBuffer<float>* inputData);

  float getDeltaPeak(std::vector<float> inputVector, std::vector<int> outputVector);
  float getMaximumPeak(std::vector<float> inputVector, std::vector<int> outputVector);
  void extractPeakInformation(std::vector<float> inputVector, std::vector<int> outputVector);
  void insertIntoStatisticalTable(int channel, float correlation, float phase, float delay);

  void analyzeAudioChannels();
  void applyCrossCorrelation(int channel);
  void normalizeAudioBuffer(juce::AudioBuffer<float>* sampleBuffer);
  void computeCrossCorrelation(juce::AudioBuffer<float>* sampleBuffer, int maxDelayInSamples);
  void computeCrossCorrelationVectorized(juce::AudioBuffer<float>* sampleBuffer, int maxDelayInSamples);

  void insertIntoTwoDimensionalTable(juce::Array<float>* table, int channel, int delayStep, float value) {
    table->set((channel * relativeRingBufferSize) + delayStep, value);
  }
  float getValueFromTwoDimensionalTable(juce::Array<float>* table, int channel, int cycle) {
    return table->getUnchecked((channel * relativeRingBufferSize) + cycle);
  }

  Settings* getDelaySettings() const {
    return delaySettings;
  }
  void setRelativeRingBufferSize(int newRelativeBufferSize) {
    relativeRingBufferSize = newRelativeBufferSize;
  }
  int getRelativeRingBufferSize() const;
  bool isChannelEnabledForAnalysis(int channel) const;

  private:
  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DelayProcessor)

  friend class TestDelayProcessor;

  void initializeCompensationSettings();
  void initializeAnalysisResults();
  void initializeCorrelationResults(DidiCompensate::DelayCorrelationResults& results, int channel);
  void initializeSampleBuffers();

  void detectAndUpdatePeaks(int channel);
  void updateInstantaneousPeak(int channel);
  void selectMaxPeakForCrossCorrelation();

  juce::AudioBuffer<float> sampleBuffers;
  juce::Array<float> crossCorrelationResults;
  std::vector<float> crossCorrelationResultsVector;

  int delayInSamples;
  PeakFinder peakFinder;

  int relativeRingBufferSize;

  float crossCorrelationPeakDelta;
  int crossCorrelationPeakPosition1;
  int crossCorrelationPeakPosition2;

  bool isFree { true };

  Settings* delaySettings;
};
