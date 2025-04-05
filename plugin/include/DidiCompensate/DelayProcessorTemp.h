#pragma once

#include "Settings.h"
#include "Visualizer.h"
#include "Utilities/PeakFinder.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

namespace audio_settings {
struct DelayCorrelationResults;
}

namespace audio_plugin {
class TestDelayProcessor;

class DelayProcessor : public juce::Component, public juce::Timer {
  public:
  DelayProcessor();
  ~DelayProcessor() override;
  static constexpr float CROSS_CORRELATION_SENSITIVITY = 0.8f;
  static constexpr float PEAK_DETECTION_THRESHOLD = 7.0f;
  static constexpr float GLOBAL_AMPLITUDE_DECAY = 0.0005f;
  static constexpr float DEFAULT_STATISTICAL_WEIGHT = 1.0f;

  //void initialize(audio_settings::Settings* setupSettings);
  //void timerCallback() override;

  //void enableChannelForAnalysis(int channel);
  //void disableChannelForAnalysis(int channel);
  //void pushBuffer(juce::AudioBuffer<float>* inputData);

  //float getDeltaPeak(std::vector<float> inputVector, std::vector<int> outputVector);
  //float getMaximumPeak(std::vector<float> inputVector, std::vector<int> outputVector);
  //void extractPeakInformation(std::vector<float> inputVector, std::vector<int> outputVector);
  //void insertCorrelationObservation(int channel, float correlationValue, float phase, float delayEstimate);

  //void analyzeAudioChannels();
  //void applyCrossCorrelation(int channel);
  //void normalizeAudioBuffer(juce::AudioBuffer<float>* sampleBuffer);
  //void computeCrossCorrelation(juce::AudioBuffer<float>* sampleBuffer, int maxDelayInSamples, bool normalize = false);
  //void computeCrossCorrelationVectorized(juce::AudioBuffer<float>* sampleBuffer, int maxDelayInSamples, bool normalize = false);

  //void insertIntoTwoDimensionalTable(juce::Array<float>* table, int channel, int delayStep, float value) {
    //table->set((channel * relativeRingBufferSize) + delayStep, value);
  //}
  //float getValueFromTwoDimensionalTable(juce::Array<float>* table, int channel, int cycle) {
    //return table->getUnchecked((channel * relativeRingBufferSize) + cycle);
  //}

  //audio_settings::Settings* getDelaySettings() const {
    //return delaySettings;
  //}
  //void setRelativeRingBufferSize(int newRelativeBufferSize) {
    //relativeRingBufferSize = newRelativeBufferSize;
  //}
  //int getRelativeRingBufferSize() const;
  //bool isChannelEnabledForAnalysis(int channel) const;

  private:
  //JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DelayProcessor)

  //friend class TestDelayProcessor;

  //void initializeCompensationSettings();
  //void initializeAnalysisResults();
  //void initializeCorrelationResults(audio_settings::DelayCorrelationResults& results, int channel);
  //void initializeSampleBuffers();

  //void detectAndUpdatePeaks(int channel);
  //void updateInstantaneousPeak(int channel);
  //void updateGlobalMaxAmplitude(int channel);
  //void updateAverageAmplitude(int channel);

  //void updateReferenceMaxAmplitude();
  //void updateReferenceAverageAmplitude();

  //void selectMaxPeakForCrossCorrelation();
  //int findChannelWithMaxPeak(const juce::Array<bool>& activeChannels, const juce::Array<float>& peakAmplitudes);

  //void prepareSampleFrames(int channel);
  //void runCrossCorrelationAnalysis();
  //void handleCrossCorrelationPeaks(int channel);

  //bool validateAmplitudeResults(int channel);
  //void updateReferenceAmplitudes();
  //bool shouldPerformCrossCorrelation();
  //void performCrossCorrelation(int channel);

  //float computeNormalizationGain(juce::AudioBuffer<float>* buffer, int channel);
  //float computeCorrelationAtDelay(const float* ref, const float* tgt, int length, int delay);

  //bool tryUpdateExistingStatisticalEntry(int channel, float correlation, float delayEstimate);
  //void insertNewStatisticalEntry(int channel, float correlation, float phase, float delayEstimate);
  //void updateTrackingResultsIfBetter(int channel);
  //void updateTrackingDelaysFromSamples(int currentChannel);

  //juce::AudioBuffer<float> sampleBuffer;
  //juce::Array<float> crossCorrelationResults;
  //std::vector<float> crossCorrelationResultsVector;

  //int delayInSamples;
  //PeakFinder peakFinder;

  //float peakAmplitudeDifferencePercentage;
  //int primaryPeakOffset;
  //int secondaryPeakOffset;

  //int relativeRingBufferSize;
  //bool isFree { true };

  //audio_settings::Settings* delaySettings;
};
} // namespace audio_plugin

