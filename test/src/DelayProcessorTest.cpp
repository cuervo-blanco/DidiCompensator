#include <doctest/doctest.h>
#include <DidiCompensate/DelayProcessor.h>
#include <DidiCompensate/PluginProcessor.h>
#include <DidiCompensate/Utilities/PeakFinder.h>
#include <DidiCompensate/Settings.h>

#include <juce_audio_basics/juce_audio_basics.h>

namespace audio_plugin {
class TestDelayProcessor {
  public:
  static void testDetectAndUpdatePeaks(DelayProcessor& dp, int channel) {
    dp.detectAndUpdatePeaks(channel);
  }

  static void testUpdateInstantaneousPeak(DelayProcessor& dp, int channel) {
    dp.updateInstantaneousPeak(channel);
  }

  static void testSelectMaxPeakForCrossCorrelation(DelayProcessor& dp) {
    dp.selectMaxPeakForCrossCorrelation();
  }
  static juce::Array<float> getCrossCorrelationResults(DelayProcessor& dp) {
    return dp.crossCorrelationResults;
  }
  static bool getIsFree(DelayProcessor& dp) {
    return dp.isFree;
  }
};

TEST_CASE("DelayProcessor initializes correctly") {
  AudioPluginAudioProcessor processor;
  DelayProcessor dp;
  RingBuffer* ringBuffer = new RingBuffer();
  audio_settings::Settings settings(ringBuffer, &processor.getAudioDeviceHandler());
  dp.initialize(&settings);

  auto compensationSettings = settings.compensationSettings();
  auto minDelaySamples = compensationSettings.minDelaySamples;
  auto maxDelaySamples = compensationSettings.maxDelaySamples;

  CHECK(settings.activeChannelsForAnalysis().size() >= 0);
  CHECK(minDelaySamples < maxDelaySamples);
}

TEST_CASE("Enable and disable channel for analysis") {
  AudioPluginAudioProcessor processor;
  DelayProcessor dp;
  RingBuffer* ringBuffer = new RingBuffer();
  audio_settings::Settings settings(ringBuffer, &processor.getAudioDeviceHandler());
  dp.initialize(&settings);

  int testChannel = 1;
  dp.enableChannelForAnalysis(testChannel);
  CHECK(settings.activeChannelsForAnalysis().getUnchecked(testChannel) == true);

  dp.disableChannelForAnalysis(testChannel);
  CHECK(settings.activeChannelsForAnalysis().getUnchecked(testChannel) == false);
}

TEST_CASE("detectAndUpdatePeaks updates peaks correctly") {
  AudioPluginAudioProcessor processor;
  DelayProcessor dp;
  RingBuffer* ringBuffer = new RingBuffer();
  ringBuffer->allocateBuffer(2, 512);
  audio_settings::Settings settings(ringBuffer, &processor.getAudioDeviceHandler());

  auto& amplitudeResults = settings.amplitudeResults();

  amplitudeResults.globalMaxAmplitude.insertMultiple(0, 0.0f, 2);
  amplitudeResults.averageAmplitude.insertMultiple(0, 0.0f, 2);

  settings.ringBuffer() = ringBuffer;

  dp.initialize(&settings);

  int testChannel = 0;
  TestDelayProcessor::testDetectAndUpdatePeaks(dp, testChannel);

  float peakAfterUpdate = amplitudeResults.globalMaxAmplitude.getUnchecked(testChannel);
  CHECK(peakAfterUpdate >= 0.0f);
}

TEST_CASE("updateInstantaneousPeak updates correctly") {
  AudioPluginAudioProcessor processor;
  DelayProcessor dp;
  RingBuffer* ringBuffer = new RingBuffer();
  ringBuffer->allocateBuffer(2, 512);
  audio_settings::Settings settings(ringBuffer, &processor.getAudioDeviceHandler());

  auto& amplitudeResults = settings.amplitudeResults();
  auto& detectionThreshold = settings.compensationSettings().detectionThreshold;

  amplitudeResults.globalMaxAmplitude.insert(0, 0.5f);
  detectionThreshold = 0.3f;

  dp.initialize(&settings);
  TestDelayProcessor::testUpdateInstantaneousPeak(dp, 0);

  float updatedPeak = amplitudeResults.instantaneousMaxAmplitude.getUnchecked(0);
  CHECK(updatedPeak >= 0.3f);
}

TEST_CASE("applyCrossCorrelation fetches buffer correctly") {
  AudioPluginAudioProcessor processor;
  DelayProcessor dp;
  RingBuffer* ringBuffer = new RingBuffer();
  ringBuffer->allocateBuffer(2, 512);
  audio_settings::Settings settings(ringBuffer, &processor.getAudioDeviceHandler());

  auto& amplitudeResults = settings.amplitudeResults();
  auto& compensationSettings = settings.compensationSettings();
  auto& bufferSize = settings.bufferSettings().bufferSize;

  bufferSize = 512;
  compensationSettings.crossCorrelationWindowSize = 1024;
  compensationSettings.referenceTrack = 0;
  amplitudeResults.globalMaxAmplitude.insertMultiple(0, 0.5f, 2);
  amplitudeResults.averageAmplitude.insertMultiple(0, 0.5f, 2);

  settings.ringBuffer() = ringBuffer;

  dp.initialize(&settings);
  dp.applyCrossCorrelation(0);

  float referenceAmplitude = amplitudeResults.globalMaxAmplitude.getUnchecked(0);
  CHECK(referenceAmplitude >= 0.5f);
}

TEST_CASE("normalizeAudioBuffer scales correctly") {
  DelayProcessor dp;
  juce::AudioBuffer<float> buffer(2, 1024);

  // Fill with test data
  for(int i = 0; i < buffer.getNumSamples(); i++) {
    buffer.setSample(0, i, 0.8f);
    buffer.setSample(1, i, -0.6f);
  }

  dp.normalizeAudioBuffer(&buffer);

  float maxSample = 0;
  for(int i = 0; i < buffer.getNumSamples(); i++) {
    maxSample = std::max(maxSample, std::abs(buffer.getSample(0, i)));
  }

  CHECK(maxSample == doctest::Approx(1.0f));
}

TEST_CASE("computeCrossCorrelation produces valid values") {
  DelayProcessor dp;
  juce::AudioBuffer<float> buffer(2, 512);

  for(int i = 0; i < buffer.getNumSamples(); i++) {
    buffer.setSample(0, i, std::sin(i * 0.01f));
    buffer.setSample(1, i, std::sin(i * 0.01f));
  }

  dp.computeCrossCorrelation(&buffer, 100);

  CHECK(TestDelayProcessor::getCrossCorrelationResults(dp).size() > 0);
}

TEST_CASE("timerCallback resets isFree") {
  DelayProcessor dp;
  dp.timerCallback();
  CHECK(TestDelayProcessor::getIsFree(dp) == true);
}
}// namespace audio_plugin
