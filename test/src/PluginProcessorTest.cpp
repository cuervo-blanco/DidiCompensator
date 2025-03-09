#include <DidiCompensate/PluginProcessor.h>
#include <DidiCompensate/RingBuffer.h>
#include <DidiCompensate/Settings.h>

#include <gtest/gtest.h>

namespace audio_plugin_test {
TEST(AudioProcessor, ConstructorTest) {
  audio_plugin::AudioPluginAudioProcessor processor{};
  Settings didiSettings = processor.didiSettings;
  RingBuffer* ringBufferSystem = &processor.ringBuffer;

  EXPECT_EQ(didiSettings.detectionThreshold, 0.05f);
  EXPECT_EQ(didiSettings.referenceTrack, 0);
  EXPECT_EQ(didiSettings.interpolationSamples, 500);
  EXPECT_EQ(didiSettings.inputChannels, 2);
  EXPECT_EQ(didiSettings.outputChannels, 2);
  EXPECT_EQ(didiSettings.crossCorrelationWindowSize, 4096);
  EXPECT_EQ(didiSettings.maxDelaySamples,  800);
  EXPECT_EQ(didiSettings.ringBuffer, ringBufferSystem);
}
}  // namespace audio_plugin_test

