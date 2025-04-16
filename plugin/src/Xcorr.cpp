#include "DidiCompensate/XCorr.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>

Xcorr::Xcorr() {}

Xcorr::~Xcorr() {}

void Xcorr::initialize(int inCh, int pistRef, int XcorrWndw, int maxDlyInSpl, int BuffSize, DelayState* delaySetup) {
    inChannels = inCh;
    pistaRef = pistRef;
    XcorrWindow = XcorrWndw;
    maxDelayInSpl = maxDlyInSpl;

    BufferSize = BuffSize;
    RelRingBuff = (XcorrWindow / BufferSize) + 1;

    delayState = delaySetup;
    delayState->MinDlySplVal = maxDlyInSpl;
    delayState->pistasActivasParaAnalisis.resize(inChannels);

    for(int k = 0; k < inChannels; k++) {
        delayState->pistasActivasParaAnalisis.set(k, false);

        for(int y = 0; y < RelRingBuff; y++) {
            insertarEnCuadroBidimensional(&delayState->resultDly, k, y, 0.0f);
            insertarEnCuadroBidimensional(&delayState->resultSum, k, y, 0.0f);
            insertarEnCuadroBidimensional(&delayState->resultCorr, k, y, 0.0f);
            insertarEnCuadroBidimensional(&delayState->resultFase, k, y, 0.0f);
            insertarEnCuadroBidimensional(&delayState->deltaPicoMax, k, y, 0.0f);
        }

        delayState->deltaSamples.set(k, 0);
    }

    BuffDelay.initialize(inCh, BufferSize, RelRingBuff);
    BuffersDeMuestra.setSize(2, BufferSize * RelRingBuff);
}

void Xcorr::activarPistaParaAnalisis(int Ch) {
    delayState->pistasActivasParaAnalisis.set(Ch, true);
}

void Xcorr::desactivarPistaParaAnalisis(int Ch) {
    delayState->pistasActivasParaAnalisis.set(Ch, false);
}

void Xcorr::pushBuffer(juce::AudioBuffer<float>* inData) {
    BuffDelay.pushBuffer(inData);
}

void Xcorr::analyzeChannels() {
    for(int Ch = 0; Ch < 2; Ch++) {
        delayState->ampMaxInst.set(Ch, 0.0f);
        bool analizar = delayState->pistasActivasParaAnalisis.getUnchecked(Ch);
        if(analizar && libre) {
            float maxDc = BuffDelay.getMaxMiddle(Ch); // get peak value from middle of Analisys buff
            float maxDcAnt = delayState->ampMaxGlob.getUnchecked(Ch); // get last peak value
            if(maxDc > maxDcAnt) { // if new peak is bigger than last peak
                delayState->ampMaxGlob.set(Ch, maxDc); // add to array of peaks per channel
            } else if(maxDcAnt > delayState->detectionThreshold) { //else if bigger than threshold
                delayState->ampMaxGlob.set(Ch, maxDcAnt - 0.0005f); // reduce value from peak
            }

            float promDc = BuffDelay.getProm(Ch); //get mean value from all Analisys buffer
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
        bool analizar = delayState->pistasActivasParaAnalisis.getUnchecked(Ch);
        float MaxAct = delayState->ampMaxInst.getUnchecked(Ch);
        if(analizar && MaxAct > max) {
            max = MaxAct;
            Chann = Ch;
        }
    }
    if(max > 0.000f) {
        applyXcorr(Chann);
    }
}

void Xcorr::applyXcorr(int Ch) {
    float maxDc = delayState->ampMaxInst.getUnchecked(Ch);
    float promDc = delayState->ampProm.getUnchecked(Ch);

    float maxDcRef = BuffDelay.getMaxMiddle(pistaRef);

    float maxDcAntRef = delayState->ampMaxGlob.getUnchecked(pistaRef);
    if(maxDcRef > maxDcAntRef) {
        delayState->ampMaxGlob.set(pistaRef, maxDcRef);
    } else if(maxDcAntRef > delayState->detectionThreshold) {
        delayState->ampMaxGlob.set(pistaRef, maxDcAntRef - 0.0005f);
    }
    float promDcRef = BuffDelay.getProm(pistaRef);
    delayState->ampProm.set(pistaRef, promDcRef);
    float thresholdInst =
        (delayState->ampMaxGlob.getUnchecked(pistaRef) * 0.8f) + (delayState->detectionThreshold * 0.2f);
    if(maxDcRef > delayState->detectionThreshold * 0.8f) { // agragar max - prom > 50% max
        libre = false;

        BuffersDeMuestra.copyFrom(0, 0, BuffDelay.getBufferCompletoPtr(pistaRef), BuffersDeMuestra.getNumSamples());
        BuffersDeMuestra.copyFrom(1, 0, BuffDelay.getBufferCompletoPtr(Ch), BuffersDeMuestra.getNumSamples());
        normalizar(&BuffersDeMuestra); // Normalizar

        xcorrRMVect(&BuffersDeMuestra, maxDelayInSpl); // Aplicar xCorr

        std::vector<int> out;

        fPeaks.findPeaks(XCorrResVect, out, false);
        obtenerinfoPicos(XCorrResVect, out);
        if(XCorrResDeltaPicos > 7) {
            insertarEnCuadroEstadistico(Ch, XCorrResDeltaPicos, 1.0f, XCorrResPosP1);
        }
        startTimer(50);
    }
}

void Xcorr::normalizar(juce::AudioBuffer<float>* pBuffersDeMuestra) {
    for(int Ch = 0; Ch < pBuffersDeMuestra->getNumChannels(); Ch++) {
        float maxSample = 0;
        float minSample = 0;
        float pico = 0;

        for(int smpl = 0; smpl < pBuffersDeMuestra->getNumSamples(); smpl++) {
            if(pBuffersDeMuestra->getSample(Ch, smpl) > maxSample) {
                maxSample = pBuffersDeMuestra->getSample(Ch, smpl);
                if(Ch == 1) {
                    pico = smpl;
                }
            } else if(pBuffersDeMuestra->getSample(Ch, smpl) < minSample) {
                minSample = pBuffersDeMuestra->getSample(Ch, smpl);
                if(Ch == 1) {
                    pico = smpl;
                }
            }
        }
        if(maxSample > (minSample * -1)) {
            pBuffersDeMuestra->applyGain(Ch, 0, pBuffersDeMuestra->getNumSamples(), 1 / maxSample);
        } else {
            pBuffersDeMuestra->applyGain(Ch, 0, pBuffersDeMuestra->getNumSamples(), 1 / (minSample * -1));
        }
    }
}

void Xcorr::xcorrRM(juce::AudioBuffer<float>* pBuffersDeMuestra, int maxDelayInSpl) {
    bool normalizar = false;
    if(normalizar) {
        for(int Ch = 0; Ch < pBuffersDeMuestra->getNumChannels(); Ch++) {
            float maxSample = 0;
            float minSample = 0;
            float pico = 0;

            for(int smpl = 0; smpl < pBuffersDeMuestra->getNumSamples(); smpl++) {
                if(pBuffersDeMuestra->getSample(Ch, smpl) > maxSample) {
                    maxSample = pBuffersDeMuestra->getSample(Ch, smpl);
                    if(Ch == 1) {
                        pico = smpl;
                    }
                } else if(pBuffersDeMuestra->getSample(Ch, smpl) < minSample) {
                    minSample = pBuffersDeMuestra->getSample(Ch, smpl);
                    if(Ch == 1) {
                        pico = smpl;
                    }
                }
            }
            if(maxSample > (minSample * -1)) {
                pBuffersDeMuestra->applyGain(Ch, 0, pBuffersDeMuestra->getNumSamples(), 1 / maxSample);
            } else {
                pBuffersDeMuestra->applyGain(Ch, 0, pBuffersDeMuestra->getNumSamples(), 1 / (minSample * -1));
            }
        }
    }

    const float* ptrA = pBuffersDeMuestra->getReadPointer(0);
    const float* ptrB = pBuffersDeMuestra->getReadPointer(1);

    int numSamples = pBuffersDeMuestra->getNumSamples();
    XCorrRes.clear();
    int xsdf = 0;

    for(int posCalc = numSamples - maxDelayInSpl; posCalc < numSamples + maxDelayInSpl; posCalc++) {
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
        XCorrRes.add(sum);
        xsdf++;
    }
}

void Xcorr::xcorrRMVect(juce::AudioBuffer<float>* pBuffersDeMuestra, int maxDelayInSpl) {
    bool normalizar = false;
    XCorrResVect.clear();

    const float* ptrA = pBuffersDeMuestra->getReadPointer(0);
    const float* ptrB = pBuffersDeMuestra->getReadPointer(1);

    int numSamples = pBuffersDeMuestra->getNumSamples();
    XCorrRes.clear();
    int xsdf = 0;

    for(int posCalc = numSamples - maxDelayInSpl; posCalc < numSamples + maxDelayInSpl; posCalc++) {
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
        XCorrResVect.push_back(sum);
        xsdf++;
    }
}

float Xcorr::obtenerDeltaPicos(std::vector<float> inVect, std::vector<int> outVect) {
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

float Xcorr::obtenerMaxPico(std::vector<float> inVect, std::vector<int> outVect) {
    float max1 = 0.0f;
    for(int i = 0; i < outVect.size(); ++i) {
        float actVal = inVect[outVect[i]];
        if(actVal > max1) {
            max1 = actVal;
        }
    }
    return max1;
}

void Xcorr::obtenerinfoPicos(std::vector<float> inVect, std::vector<int> outVect) {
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
    XCorrResDeltaPicos = ((max1 - max2) * 100) / max1;
    XCorrResPosP1 = pos1 - maxDelayInSpl;
    XCorrResPosP2 = pos2 - maxDelayInSpl;
}

void Xcorr::timerCallback() {
    libre = true;
    stopTimer();
}

void Xcorr::insertarEnCuadroEstadistico(int Ch, float deltaCorr, float fase, float Dly) {
    bool noHubo = true;

    for(int i = 0; i < RelRingBuff; i++) {
        float DlyAct = obtenerDeCuadroBidimensional(&delayState->resultDly, Ch, i);
        float factDeltaPicoMax = 0.0f;

        float deltaPicoMaxAct = obtenerDeCuadroBidimensional(&delayState->deltaPicoMax, Ch, i);
        if(deltaPicoMaxAct > 0) {
            factDeltaPicoMax = deltaCorr / deltaPicoMaxAct;
        } else
            factDeltaPicoMax = 1.0f;

        if(DlyAct - 20 < Dly && DlyAct + 20 > Dly) {
            insertarEnCuadroBidimensional(&delayState->resultDly, Ch, i, (DlyAct + Dly) / 2);
            insertarEnCuadroBidimensional(&delayState->resultCorr,
                                          Ch,
                                          i,
                                          (obtenerDeCuadroBidimensional(&delayState->resultCorr, Ch, i) + deltaCorr)
                                              / 2);

            if(deltaPicoMaxAct < deltaCorr) {
                insertarEnCuadroBidimensional(&delayState->deltaPicoMax, Ch, i, deltaCorr);
            } else
                insertarEnCuadroBidimensional(&delayState->deltaPicoMax, Ch, i, deltaPicoMaxAct - 0.0001f);

            float resultSumAct = obtenerDeCuadroBidimensional(&delayState->resultSum, Ch, i);

            if(resultSumAct < 10) {
                insertarEnCuadroBidimensional(&delayState->resultSum, Ch, i, resultSumAct + factDeltaPicoMax);
            }

            noHubo = false;
        } else {
            float resSumAct = obtenerDeCuadroBidimensional(&delayState->resultSum, Ch, i);
            if(resSumAct > 0) {
                //resultSum.set(i, resultSum.getUnchecked(i)-0.5f );
                insertarEnCuadroBidimensional(&delayState->resultSum, Ch, i, resSumAct - factDeltaPicoMax);
            }
        }
    }

    if(noHubo) {
        int sumTemp = 20;
        int pos = 0;
        for(int o = 0 + 1; o < RelRingBuff; o++) {
            float resSumAct = obtenerDeCuadroBidimensional(&delayState->resultSum, Ch, o);
            if(sumTemp > resSumAct) {
                sumTemp = resSumAct;
                pos = o;
            }
        }

        insertarEnCuadroBidimensional(&delayState->resultCorr, Ch, pos, deltaCorr);
        insertarEnCuadroBidimensional(&delayState->resultFase, Ch, pos, fase);
        insertarEnCuadroBidimensional(&delayState->resultSum, Ch, pos, 1.0f);
        insertarEnCuadroBidimensional(&delayState->resultDly, Ch, pos, Dly);
    }

    float coutSum = 0.0f;
    float coutCorr = 0.0f;
    float coutDly = 0.0f;

    for(int o = 0; o < RelRingBuff; o++) {
        if(obtenerDeCuadroBidimensional(&delayState->resultSum, Ch, o) > coutSum) {
            coutSum = obtenerDeCuadroBidimensional(&delayState->resultSum, Ch, o);
            coutCorr = obtenerDeCuadroBidimensional(&delayState->resultCorr, Ch, o);
            coutDly = obtenerDeCuadroBidimensional(&delayState->resultDly, Ch, o);
        }
    }
    float CorrSumIdxCh = delayState->CorrSumIdx.getUnchecked(Ch);
    if(coutSum > CorrSumIdxCh) {
        delayState->deltaSamples.set(Ch, coutDly);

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
        int dlyAnt = delayState->DelaysArrayAct.getUnchecked(Ch);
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

        std::cout << Ch;
        std::cout << "    ";
        std::cout << coutDly;
        std::cout << "    countSum: ";
        std::cout << coutSum;
        std::cout << "    DlyRef: ";
        std::cout << delayState->DelaysArrayAct.getUnchecked(0);
        std::cout << "    DlyCh: ";
        std::cout << delayState->DelaysArrayAct.getUnchecked(Ch);
        std::cout << "\n";
        if(CorrSumIdxCh <= 3) {
            delayState->CorrSumIdx.set(Ch, CorrSumIdxCh + 0.5f);
        }
    }
}

juce::Array<bool>* Xcorr::ObtenerPistasActivasParaAnalisis() {
    return &delayState->pistasActivasParaAnalisis;
}
