#include "DidiCompensate/DelayProcessor.h"
#include "DidiCompensate/Utilities/PeakFinder.h"
#include "DidiCompensate/Utilities/FrameConfig.h"
#include "DidiCompensate/Settings.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include <algorithm>
#include <vector>

namespace audio_plugin {
DelayProcessor::DelayProcessor() {
}

DelayProcessor::~DelayProcessor() {
}

void DelayProcessor::initialize(audio_settings::Settings* settingsConfig) {
  delaySettings = settingsConfig;

  initializeCompensationSettings();
  initializeAnalysisResults();
  initializeSampleBuffers();
  for(int ch = 0; ch < delaySettings->channelsToAnalyze(); ++ch) {
    enableChannelForAnalysis(ch);
  }
}

void DelayProcessor::initializeCompensationSettings() {
  auto& cS = delaySettings->compensationSettings();
  auto& bS = delaySettings->bufferSettings();

  relativeRingBufferSize = (cS.crossCorrelationWindowSize / bS.bufferSize) + 1;
  cS.minDelaySamples = std::min(cS.minDelaySamples, cS.maxDelaySamples);

}

void DelayProcessor::initializeAnalysisResults() {
  auto& aR = delaySettings->analysisResults();
  auto& cR = aR.correlationResults;
  int inputChannels = delaySettings->inputChannels();

  aR.activeChannelsForAnalysis.resize(inputChannels);

  for(int ch = 0; ch < inputChannels; ch++) {
    aR.activeChannelsForAnalysis.set(ch, false);
    initializeCorrelationResults(cR, ch);
    aR.trackingResults.deltaSamples.set(ch, 0);
  }
}

void DelayProcessor::initializeCorrelationResults(audio_settings::DelayCorrelationResults& results, int channel) {
  for(int delayStep = 0; delayStep < relativeRingBufferSize; delayStep++) {
    insertIntoTwoDimensionalTable(&results.delayResults, channel, delayStep, 0.0f);
    insertIntoTwoDimensionalTable(&results.summedResults, channel, delayStep, 0.0f);
    insertIntoTwoDimensionalTable(&results.correlationResults, channel, delayStep, 0.0f);
    insertIntoTwoDimensionalTable(&results.phaseResults, channel, delayStep, 0.0f);
    insertIntoTwoDimensionalTable(&results.deltaPeakMaxValues, channel, delayStep, 0.0f);
  }
}

void DelayProcessor::initializeSampleBuffers() {
  auto& bS = delaySettings->bufferSettings();
  sampleBuffer.setSize(2, bS.bufferSize * relativeRingBufferSize);
}

void DelayProcessor::enableChannelForAnalysis(int channel) {
  auto& activeChannelsForAnalysis = delaySettings->activeChannelsForAnalysis();
  if(channel >= activeChannelsForAnalysis.size()) {
    activeChannelsForAnalysis.insertMultiple(
      activeChannelsForAnalysis.size(), false, (channel + 1) - activeChannelsForAnalysis.size());
  }
  activeChannelsForAnalysis.set(channel, true);
}

void DelayProcessor::disableChannelForAnalysis(int channel) {
  delaySettings->activeChannelsForAnalysis().set(channel, false);
}

void DelayProcessor::pushBuffer(juce::AudioBuffer<float>* inputData) {
  juce::ignoreUnused(inputData);
}

void DelayProcessor::detectAndUpdatePeaks(int channel) {
  updateGlobalMaxAmplitude(channel);
  updateAverageAmplitude(channel);
}

void DelayProcessor::updateGlobalMaxAmplitude(int channel){
  auto& cS = delaySettings->compensationSettings();
  auto& bS = delaySettings->bufferSettings();
  auto& amplitudeResults = delaySettings->analysisResults().amplitudeResults;
  auto& ringBuffer = delaySettings->ringBuffer();
  delayInSamples = (cS.crossCorrelationWindowSize / 2) + 1;
  auto bufferSize = static_cast<SampleTime>(bS.bufferSize);

  DBG("globalMaxAmplitude size: " << amplitudeResults.globalMaxAmplitude.size());
  DBG("Trying to access channel: " << channel);

  float newPeak = ringBuffer->getMaxAmplitude(channel, static_cast<SampleTime>(delayInSamples), bufferSize, bufferSize);
  float lastPeak = amplitudeResults.globalMaxAmplitude.getUnchecked(channel);

  if (newPeak > lastPeak) {
    amplitudeResults.globalMaxAmplitude.set(channel, newPeak);
  } else if (lastPeak > cS.detectionThreshold) {
    amplitudeResults.globalMaxAmplitude.set(channel, lastPeak - GLOBAL_AMPLITUDE_DECAY);
  }
}

void DelayProcessor::updateAverageAmplitude(int channel){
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

void DelayProcessor::updateInstantaneousPeak(int channel) {
  auto& detectionThreshold = delaySettings->compensationSettings().detectionThreshold;
  auto& amplitudeResults = delaySettings->amplitudeResults();
  auto& globalMaxAmplitude = amplitudeResults.globalMaxAmplitude;

  float peakDetectionThreshold = (globalMaxAmplitude.getUnchecked(channel) * 0.5f) + (detectionThreshold * 0.5f);

  float newPeak = globalMaxAmplitude.getUnchecked(channel);
  if(newPeak > peakDetectionThreshold) {
    amplitudeResults.instantaneousMaxAmplitude.set(channel, newPeak);
  }
}

void DelayProcessor::selectMaxPeakForCrossCorrelation() {
  auto& activeChannelsForAnalysis = delaySettings->analysisResults().activeChannelsForAnalysis;
  auto& instantaneousMaxAmplitude = delaySettings->amplitudeResults().instantaneousMaxAmplitude;

  int bestChannel = findChannelWithMaxPeak(activeChannelsForAnalysis, instantaneousMaxAmplitude);

  if (bestChannel >= 0) {
    applyCrossCorrelation(bestChannel);
  }
}

int DelayProcessor::findChannelWithMaxPeak(
  const juce::Array<bool>& activeChannels,
  const juce::Array<float>& peakAmplitudes){
  float maxPeak = 0.0f;
  int selectedChannel = -1;
  int numChannels = activeChannels.size();
  auto detectionThreshold = delaySettings->compensationSettings().detectionThreshold;

  for (int ch = 0; ch < numChannels; ++ch) {
    if (ch >= peakAmplitudes.size()) {
      DBG("Skipping ch=" << ch << " as instantaneousMaxAmplitude is too small!");
      continue;
    }

    if (activeChannels.getUnchecked(ch)) {
      float peak = peakAmplitudes.getUnchecked(ch);
      if (peak > maxPeak) {
        maxPeak = peak;
        selectedChannel = ch;
      }
    }
  }

  return (maxPeak > detectionThreshold) ? selectedChannel : -1;
}

void DelayProcessor::analyzeAudioChannels() {
  auto& activeChannelsForAnalysis = delaySettings->activeChannelsForAnalysis();
  for(int channel = 0; channel < delaySettings->inputChannels(); ++channel) {
    delaySettings->amplitudeResults().instantaneousMaxAmplitude.set(channel, 0.0f);
    bool isActive = activeChannelsForAnalysis.getUnchecked(channel);
    DBG("Number of channels to analyze:" << activeChannelsForAnalysis.size());

    if(isActive && isFree) {
      detectAndUpdatePeaks(channel);
      updateInstantaneousPeak(channel);
    }
  }
  selectMaxPeakForCrossCorrelation();
}

void DelayProcessor::applyCrossCorrelation(int channel) {
  if(! validateAmplitudeResults(channel))
    return;

  updateReferenceAmplitudes();

  if(shouldPerformCrossCorrelation()) {
    performCrossCorrelation(channel);
    startTimer(50);
  }
}

bool DelayProcessor::validateAmplitudeResults(int channel) {
  if(delaySettings->amplitudeResults().instantaneousMaxAmplitude.size() <= channel) {
    DBG("Error: instantaneousMaxAmplitude does not have enough elements!");
    return false;
  }
  return true;
}

void DelayProcessor::updateReferenceAmplitudes() {
  updateReferenceMaxAmplitude();
  updateReferenceAverageAmplitude();
}

void DelayProcessor::updateReferenceMaxAmplitude(){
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

void DelayProcessor::updateReferenceAverageAmplitude(){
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

bool DelayProcessor::shouldPerformCrossCorrelation() {
  auto& compensationSettings = delaySettings->compensationSettings();
  float referenceMaxAmplitude = delaySettings->ringBuffer()->getMaxAmplitude(
    compensationSettings.referenceTrack,
    delayInSamples,
    static_cast<SampleTime>(delaySettings->bufferSettings().bufferSize),
    static_cast<SampleTime>(delaySettings->bufferSettings().bufferSize));

  return referenceMaxAmplitude > (compensationSettings.detectionThreshold * CROSS_CORRELATION_SENSITIVITY);
}

void DelayProcessor::performCrossCorrelation(int channel) {
  prepareSampleFrames(channel);
  runCrossCorrelationAnalysis();
  handleCrossCorrelationPeaks(channel);
}

void DelayProcessor::prepareSampleFrames(int channel) {
  auto& comp = delaySettings->compensationSettings();
  auto& buf = delaySettings->bufferSettings();
  auto& ring = delaySettings->ringBuffer();

  auto referenceOffset = sampleBuffer.getNumSamples();
  auto referenceFrame = createSampleFrame(comp.referenceTrack, referenceOffset);
  auto targetFrame = createSampleFrame(0, 0);

  auto duration = static_cast<SampleTime>(referenceOffset);
  auto map = createReadMap(referenceFrame, targetFrame, duration, std::nullopt);
  auto frame = createReadFrame(map, std::nullopt, nullptr, &sampleBuffer);

  auto size = static_cast<uint64_t>(buf.bufferSize);

  isFree = false;
  ring->readLargerBuffer(frame, size);

  // Read target channel
  frame.firstFrameMap.sourceFrame.channel = channel;
  frame.firstFrameMap.destinationFrame.channel = 1;
  ring->readLargerBuffer(frame, size);
}

void DelayProcessor::runCrossCorrelationAnalysis() {
  normalizeAudioBuffer(&sampleBuffer);

  computeCrossCorrelationVectorized(
    &sampleBuffer,
    delaySettings->compensationSettings().maxDelaySamples);
}

void DelayProcessor::handleCrossCorrelationPeaks(int channel) {
  std::vector<int> peaks;
  peakFinder.findPeaks(crossCorrelationResultsVector, peaks, false);
  extractPeakInformation(crossCorrelationResultsVector, peaks);

  if (peakAmplitudeDifferencePercentage > PEAK_DETECTION_THRESHOLD) {
    insertCorrelationObservation(
      channel,
      peakAmplitudeDifferencePercentage,
      DEFAULT_STATISTICAL_WEIGHT,
      static_cast<float>(primaryPeakOffset));
  }
}

void DelayProcessor::normalizeAudioBuffer(juce::AudioBuffer<float>* buffer) {
  for (int channel = 0; channel < buffer->getNumChannels(); ++channel) {
    float gain = computeNormalizationGain(buffer, channel);
    buffer->applyGain(channel, 0, buffer->getNumSamples(), gain);
  }
}

float DelayProcessor::computeNormalizationGain(juce::AudioBuffer<float>* buffer, int channel) {
  float maxSample = 0.0f;
  float minSample = 0.0f;

  for (int i = 0; i < buffer->getNumSamples(); ++i) {
    float sample = buffer->getSample(channel, i);
    if (sample > maxSample) maxSample = sample;
    if (sample < minSample) minSample = sample;
  }

  float normalizationFactor = (maxSample > -minSample)
    ? 1.0f / maxSample
    : 1.0f / (-minSample);

  return normalizationFactor;
}

void DelayProcessor::computeCrossCorrelation(juce::AudioBuffer<float>* buffer, int maxDelaySamples, bool normalize) {
  if (normalize) {
    normalizeAudioBuffer(buffer);
  }
  const int numSamples = buffer->getNumSamples();
  const float* reference = buffer->getReadPointer(0);
  const float* target = buffer->getReadPointer(1);

  crossCorrelationResults.clear();

  for (int delay = -maxDelaySamples; delay < maxDelaySamples; ++delay) {
    float correlation = computeCorrelationAtDelay(reference, target, numSamples, delay);
    crossCorrelationResults.add(correlation);
  }
}

void DelayProcessor::computeCrossCorrelationVectorized(juce::AudioBuffer<float>* buffer, int maxDelaySamples, bool normalize) {
  if (normalize) {
    normalizeAudioBuffer(buffer);
  }
  const int numSamples = buffer->getNumSamples();
  const float* reference = buffer->getReadPointer(0);
  const float* target = buffer->getReadPointer(1);

  crossCorrelationResultsVector.clear();

  for (int delay = -maxDelaySamples; delay < maxDelaySamples; ++delay) {
    float correlation = computeCorrelationAtDelay(reference, target, numSamples, delay);
    crossCorrelationResultsVector.push_back(correlation);
  }
}

float DelayProcessor::computeCorrelationAtDelay(const float* ref, const float* tgt, int length, int delay) {
  float sum = 0.0f;

  if (delay < 0) {
    int overlap = length + delay;
    for (int i = 0; i < overlap; ++i) {
      sum += ref[i - delay] * tgt[i];
    }
  } else {
    int overlap = length - delay;
    for (int i = 0; i < overlap; ++i) {
      sum += ref[i] * tgt[i + delay];
    }
  }

  return sum;
}

float DelayProcessor::getDeltaPeak(std::vector<float> inputVector, std::vector<int> outputVector) {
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

float DelayProcessor::getMaximumPeak(std::vector<float> inputVector, std::vector<int> outputVector) {
  float max1 = 0.0f;
  for(size_t i = 0; i < outputVector.size(); ++i) {
    float actVal = inputVector[static_cast<size_t>(outputVector[i])];
    if(actVal > max1) {
      max1 = actVal;
    }
  }
  return max1;
}

void DelayProcessor::extractPeakInformation(std::vector<float> inputVector, std::vector<int> outputVector) {
  float max1 = 0.0f;
  float max2 = 0.0f;
  int pos1 = 0;
  int pos2 = 0;

  for(size_t i = 0; i < outputVector.size(); ++i) {
    float actVal = inputVector[static_cast<size_t>(outputVector[i])];
    if(actVal > max1) {
      max2 = max1;
      pos2 = pos1;
      max1 = actVal;
      pos1 = outputVector[i];
    } else if(actVal > max2) {
      max2 = actVal;
      pos2 = outputVector[i];
    }
  }
  peakAmplitudeDifferencePercentage = ((max1 - max2) * 100) / max1;
  primaryPeakOffset = pos1 - delaySettings->compensationSettings().maxDelaySamples;
  secondaryPeakOffset = pos2 - delaySettings->compensationSettings().maxDelaySamples;
}

void DelayProcessor::timerCallback() {
  isFree = true;
  stopTimer();
}

void DelayProcessor::insertCorrelationObservation(int channel, float correlationValue, float phase, float delayEstimate) {
  bool didInsertIntoExisting = tryUpdateExistingStatisticalEntry(channel, correlationValue, delayEstimate);
  if (!didInsertIntoExisting) {
    insertNewStatisticalEntry(channel, correlationValue, phase, delayEstimate);
  }
  updateTrackingResultsIfBetter(channel);
}

bool DelayProcessor::tryUpdateExistingStatisticalEntry(int channel, float correlation, float delayEstimate) {
  auto& stats = delaySettings->correlationResults();
  bool updated = false;

  for (int i = 0; i < relativeRingBufferSize; ++i) {
    float existingDelay = getValueFromTwoDimensionalTable(&stats.delayResults, channel, i);
    float deltaPeak = getValueFromTwoDimensionalTable(&stats.deltaPeakMaxValues, channel, i);

    float weight = (deltaPeak > 0.0f) ? correlation / deltaPeak : 1.0f;
    bool delayMatch = std::abs(existingDelay - delayEstimate) < 20.0f;

    if (delayMatch) {
      float averagedDelay = (existingDelay + delayEstimate) * 0.5f;
      float averagedCorr = (getValueFromTwoDimensionalTable(&stats.correlationResults, channel, i) + correlation) * 0.5f;
      insertIntoTwoDimensionalTable(&stats.delayResults, channel, i, averagedDelay);
      insertIntoTwoDimensionalTable(&stats.correlationResults, channel, i, averagedCorr);

      float newDeltaPeak = std::max(deltaPeak, correlation - 0.0001f);
      insertIntoTwoDimensionalTable(&stats.deltaPeakMaxValues, channel, i, newDeltaPeak);

      float summed = getValueFromTwoDimensionalTable(&stats.summedResults, channel, i);
      if (summed < 10.0f) {
        insertIntoTwoDimensionalTable(&stats.summedResults, channel, i, summed + weight);
      }

      updated = true;
    } else {
      float summed = getValueFromTwoDimensionalTable(&stats.summedResults, channel, i);
      if (summed > 0.0f) {
        insertIntoTwoDimensionalTable(&stats.summedResults, channel, i, summed - weight);
      }
    }
  }

  return updated;
}

void DelayProcessor::insertNewStatisticalEntry(int channel, float correlation, float phase, float delayEstimate) {
  auto& stats = delaySettings->correlationResults();

  float minSum = std::numeric_limits<float>::max();
  int targetIndex = 0;

  for (int i = 1; i < relativeRingBufferSize; ++i) {
    float sum = getValueFromTwoDimensionalTable(&stats.summedResults, channel, i);
    if (sum < minSum) {
      minSum = sum;
      targetIndex = i;
    }
  }

  insertIntoTwoDimensionalTable(&stats.correlationResults, channel, targetIndex, correlation);
  insertIntoTwoDimensionalTable(&stats.phaseResults, channel, targetIndex, phase);
  insertIntoTwoDimensionalTable(&stats.summedResults, channel, targetIndex, 1.0f);
  insertIntoTwoDimensionalTable(&stats.delayResults, channel, targetIndex, delayEstimate);
}

void DelayProcessor::updateTrackingResultsIfBetter(int channel) {
  auto& stats = delaySettings->correlationResults();
  auto& tracking = delaySettings->trackingResults();
  auto& comp = delaySettings->compensationSettings();

  float maxSum = 0.0f;
  float winningCorrelation = 0.0f;
  float winningDelay = 0.0f;

  for (int i = 0; i < relativeRingBufferSize; ++i) {
    float sum = getValueFromTwoDimensionalTable(&stats.summedResults, channel, i);
    if (sum > maxSum) {
      maxSum = sum;
      winningCorrelation = getValueFromTwoDimensionalTable(&stats.correlationResults, channel, i);
      winningDelay = getValueFromTwoDimensionalTable(&stats.delayResults, channel, i);
    }
  }

  float currentSum = stats.correlationSums.getUnchecked(channel);
  if (maxSum > currentSum) {
    tracking.deltaSamples.set(channel, static_cast<int>(winningDelay));
    updateTrackingDelaysFromSamples(channel);
    stats.correlationSums.set(channel, currentSum <= 3.0f ? currentSum + 0.5f : currentSum);
  }

  juce::ignoreUnused(winningCorrelation);
  DBG("Winning correlation: " << winningCorrelation);

}

void DelayProcessor::updateTrackingDelaysFromSamples(int currentChannel) {
  auto& stats = delaySettings->correlationResults();
  auto& tracking = delaySettings->trackingResults();
  auto& comp = delaySettings->compensationSettings();

  int minDelay = 800;
  int maxDelay = 0;

  for (int i = 1; i < tracking.deltaSamples.size(); ++i) {
    int delay = tracking.deltaSamples.getUnchecked(i);
    minDelay = std::min(minDelay, delay);
    maxDelay = std::max(maxDelay, delay);
  }

  if (comp.minDelaySamples > minDelay || comp.minDelaySamples < minDelay - 20) {
    comp.minDelaySamples = minDelay;
  }

  if (comp.minDelaySamples < 0) {
    tracking.activeDelaySamples.set(0, std::abs(comp.minDelaySamples));
    for (int i = 1; i < tracking.deltaSamples.size(); ++i) {
      int delay = std::abs(tracking.deltaSamples.getUnchecked(i) - comp.minDelaySamples);
      tracking.activeDelaySamples.set(i, delay);
    }
  } else {
    tracking.activeDelaySamples.set(0, 0);
    for (int i = 1; i < tracking.deltaSamples.size(); ++i) {
      tracking.activeDelaySamples.set(i, tracking.deltaSamples.getUnchecked(i));
    }
  }

  std::cout << currentChannel << "    " << comp.minDelaySamples
            << "    countSum: " << stats.correlationSums.getUnchecked(currentChannel)
            << "    DelayRef: " << tracking.activeDelaySamples.getUnchecked(0)
            << "    Delaychannel: " << tracking.activeDelaySamples.getUnchecked(currentChannel)
            << "\n";
}
} // namespace audio_plugin
