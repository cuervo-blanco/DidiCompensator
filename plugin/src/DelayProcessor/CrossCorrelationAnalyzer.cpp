// CrossCorrelationAnalyzer.cpp
#include "DidiCompensate/DelayProcessor/CrossCorrelationAnalyzer.h"
#include "DidiCompensate/Settings.h"
// #include "PeakFinder.h" // if needed

namespace audio_plugin {

void CrossCorrelationAnalyzer::initialize(audio_settings::Settings* settings, int sampleBufferSize) {
    delaySettings = settings;
    auto& bS = delaySettings->bufferSettings();
    sampleBuffer.setSize(2, bS.bufferSize * sampleBufferSize);
}

void CrossCorrelationAnalyzer::prepareSampleFrames(int channel) {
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

  ring->readLargerBuffer(frame, size);

  // Read target channel
  frame.firstFrameMap.sourceFrame.channel = channel;
  frame.firstFrameMap.destinationFrame.channel = 1;
  ring->readLargerBuffer(frame, size);
}

void CrossCorrelationAnalyzer::runCrossCorrelationAnalysis() {
  normalizeAudioBuffer(&sampleBuffer);

  computeCrossCorrelationVectorized(
    &sampleBuffer,
    delaySettings->compensationSettings().maxDelaySamples);
}

std::vector<int> CrossCorrelationAnalyzer::findPeaks() const {
    std::vector<int> peakIdx;
    PeakFinder::findPeaks(crossCorrelationResultsVector, peakIdx, false, 1.0f);
    return peakIdx;
}

PeakInfo CrossCorrelationAnalyzer::extractPeakInformation(
    const std::vector<int>& peaks) const {
    PeakInfo info;

    if (peaks.empty()) return info;

    float max1 = 0.0f, max2 = 0.0f;
    int   pos1 = 0,    pos2 = 0;

    for (int idx : peaks) {
        float v = crossCorrelationResults[static_cast<std::size_t>(idx)];
        if (v > max1)
        {
            max2 = max1; pos2 = pos1;
            max1 = v;    pos1 = idx;
        }
        else if (v > max2)
        {
            max2 = v;    pos2 = idx;
        }
    }

    if (max1 > 0.0f)
        info.peakAmplitudeDiff = (max1 - max2) * 100.0f / max1;

    const int centre = delaySettings->compensationSettings().maxDelaySamples;
    info.primaryPeakOffset = pos1 - centre;
    info.secondaryPeakOffset = pos2 - centre;

    return info;
}

void CrossCorrelationAnalyzer::normalizeAudioBuffer(juce::AudioBuffer<float>* buffer) {
  for (int channel = 0; channel < buffer->getNumChannels(); ++channel) {
    float gain = computeNormalizationGain(buffer, channel);
    buffer->applyGain(channel, 0, buffer->getNumSamples(), gain);
  }
}

float CrossCorrelationAnalyzer::computeNormalizationGain(const juce::AudioBuffer<float>* buffer, int channel) {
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

float CrossCorrelationAnalyzer::computeCorrelationAtDelay(const float* ref, const float* tgt, int length, int delay) {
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

void CrossCorrelationAnalyzer::computeCrossCorrelation(juce::AudioBuffer<float>* buffer, int maxDelaySamples, bool normalize) {
  if (normalize) {
    normalizeAudioBuffer(buffer);
  }
  const int numSamples = buffer->getNumSamples();
  const float* reference = buffer->getReadPointer(0);
  const float* target = buffer->getReadPointer(1);

  crossCorrelationResults.clear();

  for (int delay = -maxDelaySamples; delay < maxDelaySamples; ++delay) {
    float correlation = computeCorrelationAtDelay(reference, target, numSamples, delay);
    crossCorrelationResults.push_back(correlation);
  }
}

void CrossCorrelationAnalyzer::computeCrossCorrelationVectorized(juce::AudioBuffer<float>* buffer, int maxDelaySamples, bool normalize) {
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

} // namespace audio_plugin

