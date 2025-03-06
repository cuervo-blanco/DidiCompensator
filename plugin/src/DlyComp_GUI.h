/*
  ==============================================================================

    DlyComp_GUI.h
    Created: 2 Aug 2021 10:35:57am
    Author:  Raymi Morales

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "RMRingBuffer.h"

//==============================================================================
struct dlyCompVars {
    float tresholdDetect;
    bool activateCompensation{true};
    juce::Array<float> ampMaxInst;
    juce::Array<float> ampMaxGlob;
    juce::Array<float> ampProm;
    juce::Array<int> DelaysArrayAct;
    juce::Array<int> DelaysArrayAnt;
    juce::Array<float> CorrSumIdx;
    
    juce::Array<float> resultCorr;
    juce::Array<float> resultFase;
    juce::Array<float> resultSum;
    juce::Array<float> resultDly;
    juce::Array<float> deltaPicoMax;
    
    int inChannels;
    int OutChannels;
    
    juce::Array<int> deltaSamples;
    int trackRef;
    int InterpNumSpls;
    
    juce::Array<bool> pistasActivasParaAnalisis;
    
    int MinDlySplVal;
    int MinimumDelaySPLValue;
    
    int XcorrWindowSize;
    int maxDelayInSpl;
    int bufferSize;
    int FrecMuestreo;
    
    RMRingBuffer* ringBuffer;
    
    juce::AudioDeviceManager* DeviceManager;
    juce::Array<int> FrecsMuestreoDisponibles;
    juce::StringArray FrecsMuestreoDisponiblesStr;
    juce::Array<int> TamsDeBufferDisponibles;
    juce::StringArray TamsDeBufferDisponiblesStr;
    juce::StringArray DisposivosDeAudioDisponibles;
    int IdxDispEntrada {0};
    int IdxDispSalida {0};
    
};

class InputLevelMeter  : public juce::Component
{
public:
    InputLevelMeter ();

    ~InputLevelMeter();

    void dibujar();

    void paint (juce::Graphics& g) override;

    void setLevel(float lev);
    
    
private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InputLevelMeter)
    float level {0};
    dlyCompVars* pDlyCompVars; 
   
};

class ConfigResumen    : public juce::Component
{
public:
    ConfigResumen();
    ~ConfigResumen();
    void paint (juce::Graphics& g) override;
    void resized() override;
    void Inicializar (dlyCompVars* mDlyCompVars);
    void setCPUUsage (float usage);
    void setNivel (float nivel);
    void GenerarResumen();
    
private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ConfigResumen)
    InputLevelMeter medDeNivel;
    juce::Label cpuUsageText;
    juce::Label DispEntradaLabel;
    juce::Label DispSalidaLabel;
    juce::Label FrecMuestreoLabel;
    juce::Label TamBufferLabel;
    float nivel;
    dlyCompVars* pDlyCompVars; 
    
    
};

//==============================================================================


class ConfFuentes    : public juce::Component
{
public:
    ConfFuentes();
    ~ConfFuentes();
    void paint (juce::Graphics& g) override;
    void resized() override;
    void Inicializar (dlyCompVars* mDlyCompVars);
    void enviarConfiguracion(juce::ComboBox* comp);
    void poblar ();
    void repoblar ();
    void actualizarSeleccion ();
    void flipBit (juce::BigInteger& chans, int index, int minNumber, int maxNumber);
    
private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ConfFuentes)
    
    juce::ComboBox NumFueVir, NumFueReaFront, NumFueReaLat, NumFueReaTras, DisEntreFueRea, DistAntenaFront, DistAntenasLat, DistAntenaTrasera;
    dlyCompVars* pDlyCompVars;
    
};

//==============================================================================

class ConfDSP    : public juce::Component
{
public:
    ConfDSP();
    ~ConfDSP();
    void paint (juce::Graphics& g) override;
    void resized() override;
    void Inicializar (dlyCompVars* mDlyCompVars);
    void enviarConfiguracion(juce::ComboBox* comp);
    void poblar ();
    void repoblar ();
    
private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ConfDSP)
    
    juce::ComboBox DispEntrada, DispSalida, FrecMuestreo, TamDeBuffer, NumEntradas, NumSalidas;
    dlyCompVars* pDlyCompVars; 
    
    bool configurado {false};
};

/*
*/
class DlyComp_GUI  : public juce::Component
{
public:
    DlyComp_GUI();
    ~DlyComp_GUI() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    
    void ConfigurarVisu(dlyCompVars* mDlyCompVars);
    void LogCuadrodeCuadro(juce::Array<juce::Array<float>>* array, juce::String Nombre);
    void LogCuadro(juce::Array<float>* array, juce::String Nombre);
    void ActualizarVisuFuentesVirtuales();
    void activarBotones();
    void desactivarBotones();
    void moverFuenteVirtual(int idxFuente, float PosXenM, float PosYenM);
    void confDSPRepoblar();
    void confFueRepoblar();
    void setCPUUsageAndLevel(float cpu, float level);
    void generarResumen();
    void ObtenerRelPxM();
    void ActualizarPosFuenteVirtual(int IdxFuente);
    void inicializarFuentesVirtuales();
    void ConfFuentesActualizarSeleccion();

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DlyComp_GUI)
    
    bool confInicial {false};
    dlyCompVars* pDlyCompVars;
    
    
    
    juce::TabbedComponent TabComp;
    ConfigResumen configResumen;
    ConfFuentes confFuentes;
    ConfDSP confDSP;
    
};

