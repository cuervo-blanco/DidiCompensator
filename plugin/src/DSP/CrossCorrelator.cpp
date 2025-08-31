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
            setMatrixValue(&results.delayResults, ch, win, 0.0f);
            setMatrixValue(&results.sumResults, ch, win, 0.0f);
            setMatrixValue(&results.correlationResults, ch, win, 0.0f);
            setMatrixValue(&results.phaseResults, ch, win, 0.0f);
            setMatrixValue(&results.deltaPicoMax, ch, win, 0.0f);
        }

        results.deltaSamples.set(ch, 0);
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

    const float gate = std::max(threshold * 0.6f, getAdaptiveThreshold(refTrack, threshold, 0.8f));
    if(referenceAmp > gate) {
        isReady = false;

        const auto* referenceBuffer = analysisBuffer.getLinearBufferPtr(refTrack);
        const auto* channelBuffer = analysisBuffer.getLinearBufferPtr(channel);
        const auto size = internalBuffer.getNumSamples();
        internalBuffer.copyFrom(0, 0, referenceBuffer, size);
        internalBuffer.copyFrom(1, 0, channelBuffer, size);

        normalize(&internalBuffer);

        computeCrossCorrelatorVector(&internalBuffer, maxDelay);

        std::vector<int> out;

        peakFinder.findPeaks(correlationResultsVector, out, false);
        getPeakInfo(correlationResultsVector, out);
        if(peakContrastRatio > 7) {
            updateCorrelationStats(channel, peakContrastRatio, 1.0f, firstPeakPosition);
        }

        analysisClock.start(50.0);
    }
    if(referenceAmp > threshold * 0.8f) {
        isReady = false;

        internalBuffer.copyFrom(0, 0, analysisBuffer.getLinearBufferPtr(refTrack), internalBuffer.getNumSamples());
        internalBuffer.copyFrom(1, 0, analysisBuffer.getLinearBufferPtr(channel), internalBuffer.getNumSamples());
        normalize(&internalBuffer);

        computeCrossCorrelatorVector(&internalBuffer, maxDelay);

        std::vector<int> out;

        peakFinder.findPeaks(correlationResultsVector, out, false);
        getPeakInfo(correlationResultsVector, out);
        if(peakContrastRatio > 7) {
            updateCorrelationStats(channel, peakContrastRatio, 1.0f, firstPeakPosition);
        }
        analysisClock.start(50.0);
    }
}

float CrossCorrelator::getAdaptiveThreshold(int channel, float threshold, float peakWeight) const
{
    const float peak = stats.maxGlobalAmplitude.getUnchecked(channel);
    const float thresholdWeight = 1.0f - peakWeight;
    return (peak * peakWeight) + (threshold * thresholdWeight);
}

void CrossCorrelator::normalize(juce::AudioBuffer<float>* buffer)
{
    for(int Ch = 0; Ch < buffer->getNumChannels(); Ch++) {
        float maxSample = 0;
        float minSample = 0;
        float pico = 0;

        for(int smpl = 0; smpl < buffer->getNumSamples(); smpl++) {
            if(buffer->getSample(Ch, smpl) > maxSample) {
                maxSample = buffer->getSample(Ch, smpl);
                if(Ch == 1) {
                    pico = smpl;
                }
            } else if(buffer->getSample(Ch, smpl) < minSample) {
                minSample = buffer->getSample(Ch, smpl);
                if(Ch == 1) {
                    pico = smpl;
                }
            }
        }
        if(maxSample > (minSample * -1)) {
            buffer->applyGain(Ch, 0, buffer->getNumSamples(), 1 / maxSample);
        } else {
            buffer->applyGain(Ch, 0, buffer->getNumSamples(), 1 / (minSample * -1));
        }
    }
}

void CrossCorrelator::computeCrossCorrelator(juce::AudioBuffer<float>* buffer, int maxDelayInSamples)
{
    bool normalizar = false;
    if(normalizar) {
        for(int Ch = 0; Ch < buffer->getNumChannels(); Ch++) {
            float maxSample = 0;
            float minSample = 0;
            float pico = 0;

            for(int smpl = 0; smpl < buffer->getNumSamples(); smpl++) {
                if(buffer->getSample(Ch, smpl) > maxSample) {
                    maxSample = buffer->getSample(Ch, smpl);
                    if(Ch == 1) {
                        pico = smpl;
                    }
                } else if(buffer->getSample(Ch, smpl) < minSample) {
                    minSample = buffer->getSample(Ch, smpl);
                    if(Ch == 1) {
                        pico = smpl;
                    }
                }
            }
            if(maxSample > (minSample * -1)) {
                buffer->applyGain(Ch, 0, buffer->getNumSamples(), 1 / maxSample);
            } else {
                buffer->applyGain(Ch, 0, buffer->getNumSamples(), 1 / (minSample * -1));
            }
        }
    }

    const float* ptrA = buffer->getReadPointer(0);
    const float* ptrB = buffer->getReadPointer(1);

    int numSamples = buffer->getNumSamples();
    correlationResults.clear();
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
                //int asd = (numSamples-numCalc)+calc;
                sum += ptrA[(numSamples - numCalc) + calc] * ptrB[calc];
                //std::cout << asd;
                //std::cout << "\n";
            }
        }
        correlationResults.add(sum);
        xsdf++;
    }
}

void CrossCorrelator::computeCrossCorrelatorVector(juce::AudioBuffer<float>* buffer, int maxDelayInSamples)
{
    correlationResultsVector.clear();

    const float* ptrA = buffer->getReadPointer(0);
    const float* ptrB = buffer->getReadPointer(1);

    int numSamples = buffer->getNumSamples();
    correlationResults.clear();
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
        correlationResultsVector.push_back(sum);
        xsdf++;
    }
}

float CrossCorrelator::getDeltaPeaks(std::vector<float> inVect, std::vector<int> outVect)
{
    float max1 = 0.0f;
    float max2 = 0.0f;

    for(int i = 0; i < outVect.size(); ++i) {
        float actVal = inVect[outVect[i]];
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

float CrossCorrelator::getMaxPeak(std::vector<float> inVect, std::vector<int> outVect)
{
    float max1 = 0.0f;
    for(int i = 0; i < outVect.size(); ++i) {
        float actVal = inVect[outVect[i]];
        if(actVal > max1) {
            max1 = actVal;
        }
    }
    return max1;
}

void CrossCorrelator::getPeakInfo(std::vector<float> inVect, std::vector<int> outVect)
{
    float max1 = 0.0f;
    float max2 = 0.0f;
    int pos1 = 0;
    int pos2 = 0;

    for(int i = 0; i < outVect.size(); ++i) {
        float actVal = inVect[outVect[i]];
        if(actVal > max1) {
            max2 = max1;
            pos2 = pos1;
            max1 = actVal;
            pos1 = outVect[i];
        } else if(actVal > max2) {
            max2 = actVal;
            pos2 = outVect[i];
        }
    }
    float refinedDelay = estimateSubSampleDelay(correlationResultsVector, pos1, maxDelay);

    peakContrastRatio = ((max1 - max2) * 100) / max1;
    //firstPeakPosition = pos1 - maxDelay;
    firstPeakPosition = refinedDelay;
    secondPeakPosition = pos2 - maxDelay;
}

void CrossCorrelator::updateCorrelationStats(int channel, float correlation, float phase, float delay)
{
    bool noHubo = true;

    for(int i = 0; i < config.numWindows; i++) {
        float DlyAct = getMatrixValue(&results.delayResults, channel, i);
        float factDeltaPicoMax = 0.0f;

        float deltaPicoMaxAct = getMatrixValue(&results.deltaPicoMax, channel, i);
        if(deltaPicoMaxAct > 0) {
            factDeltaPicoMax = correlation / deltaPicoMaxAct;
        } else {
            factDeltaPicoMax = 1.0f;
        }

        const int tolerance = juce::roundToInt(0.05f * maxDelay); // 5 %
        //if (std::abs(DlyAct - delay) <= tolerance) {
        if(DlyAct - 20 < delay && DlyAct + 20 > delay) {
            setMatrixValue(&results.delayResults, channel, i, (DlyAct + delay) / 2);
            setMatrixValue(&results.correlationResults,
                           channel,
                           i,
                           (getMatrixValue(&results.correlationResults, channel, i) + correlation) / 2);

            if(deltaPicoMaxAct < correlation) {
                setMatrixValue(&results.deltaPicoMax, channel, i, correlation);
            } else {
                setMatrixValue(&results.deltaPicoMax, channel, i, deltaPicoMaxAct - 0.0001f);
            }

            float sumResultsAct = getMatrixValue(&results.sumResults, channel, i);

            if(sumResultsAct < 10) {
                setMatrixValue(&results.sumResults, channel, i, sumResultsAct + factDeltaPicoMax);
            }

            noHubo = false;
        } else {
            float resSumAct = getMatrixValue(&results.sumResults, channel, i);
            if(resSumAct > 0) {
                setMatrixValue(&results.sumResults, channel, i, resSumAct - factDeltaPicoMax);
            }
        }
    }

    if(noHubo) {
        int sumTemp = 20;
        int pos = 0;
        for(int o = 0 + 1; o < config.numWindows; o++) {
            float resSumAct = getMatrixValue(&results.sumResults, channel, o);
            if(sumTemp > resSumAct) {
                sumTemp = resSumAct;
                pos = o;
            }
        }

        setMatrixValue(&results.correlationResults, channel, pos, correlation);
        setMatrixValue(&results.phaseResults, channel, pos, phase);
        setMatrixValue(&results.sumResults, channel, pos, 1.0f);
        setMatrixValue(&results.delayResults, channel, pos, delay);
    }

    float coutSum = 0.0f;
    float coutCorr = 0.0f;
    float coutDly = 0.0f;

    for(int o = 0; o < config.numWindows; o++) {
        if(getMatrixValue(&results.sumResults, channel, o) > coutSum) {
            coutSum = getMatrixValue(&results.sumResults, channel, o);
            coutCorr = getMatrixValue(&results.correlationResults, channel, o);
            coutDly = getMatrixValue(&results.delayResults, channel, o);
        }
    }
    float correlationSumIndicesCh = correlationSumIndices.getUnchecked(channel);
    if(coutSum > correlationSumIndicesCh) {
        results.deltaSamples.set(channel, coutDly);

        int max = 0;
        int min = 800;

        for(int i = 1; i < results.deltaSamples.size(); i++) {
            int numAct = results.deltaSamples.getUnchecked(i);
            if(numAct > max) {
                max = numAct;
            } else if(numAct < min) {
                min = numAct;
            }
        }

        if(minDelay > min || minDelay < min - 20) {
            minDelay = min;
        }

        int dlyAct = 0;
        int dlyAnt = delayHistory->currentDelayValues.getUnchecked(channel);
        if(minDelay < 0) {
            delayHistory->currentDelayValues.set(0, std::abs(minDelay));
            for(int i = 1; i < results.deltaSamples.size(); i++) {
                dlyAct = std::abs(results.deltaSamples.getUnchecked(i) - minDelay);
                delayHistory->currentDelayValues.set(i, dlyAct);
            }
        } else {
            delayHistory->currentDelayValues.set(0, 0);
            for(int i = 1; i < results.deltaSamples.size(); i++) {
                dlyAct = results.deltaSamples.getUnchecked(i);
                delayHistory->currentDelayValues.set(i, dlyAct);
            }
        }

        std::cout << channel;
        std::cout << "    ";
        std::cout << coutDly;
        std::cout << "    countSum: ";
        std::cout << coutSum;
        std::cout << "    DlyRef: ";
        std::cout << delayHistory->currentDelayValues.getUnchecked(0);
        std::cout << "    DlyCh: ";
        std::cout << delayHistory->currentDelayValues.getUnchecked(channel);
        std::cout << "\n";
        if(correlationSumIndicesCh <= 3) {
            correlationSumIndices.set(channel, correlationSumIndicesCh + 0.5f);
        }
    }
}

float CrossCorrelator::estimateSubSampleDelay(const std::vector<float>& corr, int peakIndex, int maxDelay)
{
    if(peakIndex <= 0 || peakIndex >= (int) corr.size() - 1)
        return (float) (peakIndex - maxDelay); // can't interpolate at edges

    float y0 = corr[peakIndex - 1];
    float y1 = corr[peakIndex];
    float y2 = corr[peakIndex + 1];

    float numerator = y0 - y2;
    float denominator = 2 * (y0 - 2 * y1 + y2);
    float offset = (denominator != 0.0f) ? (0.5f * numerator / denominator) : 0.0f;

    return (float) (peakIndex - maxDelay) + offset;
}

juce::Array<bool>* CrossCorrelator::getActiveChannelsForAnalysis()
{
    return &results.channelsEnabledForAnalysis;
}

} // namespace audio_plugin::dsp
