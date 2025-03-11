#include "DidiCompensate/DelayProcessor.h"
#include "DidiCompensate/PeakFinder.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include <algorithm>
#include <vector>

DelayProcessor::DelayProcessor() {
}

DelayProcessor::~DelayProcessor() {
}

void DelayProcessor::initialize (Settings* settingsConfig) {
  delaySettings = settingsConfig;
  auto cS = delaySettings->getCompensationSettings();
  auto bS = delaySettings->getBufferSettings();
  auto aR = delaySettings->getAnalysisResults();
  auto cR = delaySettings->getAnalysisResults().correlationResults;
  auto inputChannels = delaySettings->getInputChannels();

  relativeRingBufferSize = (cS.crossCorrelationWindowSize / bS.bufferSize) + 1;
  cS.minDelaySamples = cS.maxDelaySamples;
  aR.activeChannelsForAnalysis.resize (inputChannels);

  for (int ch = 0; ch < inputChannels; ch++) {
    aR.activeChannelsForAnalysis.set(ch, false);

    for (int delayStep = 0; delayStep < relativeRingBufferSize; delayStep++) {
      insertIntoTwoDimensionalTable(&cR.delayResults, ch, delayStep, 0.0f);
      insertIntoTwoDimensionalTable(&cR.summedResults, ch, delayStep, 0.0f);
      insertIntoTwoDimensionalTable(&cR.correlationResults, ch, delayStep, 0.0f);
      insertIntoTwoDimensionalTable(&cR.phaseResults, ch, delayStep, 0.0f);
      insertIntoTwoDimensionalTable(&cR.deltaPeakMaxValues, ch, delayStep, 0.0f);
    }

    aR.trackingResults.deltaSamples.set(ch, 0);
  }
  sampleBuffers.setSize (2, bS.bufferSize * relativeRingBufferSize);
}

void DelayProcessor::enableChannelForAnalysis (int channel) {
  auto& activeChannelsForAnalysis = delaySettings->getAnalysisResults().activeChannelsForAnalysis;
  if (channel >= activeChannelsForAnalysis.size()) {
      activeChannelsForAnalysis.insertMultiple(
          activeChannelsForAnalysis.size(), false, (channel + 1) - activeChannelsForAnalysis.size()
      );
  }
  delaySettings->analysisResults.activeChannelsForAnalysis.set (channel, true);
}

void DelayProcessor::disableChannelForAnalysis (int channel) {
  delaySettings->analysisResults.activeChannelsForAnalysis.set (channel, false);
}

void DelayProcessor::pushBuffer (juce::AudioBuffer<float>* inputData) {
  juce::ignoreUnused (inputData);
}

void DelayProcessor::detectAndUpdatePeaks(int channel) {
  auto& cS = delaySettings->compensationSettings;
  auto& bS = delaySettings->bufferSettings;
  auto& amplitudeResults = delaySettings->analysisResults.amplitudeResults;
  auto& ringBuffer = delaySettings->ringBuffer;
  delayInSamples = (cS.crossCorrelationWindowSize / 2) + 1;

  DBG("globalMaxAmplitude size: " << amplitudeResults.globalMaxAmplitude.size());
  DBG("Trying to access index: " << channel);

  float newPeak = ringBuffer->getMaxAmplitude(channel, delayInSamples, bS.bufferSize, bS.bufferSize);
  float lastPeak = amplitudeResults.globalMaxAmplitude.getUnchecked(channel);

  if (newPeak > lastPeak) {
      amplitudeResults.globalMaxAmplitude.set(channel, newPeak);
  } else if (lastPeak > cS.detectionThreshold) {
      amplitudeResults.globalMaxAmplitude.set(channel, lastPeak - 0.0005f);
  }

  float currentAvgAmplitude = ringBuffer->getAverageAmplitude(
      channel,cS.crossCorrelationWindowSize, cS.crossCorrelationWindowSize, bS.bufferSize
  );
  float previousAvgAmplitude = amplitudeResults.averageAmplitude.getUnchecked(channel);

  if (std::abs(previousAvgAmplitude) > PeakFinder::EPS) {
      amplitudeResults.averageAmplitude.set(channel, (previousAvgAmplitude + currentAvgAmplitude) / 2);
  } else {
      amplitudeResults.averageAmplitude.set(channel, currentAvgAmplitude);
  }
}

void DelayProcessor::updateInstantenousPeak(int channel) {
    auto& detectionThreshold = delaySettings->compensationSettings.detectionThreshold;
    auto& amplitudeResults = delaySettings->analysisResults.amplitudeResults;
    auto& globalMaxAmplitude = delaySettings->analysisResults.amplitudeResults.globalMaxAmplitude;

    float peakDetectionThreshold = (globalMaxAmplitude.getUnchecked(channel) * 0.5f) +
                         (detectionThreshold * 0.5f);

    float newPeak = globalMaxAmplitude.getUnchecked(channel);
    if (newPeak > peakDetectionThreshold) {
        amplitudeResults.instantaneousMaxAmplitude.set(channel, newPeak);
    }
}

void DelayProcessor::selectMaxPeakForCrossCorrelation() {
  auto& activeChannelsForAnalysis = delaySettings->analysisResults.activeChannelsForAnalysis;
  auto& instantMaxAmplitude = delaySettings->analysisResults.amplitudeResults.instantaneousMaxAmplitude;

  float maxPeak = 0.0f;
  int channel = 0;
  int numChannels = activeChannelsForAnalysis.size();

  for (int ch = 0; ch < numChannels; ++ch) {
      if (ch >= instantMaxAmplitude.size()) {
          DBG("Skipping ch=" << ch << " as instantaneousMaxAmplitude is too small!");
          continue;
      }
      bool isChannelActive = activeChannelsForAnalysis.getUnchecked(ch);
      float currentPeakAmplitude = instantMaxAmplitude.getUnchecked(ch);
      if (isChannelActive && currentPeakAmplitude > maxPeak) {
          maxPeak = currentPeakAmplitude;
          channel = ch;
      }
  }
  if (maxPeak > 0.000f) {
      applyCrossCorrelation(channel);
  }
}

void DelayProcessor::analyzeAudioChannels() {
  for (int channel = 0; channel < delaySettings->inputChannels; ++channel) {
    delaySettings->analysisResults.amplitudeResults.instantaneousMaxAmplitude.set(channel, 0.0f);
    bool isActive = delaySettings->analysisResults.activeChannelsForAnalysis.getUnchecked(channel);

    if (isActive && isFree) {
      detectAndUpdatePeaks(channel);
      updateInstantenousPeak(channel);
    }
  }
  selectMaxPeakForCrossCorrelation();
}

void DelayProcessor::applyCrossCorrelation (int channel) {
  if (delaySettings->analysisResults.amplitudeResults.instantaneousMaxAmplitude.size() <= channel) {
    DBG("Error: instantaneousMaxAmplitude does not have enough elements!");
    return;
  }
  float instantMaxAmplitude = delaySettings->analysisResults.amplitudeResults.instantaneousMaxAmplitude.getUnchecked(channel);
  float averageAmplitude = delaySettings->analysisResults.amplitudeResults.averageAmplitude.getUnchecked (channel);
  juce::ignoreUnused (instantMaxAmplitude);
  juce::ignoreUnused (averageAmplitude);

  delayInSamples = (delaySettings->compensationSettings.crossCorrelationWindowSize / 2) + 1;
  float referenceMaxAmplitude = delaySettings->ringBuffer->getMaxAmplitude(delaySettings->compensationSettings.referenceTrack, delayInSamples, delaySettings->bufferSettings.bufferSize, delaySettings->bufferSettings.bufferSize);
  float previousReferenceMaxAmplitude = delaySettings->analysisResults.amplitudeResults.globalMaxAmplitude.getUnchecked (delaySettings->compensationSettings.referenceTrack);
  if (referenceMaxAmplitude > previousReferenceMaxAmplitude) {
    delaySettings->analysisResults.amplitudeResults.globalMaxAmplitude.set (delaySettings->compensationSettings.referenceTrack, referenceMaxAmplitude);
  } else if (previousReferenceMaxAmplitude > delaySettings->compensationSettings.detectionThreshold) {
    delaySettings->analysisResults.amplitudeResults.globalMaxAmplitude.set (delaySettings->compensationSettings.referenceTrack, previousReferenceMaxAmplitude - 0.0005f);
  }
  float referenceAverageAmplitude = delaySettings->ringBuffer->getAverageAmplitude(delaySettings->compensationSettings.referenceTrack, delaySettings->compensationSettings.crossCorrelationWindowSize, delaySettings->compensationSettings.crossCorrelationWindowSize, delaySettings->bufferSettings.bufferSize);
  delaySettings->analysisResults.amplitudeResults.averageAmplitude.set(delaySettings->compensationSettings.referenceTrack, referenceAverageAmplitude);
  float detectionThresholdAdjusted = (delaySettings->analysisResults.amplitudeResults.globalMaxAmplitude.getUnchecked (delaySettings->compensationSettings.referenceTrack) * 0.8f) + (delaySettings->compensationSettings.detectionThreshold * 0.2f);
  juce::ignoreUnused (detectionThresholdAdjusted);
  if (referenceMaxAmplitude > delaySettings->compensationSettings.detectionThreshold * 0.8f) { // agragar max - prom > 50% max
    isFree = false;
    delaySettings->ringBuffer->fetchLargerBuffer(
      &sampleBuffers,
      static_cast<uint32_t> (delaySettings->bufferSettings.bufferSize),
      static_cast<uint32_t> (sampleBuffers.getNumSamples()),
      sampleBuffers.getNumSamples(),
      delaySettings->compensationSettings.referenceTrack,
      0);
    delaySettings->ringBuffer->fetchLargerBuffer(
      &sampleBuffers,
      static_cast<uint32_t> (delaySettings->bufferSettings.bufferSize),
      static_cast<uint32_t> (sampleBuffers.getNumSamples()),
      sampleBuffers.getNumSamples(),
      channel,
      1);
    normalizeAudioBuffer (&sampleBuffers);

    computeCrossCorrelationVectorized (&sampleBuffers, delaySettings->compensationSettings.maxDelaySamples);

    std::vector<int> out;
    
    peakFinder.findPeaks (crossCorrelationResultsVector, out, false);
    extractPeakInformation (crossCorrelationResultsVector, out);
    if (crossCorrelationPeakDelta > 7) {
      insertIntoStatisticalTable (channel, crossCorrelationPeakDelta, 1.0f, (float) crossCorrelationPeakPosition1);
    }
    startTimer (50);
  }
}

void DelayProcessor::normalizeAudioBuffer (juce::AudioBuffer<float>* sampleBuffer) {
  for (int channel = 0; channel < sampleBuffer->getNumChannels(); channel++) {
    float maxSample = 0;
    float minSample = 0;
    float pico = 0;
    juce::ignoreUnused (pico);

    for (int smpl = 0; smpl < sampleBuffer->getNumSamples(); smpl++) {
      if (sampleBuffer->getSample (channel, smpl) > maxSample) {
        maxSample = sampleBuffer->getSample (channel, smpl);
        if (channel == 1) {
          pico = (float) smpl;
        }
      } else if (sampleBuffer->getSample (channel, smpl) < minSample) {
        minSample = sampleBuffer->getSample (channel, smpl);
        if (channel == 1) {
          pico = (float) smpl;
        }
      }
    }
    if (maxSample > (minSample * -1)) {
      sampleBuffer->applyGain (channel, 0, sampleBuffer->getNumSamples(), 1 / maxSample);
    } else {
      sampleBuffer->applyGain (channel, 0, sampleBuffer->getNumSamples(), 1 / (minSample * -1));
    }
  }
}

void DelayProcessor::computeCrossCorrelation (juce::AudioBuffer<float>* sampleBuffer, int maxDelayInSamples) {
  bool normalizeAudioBuffer = false;
  juce::ignoreUnused();

  if (normalizeAudioBuffer) {
    for (int channel = 0; channel < sampleBuffer->getNumChannels(); channel++) {
      float maxSample = 0;
      float minSample = 0;
      float pico = 0;
      juce::ignoreUnused (pico);

      for (int smpl = 0; smpl < sampleBuffer->getNumSamples(); smpl++) {
        if (sampleBuffer->getSample (channel, smpl) > maxSample) {
          maxSample = sampleBuffer->getSample (channel, smpl);
          if (channel == 1) {
            pico = (float) smpl;
          }
        } else if (sampleBuffer->getSample (channel, smpl) < minSample) {
          minSample = sampleBuffer->getSample (channel, smpl);
          if (channel == 1) {
            pico = (float) smpl;
          }
        }
      }
      if (maxSample > (minSample * -1)) {
        sampleBuffer->applyGain (channel, 0, sampleBuffer->getNumSamples(), 1 / maxSample);
      } else {
        sampleBuffer->applyGain (channel, 0, sampleBuffer->getNumSamples(), 1 / (minSample * -1));
      }
    }
  }

  const float* ptrA = sampleBuffer->getReadPointer (0);
  const float* ptrB = sampleBuffer->getReadPointer (1);

  int numSamples = sampleBuffer->getNumSamples();
  crossCorrelationResults.clear();
  int xsdf = 0;

  for (int posCalc = numSamples - maxDelayInSamples; posCalc < numSamples + maxDelayInSamples; posCalc++) {
    float sum = 0.0f;
    int numCalc = 0;

    if (posCalc <= numSamples) {
      numCalc = posCalc;
      for (int calc = 0; calc < numCalc; calc++) {
        sum += ptrA[calc] * ptrB[(numSamples - numCalc) + calc];
      }
    } else {
      numCalc = numSamples - (posCalc - numSamples);
      for (int calc = 0; calc < numCalc; calc++) {
        sum += ptrA[(numSamples - numCalc) + calc] * ptrB[calc];
      }
    }
    crossCorrelationResults.add (sum);
    xsdf++;
  }
}

void DelayProcessor::computeCrossCorrelationVectorized (juce::AudioBuffer<float>* sampleBuffer, int maxDelayInSamples) {
  bool normalizeAudioBuffer = false;
  crossCorrelationResultsVector.clear();
  juce::ignoreUnused (normalizeAudioBuffer);

  const float* ptrA = sampleBuffer->getReadPointer (0);
  const float* ptrB = sampleBuffer->getReadPointer (1);

  int numSamples = sampleBuffer->getNumSamples();
  crossCorrelationResults.clear();
  int xsdf = 0;

  for (int posCalc = numSamples - maxDelayInSamples; posCalc < numSamples + maxDelayInSamples; posCalc++) {
    float sum = 0.0f;
    int numCalc = 0;

    if (posCalc <= numSamples) {
      numCalc = posCalc;
      for (int calc = 0; calc < numCalc; calc++) {
        sum += ptrA[calc] * ptrB[(numSamples - numCalc) + calc];
      }
    } else {
      numCalc = numSamples - (posCalc - numSamples);
      for (int calc = 0; calc < numCalc; calc++) {
        sum += ptrA[(numSamples - numCalc) + calc] * ptrB[calc];
      }
    }
    crossCorrelationResultsVector.push_back (sum);
    xsdf++;
  }
}

float DelayProcessor::getDeltaPeak (std::vector<float> inputVector, std::vector<int> outputVector) {
  float max1 = 0.0f;
  float max2 = 0.0f;

  for (size_t i = 0; i < outputVector.size(); ++i) {
    float actVal = inputVector[static_cast<size_t> (outputVector[i])];
    if (actVal > max1) {
      max2 = max1;
      max1 = actVal;
    } else if (actVal > max2) {
      max2 = actVal;
    }
  }
  float porc = ((max1 - max2) * 100) / max1;
  return porc;
}

float DelayProcessor::getMaximumPeak (std::vector<float> inputVector, std::vector<int> outputVector) {
  float max1 = 0.0f;
  for (size_t i = 0; i < outputVector.size(); ++i) {
    float actVal = inputVector[static_cast<size_t> (outputVector[i])];
    if (actVal > max1) {
      max1 = actVal;
    }
  }
  return max1;
}

void DelayProcessor::extractPeakInformation (std::vector<float> inputVector, std::vector<int> outputVector) {
  float max1 = 0.0f;
  float max2 = 0.0f;
  int pos1 = 0;
  int pos2 = 0;

  for (size_t i = 0; i < outputVector.size(); ++i) {
    float actVal = inputVector[static_cast<size_t> (outputVector[i])];
    if (actVal > max1) {
      max2 = max1;
      pos2 = pos1;
      max1 = actVal;
      pos1 = outputVector[i];
    } else if (actVal > max2) {
      max2 = actVal;
      pos2 = outputVector[i];
    }
  }
  crossCorrelationPeakDelta = ((max1 - max2) * 100) / max1;
  crossCorrelationPeakPosition1 = pos1 - delaySettings->compensationSettings.maxDelaySamples;
  crossCorrelationPeakPosition2 = pos2 - delaySettings->compensationSettings.maxDelaySamples;
}

void DelayProcessor::timerCallback() {
  isFree = true;
  stopTimer();
}

void DelayProcessor::insertIntoStatisticalTable (int channel, float correlation, float phase, float delayAmount) {
  bool noHubo = true;

  for (int i = 0; i < relativeRingBufferSize; i++) {
    float delayAct = getValueFromTwoDimensionalTable (&delaySettings->analysisResults.correlationResults.delayResults, channel, i);
    float factDeltaPicoMax = 0.0f;

    float deltaPicoMaxAct = getValueFromTwoDimensionalTable (&delaySettings->analysisResults.correlationResults.deltaPeakMaxValues, channel, i);
    if (deltaPicoMaxAct > 0) {
      factDeltaPicoMax = correlation / deltaPicoMaxAct;
    } else
      factDeltaPicoMax = 1.0f;

    if (delayAct - 20 < delayAmount && delayAct + 20 > delayAmount) {
      insertIntoTwoDimensionalTable (&delaySettings->analysisResults.correlationResults.delayResults, channel, i, (delayAct + delayAmount) / 2);
      insertIntoTwoDimensionalTable (&delaySettings->analysisResults.correlationResults.correlationResults, channel, i, (getValueFromTwoDimensionalTable (&delaySettings->analysisResults.correlationResults.correlationResults, channel, i) + correlation) / 2);

      if (deltaPicoMaxAct < correlation) {
        insertIntoTwoDimensionalTable (&delaySettings->analysisResults.correlationResults.deltaPeakMaxValues, channel, i, correlation);
      } else {
        insertIntoTwoDimensionalTable (&delaySettings->analysisResults.correlationResults.deltaPeakMaxValues, channel, i, deltaPicoMaxAct - 0.0001f);
      }

      float resultSumAct = getValueFromTwoDimensionalTable (&delaySettings->analysisResults.correlationResults.summedResults, channel, i);

      if (resultSumAct < 10) {
        insertIntoTwoDimensionalTable (&delaySettings->analysisResults.correlationResults.summedResults, channel, i, resultSumAct + factDeltaPicoMax);
      }

      noHubo = false;
    } else {
      float resSumAct = getValueFromTwoDimensionalTable (&delaySettings->analysisResults.correlationResults.summedResults, channel, i);
      if (resSumAct > 0) {
        insertIntoTwoDimensionalTable (&delaySettings->analysisResults.correlationResults.summedResults, channel, i, resSumAct - factDeltaPicoMax);
      }
    }
  }

  if (noHubo) {
    float sumTemp = 20.0f;
    int pos = 0;
    for (int o = 0 + 1; o < relativeRingBufferSize; o++) {
      float resSumAct = getValueFromTwoDimensionalTable (&delaySettings->analysisResults.correlationResults.summedResults, channel, o);
      if (sumTemp > resSumAct) {
        sumTemp = resSumAct;
        pos = o;
      }
    }

    insertIntoTwoDimensionalTable (&delaySettings->analysisResults.correlationResults.correlationResults, channel, pos, correlation);
    insertIntoTwoDimensionalTable (&delaySettings->analysisResults.correlationResults.phaseResults, channel, pos, phase);
    insertIntoTwoDimensionalTable (&delaySettings->analysisResults.correlationResults.summedResults, channel, pos, 1.0f);
    insertIntoTwoDimensionalTable (&delaySettings->analysisResults.correlationResults.delayResults, channel, pos, delayAmount);
  }

  float coutSum = 0.0f;
  float coutCorr = 0.0f;
  float coutDelay = 0.0f;

  for (int o = 0; o < relativeRingBufferSize; o++) {
    if (getValueFromTwoDimensionalTable (&delaySettings->analysisResults.correlationResults.summedResults, channel, o) > coutSum) {
      coutSum = getValueFromTwoDimensionalTable (&delaySettings->analysisResults.correlationResults.summedResults, channel, o);
      coutCorr = getValueFromTwoDimensionalTable (&delaySettings->analysisResults.correlationResults.correlationResults, channel, o);
      coutDelay = getValueFromTwoDimensionalTable (&delaySettings->analysisResults.correlationResults.delayResults, channel, o);
    }
  }

  float CorrSumIdxCh = delaySettings->analysisResults.correlationResults.correlationSums.getUnchecked (channel);
  if (coutSum > CorrSumIdxCh) {
    delaySettings->analysisResults.trackingResults.deltaSamples.set (channel, static_cast<int> (coutDelay));

    int max = 0;
    int min = 800;

    for (int i = 1; i < delaySettings->analysisResults.trackingResults.deltaSamples.size(); i++) {
      int numAct = delaySettings->analysisResults.trackingResults.deltaSamples.getUnchecked (i);
      if (numAct > max) {
        max = numAct;
      } else if (numAct < min) {
        min = numAct;
      }
    }

    if (delaySettings->compensationSettings.minDelaySamples > min || delaySettings->compensationSettings.minDelaySamples < min - 20) {
      delaySettings->compensationSettings.minDelaySamples = min;
    }

    int delayAct = 0;
    int delayAnt = delaySettings->analysisResults.trackingResults.activeDelaySamples.getUnchecked (channel);
    juce::ignoreUnused (delayAnt);
    if (delaySettings->compensationSettings.minDelaySamples < 0) {
      delaySettings->analysisResults.trackingResults.activeDelaySamples.set (0, std::abs (delaySettings->compensationSettings.minDelaySamples));
      for (int i = 1; i < delaySettings->analysisResults.trackingResults.deltaSamples.size(); i++) {
        delayAct = std::abs (delaySettings->analysisResults.trackingResults.deltaSamples.getUnchecked (i) - delaySettings->compensationSettings.minDelaySamples);
        delaySettings->analysisResults.trackingResults.activeDelaySamples.set (i, delayAct);
      }
    } else {
      delaySettings->analysisResults.trackingResults.activeDelaySamples.set (0, 0);
      for (int i = 1; i < delaySettings->analysisResults.trackingResults.deltaSamples.size(); i++) {
        delayAct = delaySettings->analysisResults.trackingResults.deltaSamples.getUnchecked (i);
        delaySettings->analysisResults.trackingResults.activeDelaySamples.set (i, delayAct);
      }
    }

    std::cout << channel;
    std::cout << "    ";
    std::cout << coutDelay;
    std::cout << "    countSum: ";
    std::cout << coutSum;
    std::cout << "    DelayRef: ";
    std::cout << delaySettings->analysisResults.trackingResults.activeDelaySamples.getUnchecked (0);
    std::cout << "    Delaychannel: ";
    std::cout << delaySettings->analysisResults.trackingResults.activeDelaySamples.getUnchecked (channel);
    std::cout << "\n";
    if (CorrSumIdxCh <= 3) {
      delaySettings->analysisResults.correlationResults.correlationSums.set (channel, CorrSumIdxCh + 0.5f);
    }
  }

  juce::ignoreUnused (coutCorr);
}

juce::Array<bool>* DelayProcessor::getActiveChannelsForAnalysis() {
  return &delaySettings->analysisResults.activeChannelsForAnalysis;
}
