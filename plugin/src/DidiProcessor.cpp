#include "DidiCompensate/DidiProcessor.h"
#include "DidiCompensate/PeakFinder.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include <algorithm>
#include <vector>

DidiProcessor::DidiProcessor() {
}

DidiProcessor::~DidiProcessor() {
}

void DidiProcessor::initialize (Settings* settingsConfig) {
  didiSettings = settingsConfig;

  relativeRingBufferSize = (didiSettings->crossCorrelationWindowSize / didiSettings->bufferSize) + 1;
  didiSettings->minDelaySamples = didiSettings->maxDelaySamples;
  didiSettings->activeChannelsForAnalysis.resize (didiSettings->inputChannels);

  for (int k = 0; k < didiSettings->inputChannels; k++) {
    didiSettings->activeChannelsForAnalysis.set (k, false);

    for (int y = 0; y < relativeRingBufferSize; y++) {
      insertIntoTwoDimensionalTable (&didiSettings->delayResults, k, y, 0.0f);
      insertIntoTwoDimensionalTable (&didiSettings->summedResults, k, y, 0.0f);
      insertIntoTwoDimensionalTable (&didiSettings->correlationResults, k, y, 0.0f);
      insertIntoTwoDimensionalTable (&didiSettings->phaseResults, k, y, 0.0f);
      insertIntoTwoDimensionalTable (&didiSettings->deltaPeakMaxValues, k, y, 0.0f);
    }

    didiSettings->deltaSamples.set (k, 0);
  }
  sampleBuffers.setSize (2, didiSettings->bufferSize * relativeRingBufferSize);
}

void DidiProcessor::enableChannelForAnalysis (int channel) {
  didiSettings->activeChannelsForAnalysis.set (channel, true);
}

void DidiProcessor::disableChannelForAnalysis (int channel) {
  didiSettings->activeChannelsForAnalysis.set (channel, false);
}

void DidiProcessor::pushBuffer (juce::AudioBuffer<float>* inputData) {
  juce::ignoreUnused (inputData);
}

void DidiProcessor::analyzeAudioChannels() {
  for (int channel = 0; channel < didiSettings->inputChannels; ++channel) {
    didiSettings->instantaneousMaxAmplitude.set (channel, 0.0f);
    bool analizar = didiSettings->activeChannelsForAnalysis.getUnchecked (channel);
    if (analizar && isFree) {
      delayInSamples = (didiSettings->crossCorrelationWindowSize / 2) + 1;

      float maxDc = didiSettings->ringBuffer->getMaxAmplitude(channel, delayInSamples, didiSettings->bufferSize, didiSettings->bufferSize);
      float maxDcAnt = didiSettings->globalMaxAmplitude.getUnchecked (channel); // get last peak value
      if (maxDc > maxDcAnt) { // if new peak is bigger than last peak
        didiSettings->globalMaxAmplitude.set (channel, maxDc); // add to array of peaks per channel
      } else if (maxDcAnt > didiSettings->detectionThreshold) { //else if bigger than treshold
        didiSettings->globalMaxAmplitude.set (channel, maxDcAnt - 0.0005f); // reduce value from peak
      }

      float promDc = didiSettings->ringBuffer->getAverageAmplitude(channel, didiSettings->crossCorrelationWindowSize, didiSettings->crossCorrelationWindowSize, didiSettings->bufferSize);

      float promDcAnt = didiSettings->averageAmplitude.getUnchecked (channel); // get last mean value
        //
      const float epsilon = 1e-6f; // const float epsilon = 1e-6f;
      if (std::abs (promDcAnt) > epsilon) { // if is not the first time
        didiSettings->averageAmplitude.set (channel, (promDcAnt + promDc) / 2); //set prom of two mean values
      } else
        didiSettings->averageAmplitude.set (channel, promDc); // else set actual mean value

      float tresholdInst = (didiSettings->globalMaxAmplitude.getUnchecked (channel) * 0.5f) + (didiSettings->detectionThreshold * 0.5f);

      if (maxDc > tresholdInst) { // detectar pico señal // agragar max - prom > 50% max
        didiSettings->instantaneousMaxAmplitude.set (channel, maxDc);
      }
    }
  }

  float max = 0.0f;
  int channel = 0;
  int numChannels = didiSettings->activeChannelsForAnalysis.size();
  for (int ch = 0; ch < numChannels; ++ch) {
    DBG ("Checking instantaneousMaxAmplitude: size=" << didiSettings->instantaneousMaxAmplitude.size() << ", ch=" << ch);
    DBG ("Checking activeChannelsForAnalysis: size=" << didiSettings->activeChannelsForAnalysis.size() << ", ch=" << ch);
    if (ch >= didiSettings->instantaneousMaxAmplitude.size()) {
      DBG ("Skipping ch=" << ch << " as instantaneousMaxAmplitude is too small!");
      continue;
    }
    bool analizar = didiSettings->activeChannelsForAnalysis.getUnchecked (ch);
    float MaxAct = didiSettings->instantaneousMaxAmplitude.getUnchecked (ch);
    if (analizar && MaxAct > max) {
      max = MaxAct;
      channel = ch;
    }
  }
  if (max > 0.000f) {
    applyCrossCorrelation (channel);
  }
}

void DidiProcessor::applyCrossCorrelation (int channel) {
  float maxDc = didiSettings->instantaneousMaxAmplitude.getUnchecked (channel);
  float promDc = didiSettings->averageAmplitude.getUnchecked (channel);
  juce::ignoreUnused (maxDc);
  juce::ignoreUnused (promDc);

  delayInSamples = (didiSettings->crossCorrelationWindowSize / 2) + 1;
  float maxDcRef = didiSettings->ringBuffer->getMaxAmplitude(didiSettings->referenceTrack, delayInSamples, didiSettings->bufferSize, didiSettings->bufferSize);
  float maxDcAntRef = didiSettings->globalMaxAmplitude.getUnchecked (didiSettings->referenceTrack);
  if (maxDcRef > maxDcAntRef) {
    didiSettings->globalMaxAmplitude.set (didiSettings->referenceTrack, maxDcRef);
  } else if (maxDcAntRef > didiSettings->detectionThreshold) {
    didiSettings->globalMaxAmplitude.set (didiSettings->referenceTrack, maxDcAntRef - 0.0005f);
  }
  float promDcRef = didiSettings->ringBuffer->getAverageAmplitude(didiSettings->referenceTrack, didiSettings->crossCorrelationWindowSize, didiSettings->crossCorrelationWindowSize, didiSettings->bufferSize);
  didiSettings->averageAmplitude.set (didiSettings->referenceTrack, promDcRef);
  float tresholdInst = (didiSettings->globalMaxAmplitude.getUnchecked (didiSettings->referenceTrack) * 0.8f) + (didiSettings->detectionThreshold * 0.2f);
  juce::ignoreUnused (tresholdInst);
  if (maxDcRef > didiSettings->detectionThreshold * 0.8f) { // agragar max - prom > 50% max
    isFree = false;
    didiSettings->ringBuffer->fetchLargerBuffer(
      &sampleBuffers,
      static_cast<uint32_t> (didiSettings->bufferSize),
      static_cast<uint32_t> (sampleBuffers.getNumSamples()),
      sampleBuffers.getNumSamples(),
      didiSettings->referenceTrack,
      0);
    didiSettings->ringBuffer->fetchLargerBuffer(
      &sampleBuffers,
      static_cast<uint32_t> (didiSettings->bufferSize),
      static_cast<uint32_t> (sampleBuffers.getNumSamples()),
      sampleBuffers.getNumSamples(),
      channel,
      1);
    normalizeAudioBuffer (&sampleBuffers);

    computeCrossCorrelationVectorized (&sampleBuffers, didiSettings->maxDelaySamples);

    std::vector<int> out;

    peakFinder.findPeaks (crossCorrelationResultsVector, out, false);
    extractPeakInformation (crossCorrelationResultsVector, out);
    if (crossCorrelationPeakDelta > 7) {
      insertIntoStatisticalTable (channel, crossCorrelationPeakDelta, 1.0f, (float) crossCorrelationPeakPosition1);
    }
    startTimer (50);
  }

  // }
}

void DidiProcessor::normalizeAudioBuffer (juce::AudioBuffer<float>* sampleBuffer) {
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

void DidiProcessor::computeCrossCorrelation (juce::AudioBuffer<float>* sampleBuffer, int maxDelayInSamples) {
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

void DidiProcessor::computeCrossCorrelationVectorized (juce::AudioBuffer<float>* sampleBuffer, int maxDelayInSamples) {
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

float DidiProcessor::getDeltaPeak (std::vector<float> inputVector, std::vector<int> outputVector) {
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

float DidiProcessor::getMaximumPeak (std::vector<float> inputVector, std::vector<int> outputVector) {
  float max1 = 0.0f;
  for (size_t i = 0; i < outputVector.size(); ++i) {
    float actVal = inputVector[static_cast<size_t> (outputVector[i])];
    if (actVal > max1) {
      max1 = actVal;
    }
  }
  return max1;
}

void DidiProcessor::extractPeakInformation (std::vector<float> inputVector, std::vector<int> outputVector) {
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
  crossCorrelationPeakPosition1 = pos1 - didiSettings->maxDelaySamples;
  crossCorrelationPeakPosition2 = pos2 - didiSettings->maxDelaySamples;
}

void DidiProcessor::timerCallback() {
  isFree = true;
  stopTimer();
}

void DidiProcessor::insertIntoStatisticalTable (int channel, float correlation, float phase, float delayAmount) {
  bool noHubo = true;

  for (int i = 0; i < relativeRingBufferSize; i++) {
    float delayAct = getValueFromTwoDimensionalTable (&didiSettings->delayResults, channel, i);
    float factDeltaPicoMax = 0.0f;

    float deltaPicoMaxAct = getValueFromTwoDimensionalTable (&didiSettings->deltaPeakMaxValues, channel, i);
    if (deltaPicoMaxAct > 0) {
      factDeltaPicoMax = correlation / deltaPicoMaxAct;
    } else
      factDeltaPicoMax = 1.0f;

    if (delayAct - 20 < delayAmount && delayAct + 20 > delayAmount) {
      insertIntoTwoDimensionalTable (&didiSettings->delayResults, channel, i, (delayAct + delayAmount) / 2);
      insertIntoTwoDimensionalTable (&didiSettings->correlationResults, channel, i, (getValueFromTwoDimensionalTable (&didiSettings->correlationResults, channel, i) + correlation) / 2);

      if (deltaPicoMaxAct < correlation) {
        insertIntoTwoDimensionalTable (&didiSettings->deltaPeakMaxValues, channel, i, correlation);
      } else {
        insertIntoTwoDimensionalTable (&didiSettings->deltaPeakMaxValues, channel, i, deltaPicoMaxAct - 0.0001f);
      }

      float resultSumAct = getValueFromTwoDimensionalTable (&didiSettings->summedResults, channel, i);

      if (resultSumAct < 10) {
        insertIntoTwoDimensionalTable (&didiSettings->summedResults, channel, i, resultSumAct + factDeltaPicoMax);
      }

      noHubo = false;
    } else {
      float resSumAct = getValueFromTwoDimensionalTable (&didiSettings->summedResults, channel, i);
      if (resSumAct > 0) {
        insertIntoTwoDimensionalTable (&didiSettings->summedResults, channel, i, resSumAct - factDeltaPicoMax);
      }
    }
  }

  if (noHubo) {
    float sumTemp = 20.0f;
    int pos = 0;
    for (int o = 0 + 1; o < relativeRingBufferSize; o++) {
      float resSumAct = getValueFromTwoDimensionalTable (&didiSettings->summedResults, channel, o);
      if (sumTemp > resSumAct) {
        sumTemp = resSumAct;
        pos = o;
      }
    }

    insertIntoTwoDimensionalTable (&didiSettings->correlationResults, channel, pos, correlation);
    insertIntoTwoDimensionalTable (&didiSettings->phaseResults, channel, pos, phase);
    insertIntoTwoDimensionalTable (&didiSettings->summedResults, channel, pos, 1.0f);
    insertIntoTwoDimensionalTable (&didiSettings->delayResults, channel, pos, delayAmount);
  }

  float coutSum = 0.0f;
  float coutCorr = 0.0f;
  float coutDelay = 0.0f;

  for (int o = 0; o < relativeRingBufferSize; o++) {
    if (getValueFromTwoDimensionalTable (&didiSettings->summedResults, channel, o) > coutSum) {
      coutSum = getValueFromTwoDimensionalTable (&didiSettings->summedResults, channel, o);
      coutCorr = getValueFromTwoDimensionalTable (&didiSettings->correlationResults, channel, o);
      coutDelay = getValueFromTwoDimensionalTable (&didiSettings->delayResults, channel, o);
    }
  }

  float CorrSumIdxCh = didiSettings->correlationSums.getUnchecked (channel);
  if (coutSum > CorrSumIdxCh) {
    didiSettings->deltaSamples.set (channel, static_cast<int> (coutDelay));

    int max = 0;
    int min = 800;

    for (int i = 1; i < didiSettings->deltaSamples.size(); i++) {
      int numAct = didiSettings->deltaSamples.getUnchecked (i);
      if (numAct > max) {
        max = numAct;
      } else if (numAct < min) {
        min = numAct;
      }
    }

    if (didiSettings->minDelaySamples > min || didiSettings->minDelaySamples < min - 20) {
      didiSettings->minDelaySamples = min;
    }

    int delayAct = 0;
    int delayAnt = didiSettings->activeDelaySamples.getUnchecked (channel);
    juce::ignoreUnused (delayAnt);
    if (didiSettings->minDelaySamples < 0) {
      didiSettings->activeDelaySamples.set (0, std::abs (didiSettings->minDelaySamples));
      for (int i = 1; i < didiSettings->deltaSamples.size(); i++) {
        delayAct = std::abs (didiSettings->deltaSamples.getUnchecked (i) - didiSettings->minDelaySamples);
        didiSettings->activeDelaySamples.set (i, delayAct);
      }
    } else {
      didiSettings->activeDelaySamples.set (0, 0);
      for (int i = 1; i < didiSettings->deltaSamples.size(); i++) {
        delayAct = didiSettings->deltaSamples.getUnchecked (i);
        didiSettings->activeDelaySamples.set (i, delayAct);
      }
    }

    std::cout << channel;
    std::cout << "    ";
    std::cout << coutDelay;
    std::cout << "    countSum: ";
    std::cout << coutSum;
    std::cout << "    DelayRef: ";
    std::cout << didiSettings->activeDelaySamples.getUnchecked (0);
    std::cout << "    Delaychannel: ";
    std::cout << didiSettings->activeDelaySamples.getUnchecked (channel);
    std::cout << "\n";
    if (CorrSumIdxCh <= 3) {
      didiSettings->correlationSums.set (channel, CorrSumIdxCh + 0.5f);
    }
  }

  juce::ignoreUnused (coutCorr);
}

juce::Array<bool>* DidiProcessor::getActiveChannelsForAnalysis() {
  return &didiSettings->activeChannelsForAnalysis;
}
