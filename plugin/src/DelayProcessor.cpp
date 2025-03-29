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
    insertIntoStatisticalTable(
      channel,
      peakAmplitudeDifferencePercentage,
      DEFAULT_STATISTICAL_WEIGHT,
      static_cast<float>(primaryPeakOffset));
  }
}

void DelayProcessor::normalizeAudioBuffer(juce::AudioBuffer<float>* destinationBuffer) {
  for(int channel = 0; channel < destinationBuffer->getNumChannels(); channel++) {
    float maxSample = 0;
    float minSample = 0;
    [[maybe_unused]] float peak = 0.0f;

    for(int smpl = 0; smpl < destinationBuffer->getNumSamples(); smpl++) {
      if(destinationBuffer->getSample(channel, smpl) > maxSample) {
        maxSample = destinationBuffer->getSample(channel, smpl);
        if(channel == 1) {
          peak = static_cast<float>(smpl);
        }
      } else if(destinationBuffer->getSample(channel, smpl) < minSample) {
        minSample = destinationBuffer->getSample(channel, smpl);
        if(channel == 1) {
          peak = static_cast<float>(smpl);
        }
      }
    }
    if(maxSample > (minSample * -1)) {
      destinationBuffer->applyGain(channel, 0, destinationBuffer->getNumSamples(), 1 / maxSample);
    } else {
      destinationBuffer->applyGain(channel, 0, destinationBuffer->getNumSamples(), 1 / (minSample * -1));
    }
  }
}

void DelayProcessor::computeCrossCorrelation(juce::AudioBuffer<float>* destinationBuffer, int maxDelayInSamples) {
  bool normalizeAudioBuffer = false;
  juce::ignoreUnused();

  if(normalizeAudioBuffer) {
    for(int channel = 0; channel < destinationBuffer->getNumChannels(); channel++) {
      float maxSample = 0;
      float minSample = 0;
      float pico = 0;
      juce::ignoreUnused(pico);

      for(int smpl = 0; smpl < destinationBuffer->getNumSamples(); smpl++) {
        if(destinationBuffer->getSample(channel, smpl) > maxSample) {
          maxSample = destinationBuffer->getSample(channel, smpl);
          if(channel == 1) {
            pico = (float) smpl;
          }
        } else if(destinationBuffer->getSample(channel, smpl) < minSample) {
          minSample = destinationBuffer->getSample(channel, smpl);
          if(channel == 1) {
            pico = (float) smpl;
          }
        }
      }
      if(maxSample > (minSample * -1)) {
        destinationBuffer->applyGain(channel, 0, destinationBuffer->getNumSamples(), 1 / maxSample);
      } else {
        destinationBuffer->applyGain(channel, 0, destinationBuffer->getNumSamples(), 1 / (minSample * -1));
      }
    }
  }

  const float* ptrA = destinationBuffer->getReadPointer(0);
  const float* ptrB = destinationBuffer->getReadPointer(1);

  int numSamples = destinationBuffer->getNumSamples();
  crossCorrelationResults.clear();
  int xsdf = 0;

  for(int posCalc = numSamples - maxDelayInSamples; posCalc < numSamples + maxDelayInSamples; posCalc++) {
    float sum = 0.0f;
    int numCalc = 0;

    if(posCalc <= numSamples) {
      numCalc = posCalc;
      for(int calc = 0; calc < numCalc; calc++) {
        sum += ptrA[calc] * ptrB[(numSamples - numCalc) + calc];
      }
    } else {
      numCalc = numSamples - (posCalc - numSamples);
      for(int calc = 0; calc < numCalc; calc++) {
        sum += ptrA[(numSamples - numCalc) + calc] * ptrB[calc];
      }
    }
    crossCorrelationResults.add(sum);
    xsdf++;
  }
}

void DelayProcessor::computeCrossCorrelationVectorized(juce::AudioBuffer<float>* destinationBuffer, int maxDelayInSamples) {
  bool normalizeAudioBuffer = false;
  crossCorrelationResultsVector.clear();
  juce::ignoreUnused(normalizeAudioBuffer);

  const float* ptrA = destinationBuffer->getReadPointer(0);
  const float* ptrB = destinationBuffer->getReadPointer(1);

  int numSamples = destinationBuffer->getNumSamples();
  crossCorrelationResults.clear();
  int xsdf = 0;

  for(int posCalc = numSamples - maxDelayInSamples; posCalc < numSamples + maxDelayInSamples; posCalc++) {
    float sum = 0.0f;
    int numCalc = 0;

    if(posCalc <= numSamples) {
      numCalc = posCalc;
      for(int calc = 0; calc < numCalc; calc++) {
        sum += ptrA[calc] * ptrB[(numSamples - numCalc) + calc];
      }
    } else {
      numCalc = numSamples - (posCalc - numSamples);
      for(int calc = 0; calc < numCalc; calc++) {
        sum += ptrA[(numSamples - numCalc) + calc] * ptrB[calc];
      }
    }
    crossCorrelationResultsVector.push_back(sum);
    xsdf++;
  }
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

void DelayProcessor::insertIntoStatisticalTable(int channel, float correlation, float phase, float delayAmount) {
  bool noHubo = true;
  auto& correlationResults = delaySettings->correlationResults();
  auto& compensationSettings = delaySettings->compensationSettings();

  for(int i = 0; i < relativeRingBufferSize; i++) {
    float delayAct = getValueFromTwoDimensionalTable(&correlationResults.delayResults, channel, i);
    float factDeltaPicoMax = 0.0f;

    float deltaPicoMaxAct = getValueFromTwoDimensionalTable(&correlationResults.deltaPeakMaxValues, channel, i);
    if(deltaPicoMaxAct > 0) {
      factDeltaPicoMax = correlation / deltaPicoMaxAct;
    } else
      factDeltaPicoMax = 1.0f;

    if(delayAct - 20 < delayAmount && delayAct + 20 > delayAmount) {
      insertIntoTwoDimensionalTable(&correlationResults.delayResults, channel, i, (delayAct + delayAmount) / 2);
      insertIntoTwoDimensionalTable(&correlationResults.correlationResults, channel, i, (getValueFromTwoDimensionalTable(&correlationResults.correlationResults, channel, i) + correlation) / 2);

      if(deltaPicoMaxAct < correlation) {
        insertIntoTwoDimensionalTable(&correlationResults.deltaPeakMaxValues, channel, i, correlation);
      } else {
        insertIntoTwoDimensionalTable(&correlationResults.deltaPeakMaxValues, channel, i, deltaPicoMaxAct - 0.0001f);
      }

      float resultSumAct = getValueFromTwoDimensionalTable(&correlationResults.summedResults, channel, i);

      if(resultSumAct < 10) {
        insertIntoTwoDimensionalTable(&correlationResults.summedResults, channel, i, resultSumAct + factDeltaPicoMax);
      }

      noHubo = false;
    } else {
      float resSumAct = getValueFromTwoDimensionalTable(&correlationResults.summedResults, channel, i);
      if(resSumAct > 0) {
        insertIntoTwoDimensionalTable(&correlationResults.summedResults, channel, i, resSumAct - factDeltaPicoMax);
      }
    }
  }

  if(noHubo) {
    float sumTemp = 20.0f;
    int pos = 0;
    for(int o = 0 + 1; o < relativeRingBufferSize; o++) {
      float resSumAct = getValueFromTwoDimensionalTable(&correlationResults.summedResults, channel, o);
      if(sumTemp > resSumAct) {
        sumTemp = resSumAct;
        pos = o;
      }
    }

    insertIntoTwoDimensionalTable(&correlationResults.correlationResults, channel, pos, correlation);
    insertIntoTwoDimensionalTable(&correlationResults.phaseResults, channel, pos, phase);
    insertIntoTwoDimensionalTable(&correlationResults.summedResults, channel, pos, 1.0f);
    insertIntoTwoDimensionalTable(&correlationResults.delayResults, channel, pos, delayAmount);
  }

  float coutSum = 0.0f;
  float coutCorr = 0.0f;
  float coutDelay = 0.0f;

  for(int o = 0; o < relativeRingBufferSize; o++) {
    if(getValueFromTwoDimensionalTable(&correlationResults.summedResults, channel, o) > coutSum) {
      coutSum = getValueFromTwoDimensionalTable(&correlationResults.summedResults, channel, o);
      coutCorr = getValueFromTwoDimensionalTable(&correlationResults.correlationResults, channel, o);
      coutDelay = getValueFromTwoDimensionalTable(&correlationResults.delayResults, channel, o);
    }
  }

  float CorrSumIdxCh = correlationResults.correlationSums.getUnchecked(channel);
  auto& trackingResults = delaySettings->trackingResults();
  if(coutSum > CorrSumIdxCh) {
    trackingResults.deltaSamples.set(channel, static_cast<int>(coutDelay));

    int max = 0;
    int min = 800;

    for(int i = 1; i < trackingResults.deltaSamples.size(); i++) {
      int numAct = trackingResults.deltaSamples.getUnchecked(i);
      if(numAct > max) {
        max = numAct;
      } else if(numAct < min) {
        min = numAct;
      }
    }

    if(compensationSettings.minDelaySamples > min || compensationSettings.minDelaySamples < min - 20) {
      compensationSettings.minDelaySamples = min;
    }

    int delayAct = 0;
    int delayAnt = trackingResults.activeDelaySamples.getUnchecked(channel);
    juce::ignoreUnused(delayAnt);
    if(compensationSettings.minDelaySamples < 0) {
      trackingResults.activeDelaySamples.set(0, std::abs(compensationSettings.minDelaySamples));
      for(int i = 1; i < trackingResults.deltaSamples.size(); i++) {
        delayAct = std::abs(trackingResults.deltaSamples.getUnchecked(i) - compensationSettings.minDelaySamples);
        trackingResults.activeDelaySamples.set(i, delayAct);
      }
    } else {
      trackingResults.activeDelaySamples.set(0, 0);
      for(int i = 1; i < trackingResults.deltaSamples.size(); i++) {
        delayAct = trackingResults.deltaSamples.getUnchecked(i);
        trackingResults.activeDelaySamples.set(i, delayAct);
      }
    }

    std::cout << channel;
    std::cout << "    ";
    std::cout << coutDelay;
    std::cout << "    countSum: ";
    std::cout << coutSum;
    std::cout << "    DelayRef: ";
    std::cout << trackingResults.activeDelaySamples.getUnchecked(0);
    std::cout << "    Delaychannel: ";
    std::cout << trackingResults.activeDelaySamples.getUnchecked(channel);
    std::cout << "\n";
    if(CorrSumIdxCh <= 3) {
      correlationResults.correlationSums.set(channel, CorrSumIdxCh + 0.5f);
    }
  }

  juce::ignoreUnused(coutCorr);
}
} // namespace audio_plugin
