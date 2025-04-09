#include "DidiCompensate/DelayProcessor/CorrelationTracker.h"
#include "DidiCompensate/Settings.h"

namespace audio_plugin {

void CorrelationTracker::initialize(audio_settings::Settings* settings, int ringBufferSize){
    delaySettings = settings;
    relativeRingBufferSize = ringBufferSize;

    auto& results = delaySettings->correlationResults();
    int  numCh = delaySettings->inputChannels();

    for (int ch = 0; ch < numCh; ++ch){
        for (int delayStep = 0; delayStep < relativeRingBufferSize; ++delayStep){
            insertIntoTwoDimensionalTable(&results.delayResults, ch, delayStep, 0.0f);
            insertIntoTwoDimensionalTable(&results.summedResults, ch, delayStep, 0.0f);
            insertIntoTwoDimensionalTable(&results.correlationResults, ch, delayStep, 0.0f);
            insertIntoTwoDimensionalTable(&results.phaseResults, ch, delayStep, 0.0f);
            insertIntoTwoDimensionalTable(&results.deltaPeakMaxValues, ch, delayStep, 0.0f);
        }

        delaySettings->analysisResults().trackingResults.deltaSamples.set(ch, 0);
    }
    results.correlationSums.resize(numCh);
}


void CorrelationTracker::insertCorrelationObservation(int channel, float correlationValue, float phase, float delayEstimate, float matchThreshold){
  bool didInsertIntoExisting = tryUpdateExistingStatisticalEntry(channel, correlationValue, delayEstimate, matchThreshold);
  if (!didInsertIntoExisting) {
    insertNewStatisticalEntry(channel, correlationValue, phase, delayEstimate);
  }
  updateTrackingResultsIfBetter(channel);
}

bool CorrelationTracker::tryUpdateExistingStatisticalEntry(int channel, float correlation, float delayEstimate, float matchThreshold) {
  auto& stats = delaySettings->correlationResults();
  bool updated = false;

  for (int i = 0; i < relativeRingBufferSize; ++i) {
    float existingDelay = getValueFromTwoDimensionalTable(&stats.delayResults, channel, i);
    float deltaPeak = getValueFromTwoDimensionalTable(&stats.deltaPeakMaxValues, channel, i);

    float weight = (deltaPeak > 0.0f) ? correlation / deltaPeak : 1.0f;
    bool delayMatch = std::abs(existingDelay - delayEstimate) < matchThreshold;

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

void CorrelationTracker::insertNewStatisticalEntry(int channel, float correlation, float phase, float delayEstimate) {
  auto& stats = delaySettings->correlationResults();

  float minSum = std::numeric_limits<float>::max();
  int targetIndex = 0;

  for (int i = 0; i < relativeRingBufferSize; ++i) {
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

void CorrelationTracker::updateTrackingResultsIfBetter(int channel){
    auto& stats = delaySettings->correlationResults();
    auto& tracking = delaySettings->trackingResults();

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
    DBG("correlationSums size: " << stats.correlationSums.size());
    DBG("accessing channel index: " << channel);

    float currentSum = stats.correlationSums.getUnchecked(channel);
    if (maxSum > currentSum) {
        tracking.deltaSamples.set(channel, static_cast<int>(winningDelay));
        updateTrackingDelaysFromSamples(channel);
        stats.correlationSums.set(channel, currentSum <= 3.0f ? currentSum + 0.5f : currentSum);
    }

    juce::ignoreUnused(winningCorrelation);
    DBG("Winning correlation: " << winningCorrelation);
}

void CorrelationTracker::updateTrackingDelaysFromSamples(int currentChannel){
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

void CorrelationTracker::insertIntoTwoDimensionalTable(juce::Array<float>* table, int channel, int delayStep, float value){
    table->set((channel * relativeRingBufferSize) + delayStep, value);
}

float CorrelationTracker::getValueFromTwoDimensionalTable(const juce::Array<float>* table, int channel, int cycle) {
    return table->getUnchecked((channel * relativeRingBufferSize) + cycle);
}
} // namespace audio_plugin

