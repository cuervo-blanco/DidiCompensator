#pragma once

#include "RayRingBuffer.h"
#include "Settings.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_core/juce_core.h>
#include <juce_audio_devices/juce_audio_devices.h>

class InputLevelMeter  : public juce::Component
{
public:
    InputLevelMeter ();

    ~InputLevelMeter() override;

    void dibujar();
    void paint (juce::Graphics& g) override;
    void setLevel(float lev);
    
    
private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InputLevelMeter)
    float level {0};
    Settings* inputLevelMeterSettings; 
   
};

class ConfigResumen    : public juce::Component
{
public:
    ConfigResumen();
    ~ConfigResumen() override;
    void paint (juce::Graphics& g) override;
    void resized() override;
    void Inicializar (Settings* newSettings);
    void setCPUUsage (float usage);
    void setNivel (float newNivel);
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
    Settings* configSettings; 
    
    
};

class ConfFuentes    : public juce::Component
{
public:
    ConfFuentes();
    ~ConfFuentes() override;
    void paint (juce::Graphics& g) override;
    void resized() override;
    void Inicializar (Settings* newSettings);
    void enviarConfiguracion(juce::ComboBox* comp);
    void poblar ();
    void repoblar ();
    void actualizarSeleccion ();
    void flipBit (juce::BigInteger& chans, int index, int minNumber, int maxNumber);
    
private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ConfFuentes)
    
    juce::ComboBox NumFueVir, NumFueReaFront, NumFueReaLat, NumFueReaTras, DisEntreFueRea, DistAntenaFront, DistAntenasLat, DistAntenaTrasera;
    Settings* confFuentesSettings;
    
};

class ConfDSP    : public juce::Component
{
public:
    ConfDSP();
    ~ConfDSP() override;
    void paint (juce::Graphics& g) override;
    void resized() override;
    void Inicializar (Settings* newSettings);
    void enviarConfiguracion(juce::ComboBox* comp);
    void poblar ();
    void repoblar ();
    
private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ConfDSP)
    
    juce::ComboBox DispEntrada, DispSalida, FrecMuestreo, TamDeBuffer, NumEntradas, NumSalidas;
    Settings* dspSettings; 
    
    bool configurado {false};
};

class Visuals  : public juce::Component
{
public:
    Visuals();
    ~Visuals() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    
    void ConfigurarVisu(Settings* newSettings);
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
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Visuals)
    
    bool confInicial {false};
    Settings* visualSettings;
    
    juce::TabbedComponent TabComp;
    ConfigResumen configResumen;
    ConfFuentes confFuentes;
    ConfDSP confDSP;
    
};

