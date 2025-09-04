#include "DidiCompensate/dsp/CrossCorrelator.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_events/juce_events.h>

namespace audio_plugin::dsp {

/**
* @brief Creates band-pass filter coefficients for analysis.
**/
void CrossCorrelator::initialize(double sampleRate)
{
    analysisClock.prepare(sampleRate);
    auto coeff = juce::dsp::IIR::Coefficients<float>::makeBandPass(sampleRate, 1000.0, 1.0f);
    analysisBandPassLeft.coefficients = coeff;
    analysisBandPassRight.coefficients = coeff;
}

void CrossCorrelator::tick(int blockSamples) noexcept
{
    if(analysisClock.processBlockSamples(blockSamples)) {
        isReady = true;
    }
}

/**
* @brief Sets delay history and initializes maximum and minimum delay values.
**/
void CrossCorrelator::setDelay(core::DelayHistory* history, int initialDelayRange)
{
    delayHistory = history;
    maxDelay = initialDelayRange;
    minDelay = initialDelayRange;
}

/**
* @brief Configures buffer size, window size, and channel count for analysis.
**/
void CrossCorrelator::setSize(int bufferSize, int windowSize, int channelCount)
{
    config.correlationWindowSize = windowSize;
    config.bufferSize = bufferSize;
    config.inputChannels = channelCount;

    config.numWindows = (config.correlationWindowSize / config.bufferSize) + 1;
    analysisBuffer.initialize(channelCount, config.bufferSize, config.numWindows);
    internalBuffer.setSize(2, config.bufferSize * config.numWindows);
}

/**
* @brief Defines reference track index and detection threshold.
**/
void CrossCorrelator::setParameters(const std::atomic<float>* referenceTrackIndex, const std::atomic<float>* threshold)
{
    referenceTrack = referenceTrackIndex;
    detectionThreshold = threshold;
}

/**
* @brief Resets all analysis results and amplitude statistics to initial state.
**/
void CrossCorrelator::clear()
{
    const int channels = (config.inputChannels > 0) ? config.inputChannels : 0;
    const int windows = (config.numWindows > 0) ? config.numWindows : 0;
    const float threshold =
        (bool) detectionThreshold ? detectionThreshold->load(std::memory_order_relaxed) : defaultThreshold;

    results.channelsEnabledForAnalysis.resize(channels);
    for(int ch = 0; ch < channels; ch++) {
        stats.instantMaxAmplitude.set(ch, threshold);
        stats.maxGlobalAmplitude.set(ch, threshold);
        stats.averageAmplitude.set(ch, 0.0f);
        correlationSumIndices.set(ch, 0.0f);

        results.channelsEnabledForAnalysis.set(ch, false);
        for(int win = 0; win < windows; win++) {
            setMatrixValue(&results.lagAvgSamples, ch, win, 0.0f);
            setMatrixValue(&results.slotConfidence, ch, win, 0.0f);
            setMatrixValue(&results.peakContrastAvg, ch, win, 0.0f);
            setMatrixValue(&results.phaseAvg, ch, win, 0.0f);
            setMatrixValue(&results.peakContrastMax, ch, win, 0.0f);
        }

        results.committedLagSamples.set(ch, 0);
    }
}

void CrossCorrelator::enableAnalysisForChannel(int channel)
{
    results.channelsEnabledForAnalysis.set(channel, true);
}

void CrossCorrelator::disableAnalysisForChannel(int channel)
{
    results.channelsEnabledForAnalysis.set(channel, false);
}

void CrossCorrelator::pushBuffer(juce::AudioBuffer<float>* buffer)
{
    analysisBuffer.pushBuffer(buffer);
}

/**
 * @brief Updates amplitude statistics for a channel, applying decay and mean smoothing,
 *        then sets an instantaneous peak if the signal exceeds an adaptive threshold
 *        (midpoint between global max and base threshold).
 */
void CrossCorrelator::analyzeChannel(int channel)
{
    const float threshold =
        (bool) detectionThreshold ? detectionThreshold->load(std::memory_order_relaxed) : defaultThreshold;

    stats.instantMaxAmplitude.set(channel, 0.0f);
    bool isEnabledForAnalysis = results.channelsEnabledForAnalysis.getUnchecked(channel);

    if(isReady && isEnabledForAnalysis) {
        auto baselineAmp = analysisBuffer.getReferenceBlockAmplitude(channel);
        float prevMaxAmp = stats.maxGlobalAmplitude.getUnchecked(channel);
        if(prevMaxAmp < baselineAmp) {
            stats.maxGlobalAmplitude.set(channel, baselineAmp);
        } else if(prevMaxAmp > threshold) {
            stats.maxGlobalAmplitude.set(channel, prevMaxAmp - 0.0005f);
        }

        auto meanAbsolute = analysisBuffer.getMeanAbsoluteValue(channel);
        auto averageAmp = stats.averageAmplitude.getUnchecked(channel);
        if((int) averageAmp != 0) {
            auto midPoint = (averageAmp + meanAbsolute) / 2;
            stats.averageAmplitude.set(channel, (float) midPoint);
        } else {
            stats.averageAmplitude.set(channel, (float) meanAbsolute);
        }

        auto adaptiveThreshold = getAdaptiveThreshold(channel, threshold, 0.5f);
        if(baselineAmp > adaptiveThreshold) {
            stats.instantMaxAmplitude.set(channel, baselineAmp);
        }
    }
}

/**
 * @brief Analyze all channels by updating amplitude statistics per channel.
 */
void CrossCorrelator::analyzeChannels(int numChannels)
{
    for(int ch = 0; ch < numChannels; ch++) {
        analyzeChannel(ch);
    }
}

/**
 * @brief Select the dominant channel by instantaneous amplitude and apply cross-correlation if active.
 */
void CrossCorrelator::applyCrossCorrelation()
{
    float maxAmplitude = 0.0f;
    auto channel = 0;
    for(int ch = 0; ch < 2; ch++) {
        bool isEnabledForAnalysis = results.channelsEnabledForAnalysis.getUnchecked(ch);
        float max = stats.instantMaxAmplitude.getUnchecked(ch);
        if(isEnabledForAnalysis && max > maxAmplitude) {
            maxAmplitude = max;
            channel = ch;
        }
    }
    if(maxAmplitude > 0.000f) {
        apply(channel);
    }
}

void CrossCorrelator::apply(int channel)
{
    const float threshold =
        (bool) detectionThreshold ? detectionThreshold->load(std::memory_order_relaxed) : defaultThreshold;
    const auto refTrack =
        (bool) referenceTrack ? (int) referenceTrack->load(std::memory_order_relaxed) : defaultRefTrack;

    float referenceAmp = analysisBuffer.getReferenceBlockAmplitude(refTrack);
    float prevMaxAmp = stats.maxGlobalAmplitude.getUnchecked(refTrack);
    if(referenceAmp > prevMaxAmp) {
        stats.maxGlobalAmplitude.set(refTrack, referenceAmp);
    } else if(prevMaxAmp > threshold) {
        stats.maxGlobalAmplitude.set(refTrack, prevMaxAmp - 0.0005f);
    }

    auto meanAbsolute = analysisBuffer.getMeanAbsoluteValue(refTrack);
    stats.averageAmplitude.set(refTrack, (float) meanAbsolute);

    const float adaptiveGate = std::max(threshold * 0.6f, getAdaptiveThreshold(refTrack, threshold, 0.8f));
    if(referenceAmp > adaptiveGate) {
        isReady = false;

        const auto* referenceBuffer = analysisBuffer.getLinearBuffer(refTrack);
        const auto* channelBuffer = analysisBuffer.getLinearBuffer(channel);
        const auto size = internalBuffer.getNumSamples();

        internalBuffer.copyFrom(0, 0, referenceBuffer, size);
        internalBuffer.copyFrom(1, 0, channelBuffer, size);

        normalize(&internalBuffer);
        computeCrossCorrelationVector(&internalBuffer, maxDelay);

        auto peakIndices = peakFinder.findPeaks(peakContrastAvgVector, false);
        getPeakInfo(peakContrastAvgVector, peakIndices);

        if(peakContrastRatio > 7) {
            updateCorrelationStats(channel, peakContrastRatio, 1.0f, (float) firstPeakPosition);
        }

        analysisClock.start(50.0);
    }
}

/**
* @brief Returns a channel-specific adaptive threshold by blending the current threshold with the channel's peak amplitude.
**/
float CrossCorrelator::getAdaptiveThreshold(int channel, float threshold, float peakWeight) const
{
    const float peak = stats.maxGlobalAmplitude.getUnchecked(channel);
    const float thresholdWeight = 1.0f - peakWeight;
    return (peak * peakWeight) + (threshold * thresholdWeight);
}

/**
* @brief Normalizes each channel of the buffer to unity peak by scaling with the larger of |max| or |min|.
**/
void CrossCorrelator::normalize(juce::AudioBuffer<float>* buffer)
{
    for(int ch = 0; ch < buffer->getNumChannels(); ch++) {
        auto maxSample = 0.0f;
        auto minSample = 0.0f;
        for(int n = 0; n < buffer->getNumSamples(); n++) {
            if(buffer->getSample(ch, n) > maxSample) {
                maxSample = buffer->getSample(ch, n);
            } else if(buffer->getSample(ch, n) < minSample) {
                minSample = buffer->getSample(ch, n);
            }
        }

        auto startSample = 0;
        if(maxSample > (minSample * -1)) {
            buffer->applyGain(ch, startSample, buffer->getNumSamples(), 1 / maxSample);
        } else {
            buffer->applyGain(ch, startSample, buffer->getNumSamples(), 1 / (minSample * -1));
        }
    }
}

/**
* @brief Computes the unnormalized cross-correlation between channels 0 and 1 over ±maxDelayInSamples and stores results in peakContrastAvg.
**/
void CrossCorrelator::computeCrossCorrelation(juce::AudioBuffer<float>* buffer, int maxDelayInSamples)
{
    peakContrastAvg.clear();

    const auto* x = buffer->getReadPointer(0);
    const auto* y = buffer->getReadPointer(1);

    int numSamples = buffer->getNumSamples();

    auto minLag = numSamples - maxDelayInSamples;
    auto maxLag = numSamples + maxDelayInSamples;

    for(int lag = minLag; lag < maxLag; lag++) {
        auto sum = 0.0f;
        auto overlap = 0;
        auto k = std::abs(numSamples - lag);

        if(lag <= numSamples) {
            for(int n = 0; n < lag; ++n) {
                sum += x[n] * y[n + k];
            }
        } else {
            overlap = numSamples - k;
            for(int n = 0; n < overlap; ++n) {
                sum += x[n + k] * y[n];
            }
        }
        peakContrastAvg.add(sum);
    }
}

/**
* @brief Vector-based version of cross-correlation storing results in peakContrastAvgVector over ±maxDelayInSamples.
**/
void CrossCorrelator::computeCrossCorrelationVector(juce::AudioBuffer<float>* buffer, int maxDelayInSamples)
{
    peakContrastAvgVector.clear();

    const auto* channel1 = buffer->getReadPointer(0);
    const auto* channel2 = buffer->getReadPointer(1);

    int numSamples = buffer->getNumSamples();

    auto minLag = numSamples - maxDelayInSamples;
    auto maxLag = numSamples + maxDelayInSamples;

    for(int lag = minLag; lag < maxLag; lag++) {
        auto sum = 0.0f;
        auto overlap = 0;
        auto k = std::abs(numSamples - lag);

        if(lag <= numSamples) {
            for(int n = 0; n < lag; ++n) {
                sum += channel1[n] * channel2[n + k];
            }
        } else {
            overlap = numSamples - k;
            for(int n = 0; n < overlap; ++n) {
                sum += channel1[n + k] * channel2[n];
            }
        }
        peakContrastAvgVector.push_back(sum);
    }
}

/**
* @brief Computes the percentage drop from the largest to the second-largest value of x at indices y.
**/
float CrossCorrelator::getPeakDelta(std::vector<float> x, const std::vector<int>& y)
{
    auto max1 = 0.0f;
    auto max2 = 0.0f;

    for(int idx : y) {
        if(idx < 0 || (size_t) idx >= x.size()) {
            continue;
        }

        auto current = x[(size_t) idx];
        if(current > max1) {
            max2 = max1;
            max1 = current;
        } else if(current > max2) {
            max2 = current;
        }
    }

    if(! (max1 > 0.0f)) {
        return 0.0f;
    }

    return 100.f * (max1 - max2) / max1;
}

/**
* @brief Returns the maximum value of x at the candidate peak indices y.
**/
float CrossCorrelator::getMaxPeak(std::vector<float> x, const std::vector<int>& y)
{
    auto max1 = 0.0f;
    for(int i : y) {
        auto current = x[(size_t) i];
        max1 = std::max(current, max1);
    }
    return max1;
}

/**
* @brief Identifies the top two peaks at indices, refines the primary peak’s delay, and updates peak contrast and peak positions.
**/
void CrossCorrelator::getPeakInfo(std::vector<float> x, const std::vector<int>& indices)
{
    float max1 = 0.0f;
    float max2 = 0.0f;
    int pos1 = 0;
    int pos2 = 0;

    for(int i : indices) {
        auto current = x[(size_t) i];
        if(current > max1) {
            max2 = max1;
            pos2 = pos1;
            max1 = current;
            pos1 = i;
        } else if(current > max2) {
            max2 = current;
            pos2 = i;
        }
    }

    auto refinedDelay = estimateSubSampleDelay(peakContrastAvgVector, pos1, maxDelay);

    peakContrastRatio = ((max1 - max2) * 100) / max1;
    firstPeakPosition = (int) refinedDelay;
    secondPeakPosition = pos2 - maxDelay;
}

void CrossCorrelator::updateCorrelationStats(int channel, float correlation, float phase, float delay)
{
    bool noMatch = true;

    // channel, correlation, delay
    for(int i = 0; i < config.numWindows; i++) {
        auto currentWindowDelay = getMatrixValue(&results.lagAvgSamples, channel, i);
        auto currentPeakDeltaMax = getMatrixValue(&results.peakContrastMax, channel, i);

        auto weight = 0.0f;
        if(currentPeakDeltaMax > 0) {
            weight = correlation / currentPeakDeltaMax;
        } else {
            weight = 1.0f;
        }

        if(currentWindowDelay - 20 < delay && currentWindowDelay + 20 > delay) {
            setMatrixValue(&results.lagAvgSamples, channel, i, (currentWindowDelay + delay) / 2);
            setMatrixValue(&results.peakContrastAvg,
                           channel,
                           i,
                           (getMatrixValue(&results.peakContrastAvg, channel, i) + correlation) / 2);

            if(currentPeakDeltaMax < correlation) {
                setMatrixValue(&results.peakContrastMax, channel, i, correlation);
            } else {
                setMatrixValue(&results.peakContrastMax, channel, i, currentPeakDeltaMax - 0.0001f);
            }

            auto currentSumResults = getMatrixValue(&results.slotConfidence, channel, i);

            if(currentSumResults < 10) {
                setMatrixValue(&results.slotConfidence, channel, i, currentSumResults + weight);
            }

            noMatch = false;
        } else {
            auto currentSumResults = getMatrixValue(&results.slotConfidence, channel, i);
            if(currentSumResults > 0) {
                setMatrixValue(&results.slotConfidence, channel, i, currentSumResults - weight);
            }
        }
    }

    // channel, correlation, phase
    if(noMatch) {
        auto sum = 20;
        auto frameIndex = 0;
        for(int i = 1; i < config.numWindows; i++) {
            auto currentSumResult = getMatrixValue(&results.slotConfidence, channel, i);
            if(sum > (int) currentSumResult) {
                sum = (int) currentSumResult;
                frameIndex = i;
            }
        }

        setMatrixValue(&results.peakContrastAvg, channel, frameIndex, correlation);
        setMatrixValue(&results.phaseAvg, channel, frameIndex, phase);
        setMatrixValue(&results.slotConfidence, channel, frameIndex, 1.0f);
        setMatrixValue(&results.lagAvgSamples, channel, frameIndex, delay);
    }

    // channel
    auto coutSum = 0.0f;
    auto coutCorr = 0.0f;
    auto coutDly = 0.0f;

    for(int i = 0; i < config.numWindows; i++) {
        if(getMatrixValue(&results.slotConfidence, channel, i) > coutSum) {
            coutSum = getMatrixValue(&results.slotConfidence, channel, i);
            coutCorr = getMatrixValue(&results.peakContrastAvg, channel, i);
            coutDly = getMatrixValue(&results.lagAvgSamples, channel, i);
        }
    }

    auto currentCorrelationSumIndices = correlationSumIndices.getUnchecked(channel);
    if(coutSum > currentCorrelationSumIndices) {
        results.committedLagSamples.set(channel, (int) coutDly);

        int max = 0;
        int min = 800;

        for(int i = 1; i < results.committedLagSamples.size(); i++) {
            auto deltaSample = results.committedLagSamples.getUnchecked(i);
            if(deltaSample > max) {
                max = deltaSample;
            } else if(deltaSample < min) {
                min = deltaSample;
            }
        }

        if(minDelay > min || minDelay < min - 20) {
            minDelay = min;
        }

        auto currentDelay = 0;
        if(minDelay < 0) {
            delayHistory->currentDelayValues.set(0, std::abs(minDelay));
            for(int i = 1; i < results.committedLagSamples.size(); i++) {
                currentDelay = std::abs(results.committedLagSamples.getUnchecked(i) - minDelay);
                delayHistory->currentDelayValues.set(i, currentDelay);
            }
        } else {
            delayHistory->currentDelayValues.set(0, 0);
            for(int i = 1; i < results.committedLagSamples.size(); i++) {
                currentDelay = results.committedLagSamples.getUnchecked(i);
                delayHistory->currentDelayValues.set(i, currentDelay);
            }
        }

        if(currentCorrelationSumIndices <= 3) {
            correlationSumIndices.set(channel, currentCorrelationSumIndices + 0.5f);
        }
    }
}

/**
 * @brief Estimates sub-sample delay at a detected correlation peak by fitting a
 *        parabola to the three-point neighborhood; returns (peakIndex - maxDelayInSamples)
 *        plus the sub-sample offset, or the integer lag if the peak is at the edge.
 */
float CrossCorrelator::estimateSubSampleDelay(const std::vector<float>& correlationCurve,
                                              int peakIndex,
                                              int maxDelayInSamples)
{
    auto peakIdx = (size_t) peakIndex;
    if(peakIdx <= 0 || peakIdx >= correlationCurve.size() - 1) {
        return (float) (peakIndex - maxDelayInSamples);
    }

    auto y0 = correlationCurve[peakIdx - 1];
    auto y1 = correlationCurve[peakIdx];
    auto y2 = correlationCurve[peakIdx + 1];

    auto numerator = y0 - y2;
    auto denominator = 2.f * (y0 - 2.f * y1 + y2);
    auto offset = (denominator != 0.0f) ? (numerator / denominator) : 0.0f;

    return (float) (peakIndex - maxDelayInSamples) + offset;
}

juce::Array<bool>* CrossCorrelator::getActiveChannelsForAnalysis()
{
    return &results.channelsEnabledForAnalysis;
}

} // namespace audio_plugin::dsp
