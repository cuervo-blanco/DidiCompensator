#include "DidiCompensate/dsp/XCorr.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>

namespace audio_plugin::dsp {
void XCorr::initialize(int channelCount,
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
    delayState->MinDlySplVal = maxDelayInSamples;
    delayState->pistasActivasParaAnalisis.resize(inputChannels);

    for(int k = 0; k < inputChannels; k++) {
        delayState->pistasActivasParaAnalisis.set(k, false);

        for(int y = 0; y < relativeRingBufferSize; y++) {
            setMatrixValue(&delayState->resultDly, k, y, 0.0f);
            setMatrixValue(&delayState->resultSum, k, y, 0.0f);
            setMatrixValue(&delayState->resultCorr, k, y, 0.0f);
            setMatrixValue(&delayState->resultFase, k, y, 0.0f);
            setMatrixValue(&delayState->deltaPicoMax, k, y, 0.0f);
        }

        delayState->deltaSamples.set(k, 0);
    }

    delayBuffer.initialize(channelCount, this->bufferSize, relativeRingBufferSize);
    sampleBuffer.setSize(2, this->bufferSize * relativeRingBufferSize);
}

void XCorr::enableAnalysisForChannel(int channel) {
    delayState->pistasActivasParaAnalisis.set(channel, true);
}

void XCorr::disableAnalysisForChannel(int channel) {
    delayState->pistasActivasParaAnalisis.set(channel, false);
}

void XCorr::pushBuffer(juce::AudioBuffer<float>* buffer) {
    delayBuffer.pushBuffer(buffer);
}

void XCorr::analyzeChannels() {
    for(int Ch = 0; Ch < 2; Ch++) {
        delayState->ampMaxInst.set(Ch, 0.0f);
        bool canAnalyze = delayState->pistasActivasParaAnalisis.getUnchecked(Ch);
        if(isReady && canAnalyze) {
            float maxDc = delayBuffer.getMaxMiddle(Ch); // get peak value from middle of Analisys buff
            float maxDcAnt = delayState->ampMaxGlob.getUnchecked(Ch); // get last peak value
            if(maxDc > maxDcAnt) { // if new peak is bigger than last peak
                delayState->ampMaxGlob.set(Ch, maxDc); // add to array of peaks per channel
            } else if(maxDcAnt > delayState->detectionThreshold) { //else if bigger than threshold
                delayState->ampMaxGlob.set(Ch, maxDcAnt - 0.0005f); // reduce value from peak
            }

            float promDc = delayBuffer.getProm(Ch); //get mean value from all Analisys buffer
            float promDcAnt = delayState->ampProm.getUnchecked(Ch); // get last mean value
            if(promDcAnt != 0) { // if is not the first time
                delayState->ampProm.set(Ch, (promDcAnt + promDc) / 2); //set prom of two mean values
            } else
                delayState->ampProm.set(Ch, promDc); // else set actual mean value
            // analyse dynamic to filter valid signals
            float thresholdInst =
                (delayState->ampMaxGlob.getUnchecked(Ch) * 0.5f) + (delayState->detectionThreshold * 0.5f);

            if(maxDc > thresholdInst) { // detectar pico señal // agragar max - prom > 50% max
                delayState->ampMaxInst.set(Ch, maxDc);
            }
        }
    }

    float max = 0.0f;
    float Chann = 0;
    for(int Ch = 0; Ch < 2; Ch++) {
        bool canAnalyze = delayState->pistasActivasParaAnalisis.getUnchecked(Ch);
        float MaxAct = delayState->ampMaxInst.getUnchecked(Ch);
        if(canAnalyze && MaxAct > max) {
            max = MaxAct;
            Chann = Ch;
        }
    }
    if(max > 0.000f) {
        applyCrossCorrelation(Chann);
    }
}

void XCorr::applyCrossCorrelation(int channel) {
    float maxDc = delayState->ampMaxInst.getUnchecked(channel);
    float promDc = delayState->ampProm.getUnchecked(channel);

    float maxDcRef = delayBuffer.getMaxMiddle(referenceTrack);

    float maxDcAntRef = delayState->ampMaxGlob.getUnchecked(referenceTrack);
    if(maxDcRef > maxDcAntRef) {
        delayState->ampMaxGlob.set(referenceTrack, maxDcRef);
    } else if(maxDcAntRef > delayState->detectionThreshold) {
        delayState->ampMaxGlob.set(referenceTrack, maxDcAntRef - 0.0005f);
    }
    float promDcRef = delayBuffer.getProm(referenceTrack);
    delayState->ampProm.set(referenceTrack, promDcRef);
    float thresholdInst =
        (delayState->ampMaxGlob.getUnchecked(referenceTrack) * 0.8f) + (delayState->detectionThreshold * 0.2f);
    if(maxDcRef > delayState->detectionThreshold * 0.8f) { // agragar max - prom > 50% max
        isReady = false;

        sampleBuffer.copyFrom(0, 0, delayBuffer.getBufferCompletoPtr(referenceTrack), sampleBuffer.getNumSamples());
        sampleBuffer.copyFrom(1, 0, delayBuffer.getBufferCompletoPtr(channel), sampleBuffer.getNumSamples());
        normalize(&sampleBuffer); // Normalizar

        computeCrossCorrelationVector(&sampleBuffer, maxDelay); // Aplicar xCorr

        std::vector<int> out;

        peakFinder.findPeaks(correlationResultsVector, out, false);
        getPeakInfo(correlationResultsVector, out);
        if(peakContrastRatio > 7) {
            updateCorrelationStats(channel, peakContrastRatio, 1.0f, firstPeakPosition);
        }
        startTimer(50);
    }
}

void XCorr::normalize(juce::AudioBuffer<float>* buffer) {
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

void XCorr::computeCrossCorrelation(juce::AudioBuffer<float>* buffer, int maxDelayInSamples) {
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

void XCorr::computeCrossCorrelationVector(juce::AudioBuffer<float>* buffer, int maxDelayInSamples) {
    bool normalizar = false;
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

float XCorr::getDeltaPeaks(std::vector<float> inVect, std::vector<int> outVect) {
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

float XCorr::getMaxPeak(std::vector<float> inVect, std::vector<int> outVect) {
    float max1 = 0.0f;
    for(int i = 0; i < outVect.size(); ++i) {
        float actVal = inVect[outVect[i]];
        if(actVal > max1) {
            max1 = actVal;
        }
    }
    return max1;
}

void XCorr::getPeakInfo(std::vector<float> inVect, std::vector<int> outVect) {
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
    peakContrastRatio = ((max1 - max2) * 100) / max1;
    firstPeakPosition = pos1 - maxDelay;
    secondPeakPosition = pos2 - maxDelay;
}

void XCorr::timerCallback() {
    isReady = true;
    stopTimer();
}

void XCorr::updateCorrelationStats(int channel, float correlation, float phase, float delay) {
    bool noHubo = true;

    for(int i = 0; i < relativeRingBufferSize; i++) {
        float DlyAct = getMatrixValue(&delayState->resultDly, channel, i);
        float factDeltaPicoMax = 0.0f;

        float deltaPicoMaxAct = getMatrixValue(&delayState->deltaPicoMax, channel, i);
        if(deltaPicoMaxAct > 0) {
            factDeltaPicoMax = correlation / deltaPicoMaxAct;
        } else
            factDeltaPicoMax = 1.0f;

        if(DlyAct - 20 < delay && DlyAct + 20 > delay) {
            setMatrixValue(&delayState->resultDly, channel, i, (DlyAct + delay) / 2);
            setMatrixValue(&delayState->resultCorr,
                           channel,
                           i,
                           (getMatrixValue(&delayState->resultCorr, channel, i) + correlation) / 2);

            if(deltaPicoMaxAct < correlation) {
                setMatrixValue(&delayState->deltaPicoMax, channel, i, correlation);
            } else
                setMatrixValue(&delayState->deltaPicoMax, channel, i, deltaPicoMaxAct - 0.0001f);

            float resultSumAct = getMatrixValue(&delayState->resultSum, channel, i);

            if(resultSumAct < 10) {
                setMatrixValue(&delayState->resultSum, channel, i, resultSumAct + factDeltaPicoMax);
            }

            noHubo = false;
        } else {
            float resSumAct = getMatrixValue(&delayState->resultSum, channel, i);
            if(resSumAct > 0) {
                setMatrixValue(&delayState->resultSum, channel, i, resSumAct - factDeltaPicoMax);
            }
        }
    }

    if(noHubo) {
        int sumTemp = 20;
        int pos = 0;
        for(int o = 0 + 1; o < relativeRingBufferSize; o++) {
            float resSumAct = getMatrixValue(&delayState->resultSum, channel, o);
            if(sumTemp > resSumAct) {
                sumTemp = resSumAct;
                pos = o;
            }
        }

        setMatrixValue(&delayState->resultCorr, channel, pos, correlation);
        setMatrixValue(&delayState->resultFase, channel, pos, phase);
        setMatrixValue(&delayState->resultSum, channel, pos, 1.0f);
        setMatrixValue(&delayState->resultDly, channel, pos, delay);
    }

    float coutSum = 0.0f;
    float coutCorr = 0.0f;
    float coutDly = 0.0f;

    for(int o = 0; o < relativeRingBufferSize; o++) {
        if(getMatrixValue(&delayState->resultSum, channel, o) > coutSum) {
            coutSum = getMatrixValue(&delayState->resultSum, channel, o);
            coutCorr = getMatrixValue(&delayState->resultCorr, channel, o);
            coutDly = getMatrixValue(&delayState->resultDly, channel, o);
        }
    }
    float CorrSumIdxCh = delayState->CorrSumIdx.getUnchecked(channel);
    if(coutSum > CorrSumIdxCh) {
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

        if(delayState->MinDlySplVal > min || delayState->MinDlySplVal < min - 20) {
            delayState->MinDlySplVal = min;
        }

        int dlyAct = 0;
        int dlyAnt = delayState->DelaysArrayAct.getUnchecked(channel);
        if(delayState->MinDlySplVal < 0) {
            delayState->DelaysArrayAct.set(0, std::abs(delayState->MinDlySplVal));
            for(int i = 1; i < delayState->deltaSamples.size(); i++) {
                dlyAct = std::abs(delayState->deltaSamples.getUnchecked(i) - delayState->MinDlySplVal);
                delayState->DelaysArrayAct.set(i, dlyAct);
            }
        } else {
            delayState->DelaysArrayAct.set(0, 0);
            for(int i = 1; i < delayState->deltaSamples.size(); i++) {
                dlyAct = delayState->deltaSamples.getUnchecked(i);
                delayState->DelaysArrayAct.set(i, dlyAct);
            }
        }

        std::cout << channel;
        std::cout << "    ";
        std::cout << coutDly;
        std::cout << "    countSum: ";
        std::cout << coutSum;
        std::cout << "    DlyRef: ";
        std::cout << delayState->DelaysArrayAct.getUnchecked(0);
        std::cout << "    DlyCh: ";
        std::cout << delayState->DelaysArrayAct.getUnchecked(channel);
        std::cout << "\n";
        if(CorrSumIdxCh <= 3) {
            delayState->CorrSumIdx.set(channel, CorrSumIdxCh + 0.5f);
        }
    }
}

juce::Array<bool>* XCorr::getActiveChannelsForAnalysis() {
    return &delayState->pistasActivasParaAnalisis;
}
} // namespace audio_plugin::dsp
