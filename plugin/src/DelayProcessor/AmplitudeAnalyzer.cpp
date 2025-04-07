// AmplitudeAnalyzer.cpp
#include "DidiCompensate/DelayProcessor/AmplitudeAnalyzer.h"
#include "DidiCompensate/Settings.h"

namespace audio_plugin {

void AmplitudeAnalyzer::initialize(audio_settings::Settings* settings) {
    delaySettings = settings;
}

void AmplitudeAnalyzer::updateGlobalMaxAmplitude(int channel) {
  auto& cS = delaySettings->compensationSettings();
  auto& bS = delaySettings->bufferSettings();
  auto& amplitudeResults = delaySettings->analysisResults().amplitudeResults;
  auto& ringBuffer = delaySettings->ringBuffer();
  delayInSamples = (cS.crossCorrelationWindowSize / 2) + 1;
  auto bufferSize = static_cast<SampleTime>(bS.bufferSize);

  DBG("globalMaxAmplitude size: " << amplitudeResults.globalMaxAmplitude.size());
  DBG("Trying to access channel: " << channel);

  float newPeak = ringBuffer->getMaxAmplitude(channel, delayInSamples, bufferSize, bufferSize);
  float lastPeak = amplitudeResults.globalMaxAmplitude.getUnchecked(channel);

  if (newPeak > lastPeak) {
    amplitudeResults.globalMaxAmplitude.set(channel, newPeak);
  } else if (lastPeak > cS.detectionThreshold) {
    amplitudeResults.globalMaxAmplitude.set(channel, lastPeak - GLOBAL_AMPLITUDE_DECAY);
  }
}

void AmplitudeAnalyzer::updateAverageAmplitude(int channel) {
  auto& cS = delaySettings->compensationSettings();
  auto& bS = delaySettings->bufferSettings();
  auto& amplitudeResults = delaySettings->analysisResults().amplitudeResults;
  auto& ringBuffer = delaySettings->ringBuffer();
  auto bufferSize = static_cast<SampleTime>(bS.bufferSize);

  float currentAvgAmplitude = ringBuffer->getAverageAmplitude(
    channel, cS.crossCorrelationWindowSize, static_cast<SampleTime>(cS.crossCorrelationWindowSize), bufferSize);

  float previousAvgAmplitude = amplitudeResults.averageAmplitude.getUnchecked(channel);

  if (std::abs(previousAvgAmplitude) > PeakFinder::EPS) {
    amplitudeResults.averageAmplitude.set(channel, (previousAvgAmplitude + currentAvgAmplitude) / 2);
  } else {
    amplitudeResults.averageAmplitude.set(channel, currentAvgAmplitude);
  }
}

void AmplitudeAnalyzer::updateInstantaneousPeak(int channel) {
  auto& detectionThreshold = delaySettings->compensationSettings().detectionThreshold;
  auto& amplitudeResults = delaySettings->amplitudeResults();
  auto& globalMaxAmplitude = amplitudeResults.globalMaxAmplitude;

  float peakDetectionThreshold = (globalMaxAmplitude.getUnchecked(channel) * 0.5f) + (detectionThreshold * 0.5f);

  float newPeak = globalMaxAmplitude.getUnchecked(channel);
  if(newPeak > peakDetectionThreshold) {
    amplitudeResults.instantaneousMaxAmplitude.set(channel, newPeak);
  }
}

int AmplitudeAnalyzer::findChannelWithMaxPeak(const juce::Array<bool>& activeChannels) {
    const auto& inst = delaySettings->amplitudeResults().instantaneousMaxAmplitude;
    float detection  = delaySettings->compensationSettings().detectionThreshold;

    float maxPeak = 0.0f;
    int   bestCh  = -1;

    for (int ch = 0; ch < activeChannels.size(); ++ch) {
        if (!activeChannels[ch]) {
          continue;          // not enabled
        }
        if (ch >= inst.size()) {
          continue;          // safety
        }
        float peak = inst[ch];
        if (peak > maxPeak) {
            maxPeak = peak;
            bestCh  = ch;
        }
    }
    return (maxPeak > detection) ? bestCh : -1;
}


bool AmplitudeAnalyzer::validateAmplitudeResults(int channel) {
  if(delaySettings->amplitudeResults().instantaneousMaxAmplitude.size() <= channel) {
    DBG("Error: instantaneousMaxAmplitude does not have enough elements!");
    return false;
  }
  return true;
}

void AmplitudeAnalyzer::updateReferenceAmplitudes() {
  updateReferenceMaxAmplitude();
  updateReferenceAverageAmplitude();
}

void AmplitudeAnalyzer::updateReferenceMaxAmplitude(){
  auto& compSettings = delaySettings->compensationSettings();
  auto& bufSettings = delaySettings->bufferSettings();
  auto& ampResults = delaySettings->amplitudeResults();
  auto& ringBuffer = delaySettings->ringBuffer();

  delayInSamples = (compSettings.crossCorrelationWindowSize / 2) + 1;

  float referenceMaxAmplitude = ringBuffer->getMaxAmplitude(
    compSettings.referenceTrack,
    delayInSamples,
    static_cast<SampleTime>(bufSettings.bufferSize),
    static_cast<SampleTime>(bufSettings.bufferSize));

  float previousMaxAmplitude = ampResults.globalMaxAmplitude.getUnchecked(compSettings.referenceTrack);

  if (referenceMaxAmplitude > previousMaxAmplitude) {
    ampResults.globalMaxAmplitude.set(compSettings.referenceTrack, referenceMaxAmplitude);
  } else if (previousMaxAmplitude > compSettings.detectionThreshold) {
    ampResults.globalMaxAmplitude.set(
      compSettings.referenceTrack,
      previousMaxAmplitude - GLOBAL_AMPLITUDE_DECAY);
  }
}

void AmplitudeAnalyzer::updateReferenceAverageAmplitude(){
  auto& compSettings = delaySettings->compensationSettings();
  auto& bufSettings = delaySettings->bufferSettings();
  auto& ampResults = delaySettings->amplitudeResults();
  auto& ringBuffer = delaySettings->ringBuffer();

  float referenceAvgAmplitude = ringBuffer->getAverageAmplitude(
    compSettings.referenceTrack,
    compSettings.crossCorrelationWindowSize,
    static_cast<SampleTime>(compSettings.crossCorrelationWindowSize),
    static_cast<SampleTime>(bufSettings.bufferSize));

  ampResults.averageAmplitude.set(compSettings.referenceTrack, referenceAvgAmplitude);
}

bool AmplitudeAnalyzer::shouldPerformCrossCorrelation() {
  auto& compensationSettings = delaySettings->compensationSettings();
  float referenceMaxAmplitude = delaySettings->ringBuffer()->getMaxAmplitude(
    compensationSettings.referenceTrack,
    delayInSamples,
    static_cast<SampleTime>(delaySettings->bufferSettings().bufferSize),
    static_cast<SampleTime>(delaySettings->bufferSettings().bufferSize));

  return referenceMaxAmplitude > (compensationSettings.detectionThreshold * CROSS_CORRELATION_SENSITIVITY);
}

float AmplitudeAnalyzer::getDeltaPeak(std::vector<float> inputVector, std::vector<int> outputVector) {
  float max1 = 0.0f;
  float max2 = 0.0f;

  for(size_t i = 0; i < outputVector.size(); ++i) {
    float actVal = inputVector[static_cast<size_t>(outputVector[i])];
    if(actVal > max1) {
      max2 = max1;
      max1 = actVal;
    } else if(actVal > max2) {
      max2 = actVal;
    }
  }
  float porc = ((max1 - max2) * 100) / max1;
  return porc;
}

float AmplitudeAnalyzer::getMaximumPeak(std::vector<float> inputVector, std::vector<int> outputVector) {
  float max1 = 0.0f;
  for(size_t i = 0; i < outputVector.size(); ++i) {
    float actVal = inputVector[static_cast<size_t>(outputVector[i])];
    if(actVal > max1) {
      max1 = actVal;
    }
  }
  return max1;
}

} // namespace audio_plugin
