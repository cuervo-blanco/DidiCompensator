#include <DidiCompensate/PluginProcessor.h>
#include <DidiCompensate/RingBuffer.h>
#include <DidiCompensate/Settings.h>

#include <gtest/gtest.h>

namespace audio_plugin_test {

class AudioProcessorTest : public ::testing::Test {
  protected:

  audio_plugin::AudioPluginAudioProcessor processor{};
  Settings didiSettings = processor.didiSettings;
  RingBuffer* ringBufferSystem = &processor.ringBuffer;
  juce::AudioDeviceManager* audioDeviceManager = &processor.deviceManager;
  DelayCompensationSettings compensationSettings = didiSettings.compensationSettings;

  void SetUp() override {
  }
  void TearDown() override {
  }
};

  TEST_F(AudioProcessorTest, ConstructorTest) {
    EXPECT_EQ(compensationSettings.detectionThreshold, 0.05f);
    EXPECT_EQ(compensationSettings.referenceTrack, 0);
    EXPECT_EQ(compensationSettings.interpolationSamples, 500);
    EXPECT_EQ(compensationSettings.crossCorrelationWindowSize, 4096);
    EXPECT_EQ(compensationSettings.maxDelaySamples,  800);

    EXPECT_EQ(didiSettings.inputChannels, 2);
    EXPECT_EQ(didiSettings.outputChannels, 2);
    EXPECT_EQ(didiSettings.ringBuffer, ringBufferSystem);
  }
}  // namespace audio_plugin_test

