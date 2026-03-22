#include "DidiCompensate/dsp/CrossCorrelator.h"

#include <algorithm>
#include <cmath>

namespace audio_plugin::dsp {
void CrossCorrelator::initialize(double newSampleRate)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
}

void CrossCorrelator::setDelayHistory(core::DelayHistory* history, int newMaxDelayInSamples)
{
    delayHistory = history;
    maxDelayInSamples = std::max(0, newMaxDelayInSamples);
}

void CrossCorrelator::setAnalysisSize(int newBlockSize, int windowSize, int channelCount)
{
    blockSize = std::max(1, newBlockSize);
    inputChannelCount = std::max(1, channelCount);

    const auto blockCount = std::max(
        1, static_cast<int>(core::ceilDiv(static_cast<uint32_t>(windowSize), static_cast<uint32_t>(this->blockSize))));
    analysisWindowSize = blockCount * this->blockSize;
    analysisBuffer.initialize(inputChannelCount, this->blockSize, blockCount);

    activeChannelsForAnalysis.resize(inputChannelCount);
    committedLagSamples.resize(inputChannelCount);
    lastConfidenceByChannel.resize(inputChannelCount);
    lastRmsByChannel.resize(inputChannelCount);
    signalDetectedByChannel.resize(inputChannelCount);
    acceptedEstimateByChannel.resize(inputChannelCount);

    fftSize = static_cast<int>(core::nextPowerOfTwo(static_cast<uint32_t>(analysisWindowSize * 2)));
    fftOrder = static_cast<int>(core::log2Ceil(static_cast<uint32_t>(fftSize)));
    fft = juce::dsp::FFT(fftOrder);

    referenceTimeData.allocate(static_cast<size_t>(fftSize), true);
    targetTimeData.allocate(static_cast<size_t>(fftSize), true);
    referenceSpectrum.allocate(static_cast<size_t>(fftSize), true);
    targetSpectrum.allocate(static_cast<size_t>(fftSize), true);
    crossSpectrum.allocate(static_cast<size_t>(fftSize), true);
    correlationSpectrum.allocate(static_cast<size_t>(fftSize), true);

    clear();
}

void CrossCorrelator::setParameters(const std::atomic<float>* newReferenceChannelParameter,
                                    const std::atomic<float>* newAnalysisThresholdParameter,
                                    const std::atomic<float>* newMinimumConfidenceParameter)
{
    referenceChannelParameter = newReferenceChannelParameter;
    analysisThresholdParameter = newAnalysisThresholdParameter;
    minimumConfidenceParameter = newMinimumConfidenceParameter;
}

void CrossCorrelator::clear()
{
    analysisBuffer.clear();
    for(int channel = 0; channel < inputChannelCount; ++channel) {
        activeChannelsForAnalysis.set(channel, false);
        committedLagSamples.set(channel, 0.0f);
        lastConfidenceByChannel.set(channel, 0.0f);
        lastRmsByChannel.set(channel, 0.0f);
        signalDetectedByChannel.set(channel, false);
        acceptedEstimateByChannel.set(channel, false);
    }

    if(delayHistory != nullptr) {
        delayHistory->resize(inputChannelCount);
    }
}

void CrossCorrelator::enableAnalysisForChannel(int channel)
{
    activeChannelsForAnalysis.set(channel, true);
}

void CrossCorrelator::disableAnalysisForChannel(int channel)
{
    activeChannelsForAnalysis.set(channel, false);
}

void CrossCorrelator::pushBuffer(juce::AudioBuffer<float>* buffer)
{
    analysisBuffer.pushBuffer(buffer);
}

juce::Array<bool>* CrossCorrelator::getActiveChannelsForAnalysis()
{
    return &activeChannelsForAnalysis;
}

int CrossCorrelator::clampReferenceChannel() const
{
    const auto loadedValue = referenceChannelParameter != nullptr
                                 ? static_cast<int>(referenceChannelParameter->load(std::memory_order_relaxed))
                                 : defaultReferenceChannel;
    return juce::jlimit(0, std::max(0, inputChannelCount - 1), loadedValue);
}

float CrossCorrelator::getCurrentAnalysisThreshold() const
{
    return analysisThresholdParameter != nullptr ? analysisThresholdParameter->load(std::memory_order_relaxed)
                                                 : defaultAnalysisThreshold;
}

float CrossCorrelator::getCurrentMinimumConfidence() const
{
    return minimumConfidenceParameter != nullptr ? minimumConfidenceParameter->load(std::memory_order_relaxed)
                                                 : defaultMinimumConfidence;
}

float CrossCorrelator::calculateRms(const float* samples, int numSamples) const
{
    if(samples == nullptr || numSamples <= 0) {
        return 0.0f;
    }

    double sumSquares = 0.0;
    for(int sample = 0; sample < numSamples; ++sample) {
        const auto value = samples[sample];
        sumSquares += static_cast<double>(value) * static_cast<double>(value);
    }

    return static_cast<float>(std::sqrt(sumSquares / static_cast<double>(numSamples)));
}

float CrossCorrelator::estimateSubSampleOffset(const std::vector<float>& correlationCurve, int peakIndex) const
{
    if(peakIndex <= 0 || peakIndex >= static_cast<int>(correlationCurve.size()) - 1) {
        return 0.0f;
    }

    const auto left = correlationCurve[static_cast<size_t>(peakIndex - 1)];
    const auto center = correlationCurve[static_cast<size_t>(peakIndex)];
    const auto right = correlationCurve[static_cast<size_t>(peakIndex + 1)];

    const auto denominator = 2.0f * (left - (2.0f * center) + right);
    if(std::abs(denominator) < 1.0e-9f) {
        return 0.0f;
    }

    return juce::jlimit(-1.0f, 1.0f, (left - right) / denominator);
}

CrossCorrelator::LagEstimate CrossCorrelator::estimateLagFromDominantPhase() const
{
    const auto maxPositiveBin = fftSize / 2;
    if(maxPositiveBin <= 1 || maxDelayInSamples <= 0) {
        return {};
    }

    double totalWeight = 0.0;
    double dominantWeight = 0.0;
    int dominantBin = 0;

    for(int bin = 1; bin < maxPositiveBin; ++bin) {
        const auto weight = static_cast<double>(std::abs(referenceSpectrum[static_cast<size_t>(bin)]))
                            * static_cast<double>(std::abs(targetSpectrum[static_cast<size_t>(bin)]));
        totalWeight += weight;
        if(weight > dominantWeight) {
            dominantWeight = weight;
            dominantBin = bin;
        }
    }

    if(dominantBin <= 0 || dominantWeight <= 1.0e-9 || totalWeight <= 1.0e-9) {
        return {};
    }

    const auto crossPower = referenceSpectrum[static_cast<size_t>(dominantBin)]
                            * std::conj(targetSpectrum[static_cast<size_t>(dominantBin)]);
    const auto confidence = dominantWeight / totalWeight;
    if(std::abs(crossPower) <= 1.0e-9 || confidence <= 1.0e-3) {
        return {};
    }

    const auto angularFrequency =
        (juce::MathConstants<double>::twoPi * static_cast<double>(dominantBin)) / static_cast<double>(fftSize);
    if(angularFrequency <= 1.0e-9) {
        return {};
    }

    const auto phase = std::atan2(static_cast<double>(crossPower.imag()), static_cast<double>(crossPower.real()));
    const auto wrappedLag = static_cast<float>(phase / angularFrequency);

    return {juce::jlimit(static_cast<float>(-maxDelayInSamples), static_cast<float>(maxDelayInSamples), wrappedLag),
            static_cast<float>(confidence),
            confidence >= static_cast<double>(getCurrentMinimumConfidence())};
}

CrossCorrelator::LagEstimate CrossCorrelator::estimateLagGccPhat(int referenceChannel, int targetChannel)
{
    if(referenceChannel == targetChannel || analysisWindowSize <= 0 || fftSize <= 0) {
        return {};
    }

    const auto referenceBuffer = analysisBuffer.copyLinearBuffer(referenceChannel);
    const auto targetBuffer = analysisBuffer.copyLinearBuffer(targetChannel);

    const auto* referenceSamples = referenceBuffer.getReadPointer(0);
    const auto* targetSamples = targetBuffer.getReadPointer(0);

    const auto threshold = getCurrentAnalysisThreshold();
    if(calculateRms(referenceSamples, analysisWindowSize) < threshold
       || calculateRms(targetSamples, analysisWindowSize) < threshold) {
        return {};
    }

    for(int bin = 0; bin < fftSize; ++bin) {
        referenceTimeData[static_cast<size_t>(bin)] = {};
        targetTimeData[static_cast<size_t>(bin)] = {};
        referenceSpectrum[static_cast<size_t>(bin)] = {};
        targetSpectrum[static_cast<size_t>(bin)] = {};
        crossSpectrum[static_cast<size_t>(bin)] = {};
        correlationSpectrum[static_cast<size_t>(bin)] = {};
    }

    constexpr auto twoPi = juce::MathConstants<float>::twoPi;
    for(int sample = 0; sample < analysisWindowSize; ++sample) {
        const auto window =
            analysisWindowSize > 1
                ? 0.5f
                      * (1.0f
                         - std::cos((twoPi * static_cast<float>(sample)) / static_cast<float>(analysisWindowSize - 1)))
                : 1.0f;
        referenceTimeData[static_cast<size_t>(sample)] = {referenceSamples[sample] * window, 0.0f};
        targetTimeData[static_cast<size_t>(sample)] = {targetSamples[sample] * window, 0.0f};
    }

    fft.perform(referenceTimeData.get(), referenceSpectrum.get(), false);
    fft.perform(targetTimeData.get(), targetSpectrum.get(), false);

    for(int bin = 0; bin < fftSize; ++bin) {
        const auto crossPower =
            referenceSpectrum[static_cast<size_t>(bin)] * std::conj(targetSpectrum[static_cast<size_t>(bin)]);
        const auto magnitude = std::abs(crossPower);
        if(magnitude > 1.0e-9f) {
            crossSpectrum[static_cast<size_t>(bin)] = crossPower / magnitude;
        }
    }

    fft.perform(crossSpectrum.get(), correlationSpectrum.get(), true);

    std::vector<float> correlationCurve;
    correlationCurve.reserve(static_cast<size_t>((2 * maxDelayInSamples) + 1));

    float bestValue = 0.0f;
    int bestCurveIndex = 0;

    for(int lag = -maxDelayInSamples; lag <= maxDelayInSamples; ++lag) {
        const auto fftIndex = lag >= 0 ? lag : fftSize + lag;
        const auto value = std::abs(correlationSpectrum[static_cast<size_t>(fftIndex)].real());
        correlationCurve.push_back(value);

        if(value > bestValue) {
            bestValue = value;
            bestCurveIndex = static_cast<int>(correlationCurve.size()) - 1;
        }
    }

    float secondBestValue = 0.0f;
    for(int index = 0; index < static_cast<int>(correlationCurve.size()); ++index) {
        if(std::abs(index - bestCurveIndex) <= 1) {
            continue;
        }
        secondBestValue = std::max(secondBestValue, correlationCurve[static_cast<size_t>(index)]);
    }

    const auto confidence = bestValue > 1.0e-9f ? (bestValue - secondBestValue) / bestValue : 0.0f;
    const auto coarseLag = bestCurveIndex - maxDelayInSamples;
    const auto refinedLag =
        -(static_cast<float>(coarseLag) + estimateSubSampleOffset(correlationCurve, bestCurveIndex));

    const auto gccEstimate = LagEstimate {
        juce::jlimit(static_cast<float>(-maxDelayInSamples), static_cast<float>(maxDelayInSamples), refinedLag),
        confidence,
        confidence >= getCurrentMinimumConfidence()};

    if(gccEstimate.valid) {
        return gccEstimate;
    }

    const auto tonalEstimate = estimateLagFromDominantPhase();
    return tonalEstimate.valid ? tonalEstimate : gccEstimate;
}

float CrossCorrelator::estimateLagForChannel(int referenceChannel, int targetChannel, float* confidence)
{
    const auto estimate = estimateLagGccPhat(referenceChannel, targetChannel);
    if(confidence != nullptr) {
        *confidence = estimate.confidence;
    }
    return estimate.lagSamples;
}

CrossCorrelator::ChannelAnalysisState CrossCorrelator::getChannelAnalysisState(int channel) const
{
    if(channel < 0 || channel >= inputChannelCount) {
        return {};
    }

    return {committedLagSamples.getUnchecked(channel),
            lastConfidenceByChannel.getUnchecked(channel),
            lastRmsByChannel.getUnchecked(channel),
            signalDetectedByChannel.getUnchecked(channel),
            activeChannelsForAnalysis.getUnchecked(channel),
            acceptedEstimateByChannel.getUnchecked(channel)};
}

bool CrossCorrelator::isAnalysisPrimed() const noexcept
{
    return analysisBuffer.isPrimed();
}

void CrossCorrelator::updateDelayHistory()
{
    if(delayHistory == nullptr || inputChannelCount <= 0) {
        return;
    }

    if(! analysisBuffer.isPrimed()) {
        return;
    }

    const auto threshold = getCurrentAnalysisThreshold();
    for(int channel = 0; channel < inputChannelCount; ++channel) {
        const auto linearBuffer = analysisBuffer.copyLinearBuffer(channel);
        const auto rms = calculateRms(linearBuffer.getReadPointer(0), analysisWindowSize);
        lastRmsByChannel.set(channel, rms);
        signalDetectedByChannel.set(channel, rms >= threshold);
    }

    const auto referenceChannel = clampReferenceChannel();
    committedLagSamples.set(referenceChannel, 0.0f);
    lastConfidenceByChannel.set(referenceChannel, 1.0f);
    acceptedEstimateByChannel.set(referenceChannel, signalDetectedByChannel.getUnchecked(referenceChannel));

    for(int channel = 0; channel < inputChannelCount; ++channel) {
        if(channel == referenceChannel) {
            continue;
        }

        if(! activeChannelsForAnalysis.getUnchecked(channel)) {
            committedLagSamples.set(channel, 0.0f);
            lastConfidenceByChannel.set(channel, 0.0f);
            acceptedEstimateByChannel.set(channel, false);
            continue;
        }

        const auto estimate = estimateLagGccPhat(referenceChannel, channel);
        lastConfidenceByChannel.set(channel, estimate.confidence);
        acceptedEstimateByChannel.set(channel, estimate.valid);
        if(estimate.valid) {
            committedLagSamples.set(channel, estimate.lagSamples);
        }
    }

    float latestArrivalOffset = 0.0f;
    for(int channel = 0; channel < inputChannelCount; ++channel) {
        latestArrivalOffset = std::max(latestArrivalOffset, committedLagSamples.getUnchecked(channel));
    }

    for(int channel = 0; channel < inputChannelCount; ++channel) {
        const auto lag = committedLagSamples.getUnchecked(channel);
        const auto delay = juce::jlimit(0, maxDelayInSamples, juce::roundToInt(latestArrivalOffset - lag));
        delayHistory->targetDelaySamples.set(channel, delay);
    }
}
} // namespace audio_plugin::dsp
