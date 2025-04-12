#include "DidiCompensate/Xcorr.h"

#include <juce_audio_basics/juce_audio_basics.h> // AudioBuffer, applyGain, Array, etc.
#include <juce_core/juce_core.h>                 // jassert, std::abs, etc.
#include <juce_events/juce_events.h>             // Timer


//==============================================================================
Xcorr::Xcorr()
{
    // In your constructor, you should add any child components, and
    // initialise any special settings that your component needs.

}

Xcorr::~Xcorr()
{
}

void Xcorr::inicializar (int inCh, int pistRef, int XcorrWndw, int maxDlyInSpl, int BuffSize, dlyCompVars* DlyCompVars) {
    inChannels = inCh;
    pistaRef = pistRef;
    XcorrWindow = XcorrWndw;
    maxDelayInSpl = maxDlyInSpl;

    BufferSize = BuffSize;
    RelRingBuff = (XcorrWindow/BufferSize)+1;


    pDlyCompVars = DlyCompVars;
    pDlyCompVars->MinDlySplVal = maxDlyInSpl;
    //pDlyCompVars->DelaysArrayAct = DelaysAct;
    //pDlyCompVars->pistasActivasParaAnalisis.clear();
    pDlyCompVars->pistasActivasParaAnalisis.resize(inChannels);

    for (int k = 0 ; k <inChannels ; k++) {
        pDlyCompVars->pistasActivasParaAnalisis.set(k, false);

        //pDlyCompVars->ampMax.set(k, 0.0f);
        //pDlyCompVars->ampProm.set(k, 0.0f);
        for (int y = 0 ; y < RelRingBuff ; y++) {
            //insertarEnCuadroBidimensional(&ampProm, k, y, 0.0f);  // trabajo de análisis
            //(&pDlyCompVars->ampMax, k, y, 0.0f);   // // trabajo de análisis
            /*insertarEnCuadroBidimensional(&ampPromB, k, 1, tresholdDetect);  // promedio max de pista
            insertarEnCuadroBidimensional(&pDlyCompVars->ampMax, k, 1, 0.0f);   // promedio prom de pista */ // individualizar umbral por pistas
            insertarEnCuadroBidimensional(&pDlyCompVars->resultDly, k, y, 0.0f);
            insertarEnCuadroBidimensional(&pDlyCompVars->resultSum, k, y, 0.0f);
            insertarEnCuadroBidimensional(&pDlyCompVars->resultCorr, k, y, 0.0f);
            insertarEnCuadroBidimensional(&pDlyCompVars->resultFase, k, y, 0.0f);
            insertarEnCuadroBidimensional(&pDlyCompVars->deltaPicoMax, k, y, 0.0f);
        }

        pDlyCompVars->deltaSamples.set(k, 0);

    }

    BuffDelay.initialize(inCh, BufferSize, RelRingBuff);
    BuffersDeMuestra.setSize(2, BufferSize*RelRingBuff);
}

void Xcorr::activarPistaParaAnalisis(int Ch) {
    pDlyCompVars->pistasActivasParaAnalisis.set(Ch, true);
}

void Xcorr::desactivarPistaParaAnalisis(int Ch) {
    pDlyCompVars->pistasActivasParaAnalisis.set(Ch, false);
}

void Xcorr::pushBuffer (juce::AudioBuffer<float>* inData) {
    BuffDelay.pushBuffer(inData);
}

void Xcorr::AnalizarCanales() {

    for (int Ch = 0; Ch < 2; Ch++) {
        //insertarEnCuadroBidimensional(&pDlyCompVars->ampMax, Ch, 0, 0.0f);
        pDlyCompVars->ampMaxInst.set(Ch, 0.0f);
        bool analizar = pDlyCompVars->pistasActivasParaAnalisis.getUnchecked(Ch);
        if (analizar && libre) {
            // Delay compensation
            float maxDc = BuffDelay.getMaxMiddle(Ch); // get peak value from middle of Analisys buff
            float maxDcAnt = pDlyCompVars->ampMaxGlob.getUnchecked(Ch); // get last peak value
            if (maxDc > maxDcAnt) { // if new peak is bigger than last peak
                pDlyCompVars->ampMaxGlob.set(Ch, maxDc); // add to array of peaks per channel
            }
            else if (maxDcAnt > pDlyCompVars->tresholdDetect) { //else if bigger than treshold
                pDlyCompVars->ampMaxGlob.set(Ch, maxDcAnt-0.0005f); // reduce value from peak
            }

            float promDc = BuffDelay.getProm(Ch); //get mean value from all Analisys buffer
            float promDcAnt = pDlyCompVars->ampProm.getUnchecked(Ch); // get last mean value
            if (promDcAnt != 0) { // if is not the first time
                pDlyCompVars->ampProm.set(Ch, (promDcAnt+promDc)/2); //set prom of two mean values
            }
            else pDlyCompVars->ampProm.set(Ch, promDc); // else set actual mean value

            // analyse dynamic to filter valid signals
            float tresholdInst = (pDlyCompVars->ampMaxGlob.getUnchecked(Ch)*0.5f)+ (pDlyCompVars->tresholdDetect*0.5f);

            if (maxDc  > tresholdInst) { // detectar pico señal // agragar max - prom > 50% max
                //insertarEnCuadroBidimensional(&pDlyCompVars->ampMax, Ch, 0, maxDc);
                pDlyCompVars->ampMaxInst.set(Ch, maxDc);
                //pistasPorAnalizar.set(Ch, true);
                /*float promMax = obtenerDeCuadroBidimensional(&pDlyCompVars->ampMax, Ch, 1);
                if (maxDc > promMax) {
                    insertarEnCuadroBidimensional(&pDlyCompVars->ampMax, Ch, 1, maxDc);
                }
                else insertarEnCuadroBidimensional(&pDlyCompVars->ampMax, Ch, 1, promMax - 0.0001f);*/ // individualizar umbral por pistas
            }
        }
    }

    float max = 0.0f;
    float Chann = 0;
    for (int Ch = 0; Ch < 2; Ch++) {
        bool analizar = pDlyCompVars->pistasActivasParaAnalisis.getUnchecked(Ch);
        //float MaxAct = obtenerDeCuadroBidimensional(&pDlyCompVars->ampMax, Ch, 0);
        float MaxAct = pDlyCompVars->ampMaxInst.getUnchecked(Ch);
        if (analizar && MaxAct > max) {
            max = MaxAct;
            Chann = Ch;
        }
    }
    if (max > 0.000f) {
        applyXcorr(Chann);
    }
}

void Xcorr::applyXcorr(int Ch) {
    //float maxDc = obtenerDeCuadroBidimensional(&pDlyCompVars->ampMax, Ch, 0);
    float maxDc = pDlyCompVars->ampMaxInst.getUnchecked(Ch);
    float promDc = pDlyCompVars->ampProm.getUnchecked(Ch);

    //insertarEnCuadroBidimensional(&ampPromB, Ch, <#int ciclo#>, <#float val#>)  // individualizar umbral por pistas
    //if (maxDc - promDc  > pDlyCompVars->tresholdDetect*0.8f) {
        float maxDcRef = BuffDelay.getMaxMiddle(pistaRef);

        float maxDcAntRef = pDlyCompVars->ampMaxGlob.getUnchecked(pistaRef);
        if (maxDcRef > maxDcAntRef) {
            pDlyCompVars->ampMaxGlob.set(pistaRef, maxDcRef);
        }
        else if (maxDcAntRef > pDlyCompVars->tresholdDetect) {
            pDlyCompVars->ampMaxGlob.set(pistaRef, maxDcAntRef-0.0005f);
        }
        //pDlyCompVars->ampMaxGlob.set(pistaRef, maxDcRef);
        float promDcRef = BuffDelay.getProm(pistaRef);
        pDlyCompVars->ampProm.set(pistaRef, promDcRef);
        float tresholdInst = (pDlyCompVars->ampMaxGlob.getUnchecked(pistaRef)*0.8f)+ (pDlyCompVars->tresholdDetect*0.2f);
    //float dsf = maxDcRef - promDcRef;
    //float sdf = maxDcRef/2;
        if (maxDcRef > pDlyCompVars->tresholdDetect*0.8f) { // agragar max - prom > 50% max
            libre = false;

            BuffersDeMuestra.copyFrom(0, 0, BuffDelay.getBufferCompletoPtr(pistaRef), BuffersDeMuestra.getNumSamples());
            BuffersDeMuestra.copyFrom(1, 0, BuffDelay.getBufferCompletoPtr(Ch), BuffersDeMuestra.getNumSamples());
            normalizar(&BuffersDeMuestra);    // Normalizar

            xcorrRMVect(&BuffersDeMuestra, maxDelayInSpl); // Aplicar xCorr

            std::vector<int> out;

            fPeaks.findPeaks(XCorrResVect, out, false);
            obtenerinfoPicos(XCorrResVect, out);
            if (XCorrResDeltaPicos > 7) {
                /*std::cout << Ch << ": ";
                std::cout << "pos: ";
                std::cout << XCorrResPosP1;
                std::cout << "  Deltapicos: ";
                std::cout << XCorrResDeltaPicos;
                std::cout << "  Deltapista: ";
                std::cout << maxDc-promDc;
                std::cout << "  DeltaRef: ";
                std::cout << maxDcRef-promDcRef;
                std::cout << "\n";*/
                insertarEnCuadroEstadistico(Ch, XCorrResDeltaPicos, 1.0f, XCorrResPosP1);
                /*BufferTemp.clear();
                 BufferTemp.setSize(1, XCorrRes.size());
                 for (int p = 0; p < XCorrRes.size(); p++) {
                 //std::cout << XCorrRes.getUnchecked(p) ;
                 //std::cout << "\n";
                 BufferTemp.setSample(0, p, XCorrRes.getUnchecked(p)/(max+0.1f));
                 }
                 visuGCC.pushBuffer(&BufferTemp);*/
            }
           startTimer(50);
        }

   // }
}

void Xcorr::normalizar (juce::AudioBuffer<float>* pBuffersDeMuestra) {
    for (int Ch = 0; Ch < pBuffersDeMuestra->getNumChannels(); Ch++)
    {
        float maxSample = 0;
        float minSample = 0;
        float pico = 0;

        for (int smpl = 0; smpl < pBuffersDeMuestra->getNumSamples(); smpl++)
        {
            if (pBuffersDeMuestra->getSample(Ch, smpl) > maxSample)
            {
                maxSample = pBuffersDeMuestra->getSample(Ch, smpl);
                if (Ch == 1) {
                    pico = smpl;
                }
            }
            else if (pBuffersDeMuestra->getSample(Ch, smpl) < minSample)
            {
                minSample = pBuffersDeMuestra->getSample(Ch, smpl);
                if (Ch == 1) {
                    pico = smpl;
                }
            }
        }
        if (maxSample > (minSample*-1)) {
            pBuffersDeMuestra->applyGain(Ch, 0, pBuffersDeMuestra->getNumSamples(), 1/maxSample);
        }
        else {
            pBuffersDeMuestra->applyGain(Ch, 0, pBuffersDeMuestra->getNumSamples(), 1/(minSample*-1));
        }
    }
}

void Xcorr::xcorrRM (juce::AudioBuffer<float>* pBuffersDeMuestra, int maxDelayInSpl) {
    bool normalizar = false;
    //int maxDelayInSpl = 800;

    // NORMALIZAR
    if(normalizar) {
        for (int Ch = 0; Ch < pBuffersDeMuestra->getNumChannels(); Ch++)
        {
            float maxSample = 0;
            float minSample = 0;
            float pico = 0;

            for (int smpl = 0; smpl < pBuffersDeMuestra->getNumSamples(); smpl++)
            {
                if (pBuffersDeMuestra->getSample(Ch, smpl) > maxSample)
                {
                    maxSample = pBuffersDeMuestra->getSample(Ch, smpl);
                    if (Ch == 1) {
                        pico = smpl;
                    }
                }
                else if (pBuffersDeMuestra->getSample(Ch, smpl) < minSample)
                {
                    minSample = pBuffersDeMuestra->getSample(Ch, smpl);
                    if (Ch == 1) {
                        pico = smpl;
                    }
                }
            }
            if (maxSample > (minSample*-1)) {
                pBuffersDeMuestra->applyGain(Ch, 0, pBuffersDeMuestra->getNumSamples(), 1/maxSample);
            }
            else {
                pBuffersDeMuestra->applyGain(Ch, 0, pBuffersDeMuestra->getNumSamples(), 1/(minSample*-1));
            }
        }
    }
    // normalizar


    // Xcorr

    const float* ptrA = pBuffersDeMuestra->getReadPointer (0);
    const float* ptrB = pBuffersDeMuestra->getReadPointer (1);

    int numSamples = pBuffersDeMuestra->getNumSamples();
    XCorrRes.clear();
    int xsdf  = 0;

    for (int posCalc = numSamples - maxDelayInSpl; posCalc < numSamples + maxDelayInSpl; posCalc++) {

        float sum = 0.0f;
        int numCalc = 0;

        if (posCalc <= numSamples) {
            numCalc = posCalc;
            for (int calc = 0; calc < numCalc; calc++) {
                sum += ptrA[calc]*ptrB[(numSamples-numCalc)+calc];
            }
        }
        else {
            numCalc = numSamples - (posCalc - numSamples);
            for (int calc = 0; calc < numCalc; calc++) {
                //int asd = (numSamples-numCalc)+calc;
                sum += ptrA[(numSamples-numCalc)+calc]*ptrB[calc];
                //std::cout << asd;
                //std::cout << "\n";
            }
        }
        XCorrRes.add(sum);
        xsdf++;
    }
}

void Xcorr::xcorrRMVect (juce::AudioBuffer<float>* pBuffersDeMuestra, int maxDelayInSpl) {
    bool normalizar = false;
    XCorrResVect.clear();

    const float* ptrA = pBuffersDeMuestra->getReadPointer (0);
    const float* ptrB = pBuffersDeMuestra->getReadPointer (1);

    int numSamples = pBuffersDeMuestra->getNumSamples();
    XCorrRes.clear();
    int xsdf  = 0;

    for (int posCalc = numSamples - maxDelayInSpl; posCalc < numSamples + maxDelayInSpl; posCalc++) {

        float sum = 0.0f;
        int numCalc = 0;

        if (posCalc <= numSamples) {
            numCalc = posCalc;
            for (int calc = 0; calc < numCalc; calc++) {
                sum += ptrA[calc]*ptrB[(numSamples-numCalc)+calc];
            }
        }
        else {
            numCalc = numSamples - (posCalc - numSamples);
            for (int calc = 0; calc < numCalc; calc++) {
                sum += ptrA[(numSamples-numCalc)+calc]*ptrB[calc];
            }
        }
        XCorrResVect.push_back(sum);
        xsdf++;
    }
}

float Xcorr::obtenerDeltaPicos (std::vector<float> inVect, std::vector<int> outVect) {

    float max1 = 0.0f;
    float max2 = 0.0f;

    for(int i=0; i<outVect.size(); ++i) {
        float actVal = inVect[outVect[i]];
        if (actVal > max1) {
            max2 = max1;
            max1 = actVal;
        }
        else if (actVal > max2) {
            max2 = actVal;
        }
    }
    float porc = ((max1 - max2)*100)/max1;
    return porc;
}

float Xcorr::obtenerMaxPico (std::vector<float> inVect, std::vector<int> outVect) {

    float max1 = 0.0f;
    for(int i=0; i<outVect.size(); ++i) {
        float actVal = inVect[outVect[i]];
        if (actVal > max1) {
            max1 = actVal;
        }
    }
    return max1;
}

void Xcorr::obtenerinfoPicos (std::vector<float> inVect, std::vector<int> outVect) {

    float max1 = 0.0f;
    float max2 = 0.0f;
    int pos1 = 0;
    int pos2 = 0;

    for(int i=0; i<outVect.size(); ++i) {
        float actVal = inVect[outVect[i]];
        if (actVal > max1) {
            max2 = max1;
            pos2 = pos1;
            max1 = actVal;
            pos1 = outVect[i];
        }
        else if (actVal > max2) {
            max2 = actVal;
            pos2 = outVect[i];
        }
    }
    XCorrResDeltaPicos = ((max1 - max2)*100)/max1;
    XCorrResPosP1 = pos1 - maxDelayInSpl;
    XCorrResPosP2 = pos2 - maxDelayInSpl;
}

void Xcorr::timerCallback() {
    libre = true;
    stopTimer();
}


void Xcorr::insertarEnCuadroEstadistico(int Ch, float deltaCorr, float fase, float Dly) {
    bool noHubo = true;

    for (int i = 0 ; i < RelRingBuff; i++) {

        float DlyAct = obtenerDeCuadroBidimensional(&pDlyCompVars->resultDly, Ch, i);
        float factDeltaPicoMax = 0.0f;

        float deltaPicoMaxAct = obtenerDeCuadroBidimensional(&pDlyCompVars->deltaPicoMax, Ch, i);
        if (deltaPicoMaxAct > 0) {
            factDeltaPicoMax = deltaCorr/deltaPicoMaxAct;
        }
        else factDeltaPicoMax = 1.0f;


        if (DlyAct-20 < Dly && DlyAct+20 > Dly) {

            //resultDly.set(i, (DlyAct+Dly)/2);
            insertarEnCuadroBidimensional(&pDlyCompVars->resultDly, Ch, i, (DlyAct+Dly)/2);
            //resultCorr.set(i, (resultCorr.getUnchecked(i)+Corr)/2);
            insertarEnCuadroBidimensional(&pDlyCompVars->resultCorr, Ch, i, (obtenerDeCuadroBidimensional(&pDlyCompVars->resultCorr, Ch, i)+deltaCorr)/2);



            if (deltaPicoMaxAct < deltaCorr) {
                insertarEnCuadroBidimensional(&pDlyCompVars->deltaPicoMax, Ch, i, deltaCorr);
            }
            else insertarEnCuadroBidimensional(&pDlyCompVars->deltaPicoMax, Ch, i, deltaPicoMaxAct-0.0001f);


            float resultSumAct = obtenerDeCuadroBidimensional(&pDlyCompVars->resultSum, Ch, i);

            if (resultSumAct < 10) {
                //resultSum.set(i, resultSum.getUnchecked(i)+1);
                insertarEnCuadroBidimensional(&pDlyCompVars->resultSum, Ch, i, resultSumAct+factDeltaPicoMax);
            }

            noHubo = false;
        }
        else {
            float resSumAct = obtenerDeCuadroBidimensional(&pDlyCompVars->resultSum, Ch, i);
            if (resSumAct > 0) {
                //resultSum.set(i, resultSum.getUnchecked(i)-0.5f );
                insertarEnCuadroBidimensional(&pDlyCompVars->resultSum, Ch, i, resSumAct-factDeltaPicoMax);
            }

        }
    }

    if (noHubo) {
        int sumTemp = 20;
        int pos = 0;
        for (int o = 0 + 1; o < RelRingBuff; o++) {
            float resSumAct = obtenerDeCuadroBidimensional(&pDlyCompVars->resultSum, Ch, o);
            if (sumTemp > resSumAct) {
                sumTemp = resSumAct;
                pos = o;
            }
        }

        insertarEnCuadroBidimensional(&pDlyCompVars->resultCorr, Ch, pos, deltaCorr);
        insertarEnCuadroBidimensional(&pDlyCompVars->resultFase, Ch, pos, fase);
        insertarEnCuadroBidimensional(&pDlyCompVars->resultSum, Ch, pos, 1.0f);
        insertarEnCuadroBidimensional(&pDlyCompVars->resultDly, Ch, pos, Dly);
    }

    float coutSum = 0.0f;
    float coutCorr = 0.0f;
    //float coutFase = 0.0f;
    float coutDly = 0.0f;

    for (int o = 0; o < RelRingBuff; o++) {
        if (obtenerDeCuadroBidimensional(&pDlyCompVars->resultSum, Ch, o) > coutSum) {
            coutSum = obtenerDeCuadroBidimensional(&pDlyCompVars->resultSum, Ch, o);
            coutCorr = obtenerDeCuadroBidimensional(&pDlyCompVars->resultCorr, Ch, o);
            //coutFase = resultFase.getUnchecked(o);
            coutDly = obtenerDeCuadroBidimensional(&pDlyCompVars->resultDly, Ch, o);
        }
    }
    float CorrSumIdxCh = pDlyCompVars->CorrSumIdx.getUnchecked(Ch);
    if (coutSum > CorrSumIdxCh) {
        pDlyCompVars->deltaSamples.set(Ch, coutDly);

        int max = 0;
        int min = 800;

        for (int i = 1; i < pDlyCompVars->deltaSamples.size(); i++) {
            int numAct = pDlyCompVars->deltaSamples.getUnchecked(i);
            if (numAct > max) {
                max = numAct;
            }
            else if (numAct < min) {
                min = numAct;
            }
        }

        if (pDlyCompVars->MinDlySplVal > min || pDlyCompVars->MinDlySplVal < min - 20) {
            pDlyCompVars->MinDlySplVal = min;
        }

        int dlyAct = 0;
        int dlyAnt = pDlyCompVars->DelaysArrayAct.getUnchecked(Ch);
        if (pDlyCompVars->MinDlySplVal < 0) {
            pDlyCompVars->DelaysArrayAct.set(0, std::abs(pDlyCompVars->MinDlySplVal));
            for (int i = 1; i < pDlyCompVars->deltaSamples.size(); i++) {
                dlyAct = std::abs(pDlyCompVars->deltaSamples.getUnchecked(i)-pDlyCompVars->MinDlySplVal);
                pDlyCompVars->DelaysArrayAct.set(i, dlyAct);
            }
        }
        else {
            pDlyCompVars->DelaysArrayAct.set(0, 0);
            for (int i = 1; i < pDlyCompVars->deltaSamples.size(); i++) {
                dlyAct = pDlyCompVars->deltaSamples.getUnchecked(i);
                pDlyCompVars->DelaysArrayAct.set(i, dlyAct);
            }
        }

        //if ((dlyAct > dlyAnt+10 && dlyAct < dlyAnt-10) || dlyAnt == 0.0f) {
        //pDlyCompVars->DelaysArrayAct.set(i, dlyAct);
        std::cout << Ch;
        std::cout << "    ";
        std::cout << coutDly;
        std::cout << "    countSum: ";
        std::cout << coutSum;
        std::cout << "    DlyRef: ";
        std::cout << pDlyCompVars->DelaysArrayAct.getUnchecked(0);
        std::cout << "    DlyCh: ";
        std::cout << pDlyCompVars->DelaysArrayAct.getUnchecked(Ch);
        std::cout << "\n";
        //}
        if (CorrSumIdxCh <= 3) {
            pDlyCompVars->CorrSumIdx.set(Ch, CorrSumIdxCh+0.5f);
        }
    }
}

juce::Array<bool>* Xcorr::ObtenerPistasActivasParaAnalisis() {
    return &pDlyCompVars->pistasActivasParaAnalisis;
}
