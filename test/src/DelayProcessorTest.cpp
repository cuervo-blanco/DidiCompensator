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

class InitializeDelayProcessorTest : public ::testing::Test {
protected:
  void SetUp() override {
    delayProcessor = std::make_unique<DelayProcessor>();
    settings = std::make_unique<Settings>();
  }
  std::unique_ptr<DelayProcessor> delayProcessor;
  std::unique_ptr<Settings> settings;
};

TEST_F(InitializeDelayProcessorTest, InitializeTest) {
  settings->inputChannels = 2;
  settings->bufferSettings.bufferSize = 256;
  settings->compensationSettings.crossCorrelationWindowSize = 512;
  settings->compensationSettings.detectionThreshold = 0.2f;

  delayProcessor->initialize(settings.get());

  EXPECT_EQ(settings.get(), delayProcessor->getDelaySettings());
  EXPECT_EQ(settings->compensationSettings.minDelaySamples, 
            settings->compensationSettings.maxDelaySamples);
  EXPECT_EQ(settings->analysisResults.activeChannelsForAnalysis.size(), settings->inputChannels);
}
TEST_F(InitializeDelayProcessorTest, InsertIntoTwoDimensionalTableTest) {
    juce::Array<float> testTable;
    int relativeRingBufferSize = 5;
    int channel = 1;
    int delayStep = 2;
    float value = 3.14f;

    delayProcessor->setRelativeRingBufferSize(relativeRingBufferSize);
    testTable.resize(10);

    delayProcessor->insertIntoTwoDimensionalTable(&testTable, channel, delayStep, value);

    int expectedIndex = (channel * relativeRingBufferSize) + delayStep;
    EXPECT_EQ(testTable[expectedIndex], value);
}

class DelayProcessorTest : public ::testing::Test {
protected:
  DelayProcessor delayProcessor;
  Settings settings;

  void SetUp() override {
  settings.inputChannels = 2;
  settings.bufferSettings.bufferSize = 256;
  settings.compensationSettings.crossCorrelationWindowSize = 512;
  settings.compensationSettings.detectionThreshold = 0.2f;

  delayProcessor.initialize(&settings);
  }
};

TEST_F(DelayProcessorTest, DetectsNewPeakAndUpdatesGlobalMax) {
  delayProcessor.analyzeAudioChannels();
  EXPECT_GT(settings.analysisResults.amplitudeResults.globalMaxAmplitude.getUnchecked(0), 0.8f); 
}

TEST_F(DelayProcessorTest, ReducesPeakWhenNoNewPeakIsDetected) {
  settings.analysisResults.amplitudeResults.globalMaxAmplitude.set(0, 0.8f);
  delayProcessor.analyzeAudioChannels();
  EXPECT_LT(settings.analysisResults.amplitudeResults.globalMaxAmplitude.getUnchecked(0), 0.8f); 
}

TEST_F(DelayProcessorTest, UpdatesInstantaneousMaxWhenThresholdIsCrossed) {
  settings.analysisResults.amplitudeResults.globalMaxAmplitude.set(0, 1.0f);
  delayProcessor.analyzeAudioChannels();
  EXPECT_GT(settings.analysisResults.amplitudeResults.instantaneousMaxAmplitude.getUnchecked(0), 0.0f); 
}

TEST_F(DelayProcessorTest, ComputesSmoothedAverageAmplitude) {
  settings.analysisResults.amplitudeResults.averageAmplitude.set(0, 0.5f);
  delayProcessor.analyzeAudioChannels();

  // Should be smoothed
  EXPECT_NEAR(settings.analysisResults.amplitudeResults.averageAmplitude.getUnchecked(0), 0.45f, 0.1f); 
}

TEST_F(DelayProcessorTest, SelectsCorrectPeakForCrossCorrelation) {
  settings.analysisResults.amplitudeResults.instantaneousMaxAmplitude.set(0, 0.8f);
  settings.analysisResults.amplitudeResults.instantaneousMaxAmplitude.set(1, 0.9f);

  delayProcessor.analyzeAudioChannels();
  
  EXPECT_EQ(settings.analysisResults.activeChannelsForAnalysis.getUnchecked(1), true);
}

