#include <gtest/gtest.h>
#include "DidiCompensate/DelayProcessor.h"

class MockRingBuffer {
public:
  float getMaxAmplitude(int channel, int delayInSamples, int bufferSize1, int bufferSize2) {
    juce::ignoreUnused(channel, delayInSamples, bufferSize1, bufferSize2);
      return 0.8f;
  }
  float getAverageAmplitude(int channel, int windowSize1, int windowSize2, int bufferSize) {
      juce::ignoreUnused(channel, windowSize1, windowSize2, bufferSize);
      return 0.4f; 
  }
};

class DelayProcessorTest : public ::testing::Test {
protected:
  DelayProcessor processor;
  Settings settings;

  void SetUp() override {
    settings.inputChannels = 2;
    settings.bufferSettings.bufferSize = 1024;
    settings.compensationSettings.crossCorrelationWindowSize = 512;
    settings.compensationSettings.detectionThreshold = 0.2f;

    processor.initialize(&settings);
  }
};

TEST_F(DelayProcessorTest, DetectsNewPeakAndUpdatesGlobalMax) {
  processor.analyzeAudioChannels();
  EXPECT_GT(settings.analysisResults.amplitudeResults.globalMaxAmplitude.getUnchecked(0), 0.8f); 
}

TEST_F(DelayProcessorTest, ReducesPeakWhenNoNewPeakIsDetected) {
  settings.analysisResults.amplitudeResults.globalMaxAmplitude.set(0, 0.8f);
  processor.analyzeAudioChannels();

  // Peak should decay
  EXPECT_LT(settings.analysisResults.amplitudeResults.globalMaxAmplitude.getUnchecked(0), 0.8f); 
}

TEST_F(DelayProcessorTest, UpdatesInstantaneousMaxWhenThresholdIsCrossed) {
  settings.analysisResults.amplitudeResults.globalMaxAmplitude.set(0, 1.0f);
  processor.analyzeAudioChannels();

  // Instantaneous peak detected
  EXPECT_GT(settings.analysisResults.amplitudeResults.instantaneousMaxAmplitude.getUnchecked(0), 0.0f); 
}

TEST_F(DelayProcessorTest, ComputesSmoothedAverageAmplitude) {
  settings.analysisResults.amplitudeResults.averageAmplitude.set(0, 0.5f);
  processor.analyzeAudioChannels();

  // Should be smoothed
  EXPECT_NEAR(settings.analysisResults.amplitudeResults.averageAmplitude.getUnchecked(0), 0.45f, 0.1f); 
}

TEST_F(DelayProcessorTest, SelectsCorrectPeakForCrossCorrelation) {
  settings.analysisResults.amplitudeResults.instantaneousMaxAmplitude.set(0, 0.8f);
  settings.analysisResults.amplitudeResults.instantaneousMaxAmplitude.set(1, 0.9f);

  processor.analyzeAudioChannels();
  
  EXPECT_EQ(settings.analysisResults.activeChannelsForAnalysis.getUnchecked(1), true);
}

