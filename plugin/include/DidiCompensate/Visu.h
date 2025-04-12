#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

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

    juce::Array<int> deltaSamples;
    int trackRef;
    int InterpNumSpls;

    juce::Array<bool> pistasActivasParaAnalisis;

    int MinDlySplVal;
};

class VisuWaveForm  : public juce::Component
{
public:
    VisuWaveForm();
    ~VisuWaveForm() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void pushArray(juce::Array<float>* arrayData);
    juce::Line<float> lineaFormaDeOnda (int numSample);

private:
JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VisuWaveForm)

    juce::Array<float> Data;

};

/*
*/
class Visu  : public juce::Component,
              public juce::Slider::Listener,
              public juce::Button::Listener,
              public juce::Timer
{
public:
    Visu(dlyCompVars* DlyCompVars);
    ~Visu() override;
    void init (dlyCompVars* DlyCompVars);
    void paint (juce::Graphics&) override;
    void resized() override;

    void timerCallback() override;

    void actDatosInit ();
    //void actDatosCanal(int Ch, float val);

    void sliderValueChanged(juce::Slider* slider) override {
        if(slider == &sliderTreshold) {
            pDlyCompVars->tresholdDetect = sliderTreshold.getValue();
        }
        else if (slider == &sliderNumSplInterpolation) {
            pDlyCompVars->InterpNumSpls = sliderNumSplInterpolation.getValue();
        }
    }
    void updateToggleState(juce::ToggleButton* Toggle) {
        if (Toggle == &ToggleCh1) {
            pDlyCompVars->pistasActivasParaAnalisis.set(0, ToggleCh1.getToggleState());
        }
        else if (Toggle == &ToggleCh2) {
            pDlyCompVars->pistasActivasParaAnalisis.set(1, ToggleCh2.getToggleState());
        }
        /*else if (Toggle == &ToggleCh3) {
            pDlyCompVars->pistasActivasParaAnalisis.set(2, ToggleCh3.getToggleState());
        }
        else if (Toggle == &ToggleCh4) {
            pDlyCompVars->pistasActivasParaAnalisis.set(3, ToggleCh4.getToggleState());
        }
        else if (Toggle == &ToggleCh5) {
            pDlyCompVars->pistasActivasParaAnalisis.set(4, ToggleCh5.getToggleState());
        }
        else if (Toggle == &ToggleCh6) {
            pDlyCompVars->pistasActivasParaAnalisis.set(5, ToggleCh6.getToggleState());
        }
        else if (Toggle == &ToggleCh7) {
            pDlyCompVars->pistasActivasParaAnalisis.set(6, ToggleCh7.getToggleState());
        }
        else if (Toggle == &ToggleCh8) {
            pDlyCompVars->pistasActivasParaAnalisis.set(7, ToggleCh8.getToggleState());
        }
        else if (Toggle == &ToggleCh9) {
            pDlyCompVars->pistasActivasParaAnalisis.set(8, ToggleCh8.getToggleState());
        }
        else if (Toggle == &ToggleCh10) {
            pDlyCompVars->pistasActivasParaAnalisis.set(9, ToggleCh8.getToggleState());
        }*/
    }

    void buttonClicked(juce::Button* button) override;
    void changeGuideTrack();
    void pushArray(juce::Array<float>* arrayData);
    /*void insertarEnCuadroBidimensional (juce::Array<float>* cuadro, int  canal, int ciclo, float val) {

        cuadro->set((canal*RelRingBuff) + ciclo, val);
    }

    float obtenerDeCuadroBidimensional (juce::Array<float>* cuadro, int  canal, int ciclo) {

        return cuadro->getUnchecked((canal*RelRingBuff) + ciclo);

    }*/

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Visu)
    juce::Slider sliderTreshold;
    juce::Slider sliderNumSplInterpolation;
    juce::Array<float>* treshold;
    juce::Array<bool>* pistasActivas;
    dlyCompVars* pDlyCompVars;
    juce::TextButton ActivateButton;
    juce::TextButton ResetButton;

    juce::ComboBox GuideTrack;
    juce::ToggleButton ToggleCh1, ToggleCh2, ToggleCh3, ToggleCh4, ToggleCh5, ToggleCh6, ToggleCh7, ToggleCh8, ToggleCh9, ToggleCh10;

    juce::Label labelTreshold, labelNumSplsInterp, labelGuideTrack, labelActivateCh, labelDlySpl, labelDlymSec, labelMaxAmp, labelPromAmp, labelDeltapicos;

    std::array<juce::ToggleButton, 16> ToggleActCh;
    std::array<juce::Label, 16> LabelDly;
    std::array<juce::Label, 16> LabelDlymSec;
    std::array<juce::Label, 16> LabelMaxLvl;
    std::array<juce::Label, 16> LabelPromLvl;
    std::array<juce::Label, 16> LabelDeltaPicos;

    int numTracks;
    VisuWaveForm visuWaveForm;
};


