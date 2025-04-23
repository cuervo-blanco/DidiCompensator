#include "DidiCompensate/dsp/CrossCorrelation.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_events/juce_events.h>

namespace audio_plugin::dsp {
void CrossCorrelation::initialize(int channelCount,
                                  int referenceTrackIndex,
                                  int windowSize,
                                  int maxDelayInSamples,
                                  int bufferSize,
                                  core::DelayState* delaySetup) {
    inputChannels = channelCount;
    referenceTrack = referenceTrackIndex;
    correlationWindowSize = windowSize;
    maxDelay = maxDelayInSamples;

    this->bufferSize = bufferSize;
    relativeRingBufferSize = (windowSize / this->bufferSize) + 1;

    delayState = delaySetup;
    delayState->minimumDelayInSamples = maxDelayInSamples;
    delayState->channelsEnabledForAnalysis.resize(inputChannels);

    for(int k = 0; k < inputChannels; k++) {
        delayState->channelsEnabledForAnalysis.set(k, false);

        for(int y = 0; y < relativeRingBufferSize; y++) {
            setMatrixValue(&delayState->delayResults, k, y, 0.0f);
            setMatrixValue(&delayState->sumResults, k, y, 0.0f);
            setMatrixValue(&delayState->correlationResults, k, y, 0.0f);
            setMatrixValue(&delayState->phaseResults, k, y, 0.0f);
            setMatrixValue(&delayState->deltaPicoMax, k, y, 0.0f);
        }

        delayState->deltaSamples.set(k, 0);
    }

    delayBuffer.initialize(channelCount, this->bufferSize, relativeRingBufferSize);
    sampleBuffer.setSize(2, this->bufferSize * relativeRingBufferSize);

    auto fs = delaySetup->sampleRate;
    auto coeff = juce::dsp::IIR::Coefficients<float>::makeBandPass(fs, 1000.0, 1.0f /* Q */);
    analysisBandPassLeft.coefficients = coeff;
    analysisBandPassRight.coefficients = coeff;
}

void CrossCorrelation::enableAnalysisForChannel(int channel) {
    delayState->channelsEnabledForAnalysis.set(channel, true);
}

void CrossCorrelation::disableAnalysisForChannel(int channel) {
    delayState->channelsEnabledForAnalysis.set(channel, false);
}

void CrossCorrelation::pushBuffer(juce::AudioBuffer<float>* buffer) {
    delayBuffer.pushBuffer(buffer);
}

void CrossCorrelation::analyzeChannels() {
    for(int Ch = 0; Ch < 2; Ch++) {
        delayState->instantMaxAmplitude.set(Ch, 0.0f);
        bool canAnalyze = delayState->channelsEnabledForAnalysis.getUnchecked(Ch);
        if(isReady && canAnalyze) {
            float maxDc = delayBuffer.getMiddleBlockAmplitude(Ch); // get peak value from middle of Analisys buff
            float maxDcAnt = delayState->maxGlobalAmplitude.getUnchecked(Ch); // get last peak value
            if(maxDc > maxDcAnt) { // if new peak is bigger than last peak
                delayState->maxGlobalAmplitude.set(Ch, maxDc); // add to array of peaks per channel
            } else if(maxDcAnt > delayState->detectionThreshold) { //else if bigger than threshold
                delayState->maxGlobalAmplitude.set(Ch, maxDcAnt - 0.0005f); // reduce value from peak
            }

            float promDc = delayBuffer.getAverageAmplitude(Ch); //get mean value from all Analisys buffer
            float promDcAnt = delayState->averageAmplitude.getUnchecked(Ch); // get last mean value
            if(promDcAnt != 0) { // if is not the first time
                delayState->averageAmplitude.set(Ch, (promDcAnt + promDc) / 2); //set prom of two mean values
            } else
                delayState->averageAmplitude.set(Ch, promDc); // else set actual mean value
            // analyse dynamic to filter valid signals
            float thresholdInst =
                (delayState->maxGlobalAmplitude.getUnchecked(Ch) * 0.5f) + (delayState->detectionThreshold * 0.5f);

            if(maxDc > thresholdInst) { // detectar pico señal // agragar max - prom > 50% max
                delayState->instantMaxAmplitude.set(Ch, maxDc);
            }
        }
    }

    float max = 0.0f;
    float Chann = 0;
    for(int Ch = 0; Ch < 2; Ch++) {
        bool canAnalyze = delayState->channelsEnabledForAnalysis.getUnchecked(Ch);
        float MaxAct = delayState->instantMaxAmplitude.getUnchecked(Ch);
        if(canAnalyze && MaxAct > max) {
            max = MaxAct;
            Chann = Ch;
        }
    }
    if(max > 0.000f) {
        applyCrossCorrelation(Chann);
    }
}

void CrossCorrelation::applyCrossCorrelation(int channel) {
    float maxDc = delayState->instantMaxAmplitude.getUnchecked(channel);
    float promDc = delayState->averageAmplitude.getUnchecked(channel);

    float maxDcRef = delayBuffer.getMiddleBlockAmplitude(referenceTrack);

    float maxDcAntRef = delayState->maxGlobalAmplitude.getUnchecked(referenceTrack);
    if(maxDcRef > maxDcAntRef) {
        delayState->maxGlobalAmplitude.set(referenceTrack, maxDcRef);
    } else if(maxDcAntRef > delayState->detectionThreshold) {
        delayState->maxGlobalAmplitude.set(referenceTrack, maxDcAntRef - 0.0005f);
    }
    float promDcRef = delayBuffer.getAverageAmplitude(referenceTrack);
    delayState->averageAmplitude.set(referenceTrack, promDcRef);
    float thresholdInst =
        (delayState->maxGlobalAmplitude.getUnchecked(referenceTrack) * 0.8f) + (delayState->detectionThreshold * 0.2f);
    if(maxDcRef > delayState->detectionThreshold * 0.8f) { // agragar max - prom > 50% max
        isReady = false;

        sampleBuffer.copyFrom(0, 0, delayBuffer.getLinearBufferPtr(referenceTrack), sampleBuffer.getNumSamples());
        sampleBuffer.copyFrom(1, 0, delayBuffer.getLinearBufferPtr(channel), sampleBuffer.getNumSamples());
        normalize(&sampleBuffer); // Normalizar

        //        auto audioBlock = juce::dsp::AudioBlock<float>(sampleBuffer);
        //        auto leftBlock = audioBlock.getSingleChannelBlock(0);
        //        auto rightBlock = audioBlock.getSingleChannelBlock(1);
        //
        //        juce::dsp::ProcessContextReplacing<float> contextL(leftBlock);
        //        juce::dsp::ProcessContextReplacing<float> contextR(rightBlock);
        //
        //        analysisBandPassLeft.process(contextL);
        //        analysisBandPassRight.process(contextR);

        computeCrossCorrelationVector(&sampleBuffer, maxDelay); // Aplicar crossCorrelation

        std::vector<int> out;

        peakFinder.findPeaks(correlationResultsVector, out, false);
        getPeakInfo(correlationResultsVector, out);
        if(peakContrastRatio > 7) {
            updateCorrelationStats(channel, peakContrastRatio, 1.0f, firstPeakPosition);
        }
        startTimer(50);
    }
}

void CrossCorrelation::normalize(juce::AudioBuffer<float>* buffer) {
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

void CrossCorrelation::computeCrossCorrelation(juce::AudioBuffer<float>* buffer, int maxDelayInSamples) {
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

void CrossCorrelation::computeCrossCorrelationVector(juce::AudioBuffer<float>* buffer, int maxDelayInSamples) {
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

float CrossCorrelation::getDeltaPeaks(std::vector<float> inVect, std::vector<int> outVect) {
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

float CrossCorrelation::getMaxPeak(std::vector<float> inVect, std::vector<int> outVect) {
    float max1 = 0.0f;
    for(int i = 0; i < outVect.size(); ++i) {
        float actVal = inVect[outVect[i]];
        if(actVal > max1) {
            max1 = actVal;
        }
    }
    return max1;
}

void CrossCorrelation::getPeakInfo(std::vector<float> inVect, std::vector<int> outVect) {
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

void CrossCorrelation::timerCallback() {
    isReady = true;
    stopTimer();
}

void CrossCorrelation::updateCorrelationStats(int channel, float correlation, float phase, float delay) {
    bool noHubo = true;

    for(int i = 0; i < relativeRingBufferSize; i++) {
        float DlyAct = getMatrixValue(&delayState->delayResults, channel, i);
        float factDeltaPicoMax = 0.0f;

        float deltaPicoMaxAct = getMatrixValue(&delayState->deltaPicoMax, channel, i);
        if(deltaPicoMaxAct > 0) {
            factDeltaPicoMax = correlation / deltaPicoMaxAct;
        } else {
            factDeltaPicoMax = 1.0f;
        }

        const int tolerance = juce::roundToInt(0.05f * maxDelay); // 5 %
        //if (std::abs(DlyAct - delay) <= tolerance) {
        if(DlyAct - 20 < delay && DlyAct + 20 > delay) {
            setMatrixValue(&delayState->delayResults, channel, i, (DlyAct + delay) / 2);
            setMatrixValue(&delayState->correlationResults,
                           channel,
                           i,
                           (getMatrixValue(&delayState->correlationResults, channel, i) + correlation) / 2);

            if(deltaPicoMaxAct < correlation) {
                setMatrixValue(&delayState->deltaPicoMax, channel, i, correlation);
            } else {
                setMatrixValue(&delayState->deltaPicoMax, channel, i, deltaPicoMaxAct - 0.0001f);
            }

            float sumResultsAct = getMatrixValue(&delayState->sumResults, channel, i);

            if(sumResultsAct < 10) {
                setMatrixValue(&delayState->sumResults, channel, i, sumResultsAct + factDeltaPicoMax);
            }

            noHubo = false;
        } else {
            float resSumAct = getMatrixValue(&delayState->sumResults, channel, i);
            if(resSumAct > 0) {
                setMatrixValue(&delayState->sumResults, channel, i, resSumAct - factDeltaPicoMax);
            }
        }
    }

    if(noHubo) {
        int sumTemp = 20;
        int pos = 0;
        for(int o = 0 + 1; o < relativeRingBufferSize; o++) {
            float resSumAct = getMatrixValue(&delayState->sumResults, channel, o);
            if(sumTemp > resSumAct) {
                sumTemp = resSumAct;
                pos = o;
            }
        }

        setMatrixValue(&delayState->correlationResults, channel, pos, correlation);
        setMatrixValue(&delayState->phaseResults, channel, pos, phase);
        setMatrixValue(&delayState->sumResults, channel, pos, 1.0f);
        setMatrixValue(&delayState->delayResults, channel, pos, delay);
    }

    float coutSum = 0.0f;
    float coutCorr = 0.0f;
    float coutDly = 0.0f;

    for(int o = 0; o < relativeRingBufferSize; o++) {
        if(getMatrixValue(&delayState->sumResults, channel, o) > coutSum) {
            coutSum = getMatrixValue(&delayState->sumResults, channel, o);
            coutCorr = getMatrixValue(&delayState->correlationResults, channel, o);
            coutDly = getMatrixValue(&delayState->delayResults, channel, o);
        }
    }
    float correlationSumIndicesCh = delayState->correlationSumIndices.getUnchecked(channel);
    if(coutSum > correlationSumIndicesCh) {
        delayState->deltaSamples.set(channel, coutDly);

        int max = 0;
        int min = 800;

        for(int i = 1; i < delayState->deltaSamples.size(); i++) {
            int numAct = delayState->deltaSamples.getUnchecked(i);
            if(numAct > max) {
                max = numAct;
            } else if(numAct < min) {
                min = numAct;
            }
        }

        if(delayState->minimumDelayInSamples > min || delayState->minimumDelayInSamples < min - 20) {
            delayState->minimumDelayInSamples = min;
        }

        int dlyAct = 0;
        int dlyAnt = delayState->currentDelayValues.getUnchecked(channel);
        if(delayState->minimumDelayInSamples < 0) {
            delayState->currentDelayValues.set(0, std::abs(delayState->minimumDelayInSamples));
            for(int i = 1; i < delayState->deltaSamples.size(); i++) {
                dlyAct = std::abs(delayState->deltaSamples.getUnchecked(i) - delayState->minimumDelayInSamples);
                delayState->currentDelayValues.set(i, dlyAct);
            }
        } else {
            delayState->currentDelayValues.set(0, 0);
            for(int i = 1; i < delayState->deltaSamples.size(); i++) {
                dlyAct = delayState->deltaSamples.getUnchecked(i);
                delayState->currentDelayValues.set(i, dlyAct);
            }
        }

        std::cout << channel;
        std::cout << "    ";
        std::cout << coutDly;
        std::cout << "    countSum: ";
        std::cout << coutSum;
        std::cout << "    DlyRef: ";
        std::cout << delayState->currentDelayValues.getUnchecked(0);
        std::cout << "    DlyCh: ";
        std::cout << delayState->currentDelayValues.getUnchecked(channel);
        std::cout << "\n";
        if(correlationSumIndicesCh <= 3) {
            delayState->correlationSumIndices.set(channel, correlationSumIndicesCh + 0.5f);
        }
    }
}

float CrossCorrelation::estimateSubSampleDelay(const std::vector<float>& corr, int peakIndex, int maxDelay) {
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

juce::Array<bool>* CrossCorrelation::getActiveChannelsForAnalysis() {
    return &delayState->channelsEnabledForAnalysis;
}

} // namespace audio_plugin::dsp
