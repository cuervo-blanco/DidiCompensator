#pragma once

#include "PeakFinder.h"
#include "BufferDelay.h"
#include "DelayState.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <juce_gui_basics/juce_gui_basics.h>

class Xcorr : public juce::Component, public juce::Timer {
public:
    Xcorr();
    ~Xcorr() override;
    void timerCallback() override;

    void initialize(int inCh, int pistRef, int XcorrWndw, int maxDlyInSpl, int BuffSize, DelayState* delaySetup);

    void activarPistaParaAnalisis(int Ch);
    void desactivarPistaParaAnalisis(int Ch);
    void pushBuffer(juce::AudioBuffer<float>* inData);
    void analyzeChannels();
    void applyXcorr(int Ch);
    void normalizar(juce::AudioBuffer<float>* pBuffersDeMuestra);
    void xcorrRM(juce::AudioBuffer<float>* pBuffersDeMuestra, int maxDelayInSpl);
    void xcorrRMVect(juce::AudioBuffer<float>* pBuffersDeMuestra, int maxDelayInSpl);
    float obtenerDeltaPicos(std::vector<float> inVect, std::vector<int> outVect);
    float obtenerMaxPico(std::vector<float> inVect, std::vector<int> outVect);
    void obtenerinfoPicos(std::vector<float> inVect, std::vector<int> outVect);
    void insertarEnCuadroEstadistico(int Ch, float Corr, float fase, float Dly);
    juce::Array<bool>* ObtenerPistasActivasParaAnalisis();
    void insertarEnCuadroBidimensional(juce::Array<float>* cuadro, int canal, int ciclo, float val) const {
        cuadro->set((canal * RelRingBuff) + ciclo, val);
    }

    float obtenerDeCuadroBidimensional(juce::Array<float>* cuadro, int canal, int ciclo) const {
        return cuadro->getUnchecked((canal * RelRingBuff) + ciclo);
    }

#ifdef UNIT_TESTING
public:
#else
private:
#endif

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Xcorr)

    BufferDelay BuffDelay;
    juce::AudioBuffer<float> BuffersDeMuestra;

    juce::Array<float> XCorrRes;
    std::vector<float> XCorrResVect;
    int dly, max1, max2, deltaMax;
    PeakFinder fPeaks;
    int BufferSize;
    int RelRingBuff;
    int inChannels;
    int pistaRef;
    int XcorrWindow;

    float XCorrResDeltaPicos;
    int XCorrResPosP1;
    int XCorrResPosP2;
    int maxDelayInSpl;

    bool libre {true};

    DelayState* delayState;
};
