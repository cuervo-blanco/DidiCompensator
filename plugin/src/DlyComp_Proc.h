/*
  ==============================================================================

    DlyComp_Proc.h
    Created: 2 Aug 2021 11:13:29am
    Author:  Raymi Morales

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "DlyComp_GUI.h"
//==============================================================================
/*
*/
class PeakFinder  : public juce::Component
{
    const float EPS = 2.2204e-16f;
public:
    PeakFinder();
    ~PeakFinder() override;

    void findPeaks(std::vector<float> x0, std::vector<int>& peakInds, bool includeEndpoints=true, float extrema=1);
    /*
        Inputs
        x0: input signal
        extrema: 1 if maxima are desired, -1 if minima are desired
        includeEndpoints - If true the endpoints will be included as possible extrema otherwise they will not be included
        Output
        peakInds: Indices of peaks in x0
    */
private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PeakFinder)
    //const float EPS {2.2204e-16f};
};

//==============================================================================
/*
*/
class DlyComp_Proc  : public juce::Component,
                      public juce::Timer
{
public:
    DlyComp_Proc();
    ~DlyComp_Proc() override;
    void timerCallback() override;
    
    void inicializar (dlyCompVars* DlyCompVars);
    
    void activarPistaParaAnalisis(int Ch);
    void desactivarPistaParaAnalisis(int Ch);
    void pushBuffer (juce::AudioBuffer<float>* inData);
    void AnalizarCanales();
    void applyXcorr(int Ch);
    void normalizar (juce::AudioBuffer<float>* pBuffersDeMuestra);
    void xcorrRM (juce::AudioBuffer<float>* pBuffersDeMuestra, int maxDelayInSpl);
    void xcorrRMVect (juce::AudioBuffer<float>* pBuffersDeMuestra, int maxDelayInSpl);
    float obtenerDeltaPicos (std::vector<float> inVect, std::vector<int> outVect);
    float obtenerMaxPico (std::vector<float> inVect, std::vector<int> outVect);
    void obtenerinfoPicos (std::vector<float> inVect, std::vector<int> outVect);
    void insertarEnCuadroEstadistico(int Ch, float Corr, float fase, float Dly);
    juce::Array<bool>* ObtenerPistasActivasParaAnalisis();
    // Herramientas
    void insertarEnCuadroBidimensional (juce::Array<float>* cuadro, int  canal, int ciclo, float val) {
            
        cuadro->set((canal*RelRingBuff) + ciclo, val);
    }

    float obtenerDeCuadroBidimensional (juce::Array<float>* cuadro, int  canal, int ciclo) {
        
        return cuadro->getUnchecked((canal*RelRingBuff) + ciclo);
        
    }

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DlyComp_Proc)
    //BufferDelay BuffDelay;
     juce::AudioBuffer<float> BuffersDeMuestra;
    
     juce::Array<float> XCorrRes;
     std::vector<float> XCorrResVect;
     int dly,max1, max2, deltaMax;
     PeakFinder fPeaks;
     
     int RelRingBuff;
     
     float XCorrResDeltaPicos;
     int XCorrResPosP1;
     int XCorrResPosP2;
     //int maxDelayInSpl;
     
     bool libre{true};

     dlyCompVars* pDlyCompVars;
};
