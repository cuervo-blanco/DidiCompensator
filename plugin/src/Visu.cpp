#include "DidiCompensate/Visu.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

//==============================================================================
Visu::Visu(dlyCompVars* DlyCompVars) {
    pDlyCompVars = DlyCompVars;
    numTracks = 10;
    // In your constructor, you should add any child components, and
    // initialise any special settings that your component needs.
    sliderTreshold.setSliderStyle(juce::Slider::SliderStyle::LinearHorizontal);
    sliderTreshold.setTextBoxStyle(juce::Slider::TextBoxRight, false, 100, 25);
    sliderTreshold.setRange(0.0005f, 0.3f);
    sliderTreshold.setValue(0.06f);
    sliderTreshold.addListener(this);
    addAndMakeVisible(sliderTreshold);

    sliderNumSplInterpolation.setSliderStyle(juce::Slider::SliderStyle::LinearHorizontal);
    sliderNumSplInterpolation.setTextBoxStyle(juce::Slider::TextBoxRight, false, 100, 25);
    sliderNumSplInterpolation.setRange(5, 500);
    sliderNumSplInterpolation.setValue(20);
    sliderNumSplInterpolation.addListener(this);
    addAndMakeVisible(sliderNumSplInterpolation);

    ActivateButton.setToggleState(true, juce::NotificationType::dontSendNotification);
    //ActivateButton.onClick = [this] {changeActivateState();};
    ActivateButton.addListener(this);
    ActivateButton.setButtonText("Desactivar");
    addAndMakeVisible(ActivateButton);

    ResetButton.addListener(this);
    ResetButton.setButtonText("Reset");
    addAndMakeVisible(ResetButton);

    addAndMakeVisible(GuideTrack);
    GuideTrack.addItem("1", 1);
    GuideTrack.addItem("2", 2);
    /*GuideTrack.addItem("3", 3);
    GuideTrack.addItem("4", 4);
    GuideTrack.addItem("5", 5);
    GuideTrack.addItem("6", 6);
    GuideTrack.addItem("7", 7);
    GuideTrack.addItem("8", 8);
    GuideTrack.addItem("9", 9);
    GuideTrack.addItem("10", 10);*/
    GuideTrack.setSelectedId(1);
    GuideTrack.onChange = [this] { changeGuideTrack(); };

    addAndMakeVisible(ToggleCh1);
    addAndMakeVisible(ToggleCh2);
    /*addAndMakeVisible(ToggleCh3);
    addAndMakeVisible(ToggleCh4);
    addAndMakeVisible(ToggleCh5);
    addAndMakeVisible(ToggleCh6);
    addAndMakeVisible(ToggleCh7);
    addAndMakeVisible(ToggleCh8);
    addAndMakeVisible(ToggleCh9);
    addAndMakeVisible(ToggleCh10);*/

    ToggleCh1.onClick = [this] { updateToggleState(&ToggleCh1); };
    ToggleCh2.onClick = [this] { updateToggleState(&ToggleCh2); };
    /*ToggleCh3.onClick = [this] {updateToggleState(&ToggleCh3);};
    ToggleCh4.onClick = [this] {updateToggleState(&ToggleCh4);};
    ToggleCh5.onClick = [this] {updateToggleState(&ToggleCh5);};
    ToggleCh6.onClick = [this] {updateToggleState(&ToggleCh6);};
    ToggleCh7.onClick = [this] {updateToggleState(&ToggleCh7);};
    ToggleCh8.onClick = [this] {updateToggleState(&ToggleCh8);};
    ToggleCh9.onClick = [this] {updateToggleState(&ToggleCh9);};
    ToggleCh10.onClick = [this] {updateToggleState(&ToggleCh10);};*/

    addAndMakeVisible(labelTreshold);
    addAndMakeVisible(labelNumSplsInterp);
    addAndMakeVisible(labelGuideTrack);
    addAndMakeVisible(labelActivateCh);
    addAndMakeVisible(labelDlySpl);
    addAndMakeVisible(labelDlymSec);
    addAndMakeVisible(labelMaxAmp);
    addAndMakeVisible(labelPromAmp);
    addAndMakeVisible(labelDeltapicos);

    labelTreshold.setText("Treshold", juce::NotificationType::dontSendNotification);
    labelNumSplsInterp.setText("Num Spl Interpolation", juce::NotificationType::dontSendNotification);
    labelGuideTrack.setText("Guide Track", juce::NotificationType::dontSendNotification);
    labelActivateCh.setText("Act Ch", juce::NotificationType::dontSendNotification);
    labelDlySpl.setText("Dly(Smpl)", juce::NotificationType::dontSendNotification);
    labelDlymSec.setText("Dly(mSec)", juce::NotificationType::dontSendNotification);
    labelMaxAmp.setText("Max Amp", juce::NotificationType::dontSendNotification);
    labelPromAmp.setText("Prom Amp", juce::NotificationType::dontSendNotification);
    //labelDeltapicos.setText("Delta Picos", juce::NotificationType::dontSendNotification);

    for(int Ch = 0; Ch < numTracks; Ch++) {
        auto& labelDlyCh = LabelDly[Ch];
        addAndMakeVisible(labelDlyCh);
        labelDlyCh.setText(juce::String(Ch), juce::NotificationType::dontSendNotification);

        auto& labelDlyChmSec = LabelDlymSec[Ch];
        addAndMakeVisible(labelDlyChmSec);
        labelDlyChmSec.setText(juce::String(Ch), juce::NotificationType::dontSendNotification);

        auto& labelMaxLvlCh = LabelMaxLvl[Ch];
        addAndMakeVisible(labelMaxLvlCh);
        labelMaxLvlCh.setText(juce::String(Ch), juce::NotificationType::dontSendNotification);

        auto& labelPromLvlCh = LabelPromLvl[Ch];
        addAndMakeVisible(labelPromLvlCh);
        labelPromLvlCh.setText(juce::String(Ch), juce::NotificationType::dontSendNotification);

        /*auto& labelDeltaPicosCh = LabelDeltaPicos[Ch];
        addAndMakeVisible(labelDeltaPicosCh);
        labelDeltaPicosCh.setText(juce::String(Ch), juce::NotificationType::dontSendNotification);*/
    }

    addAndMakeVisible(visuWaveForm);
}

void Visu::changeGuideTrack() {
    pDlyCompVars->trackRef = GuideTrack.getSelectedId() - 1;
    pDlyCompVars->pistasActivasParaAnalisis.set(GuideTrack.getSelectedId() - 1, false);
    actDatosInit();
}

void Visu::buttonClicked(juce::Button* button) {
    if(button == &ActivateButton) {
        if(pDlyCompVars->activateCompensation) {
            pDlyCompVars->activateCompensation = false;
            ActivateButton.setButtonText("Activar");
        } else {
            pDlyCompVars->activateCompensation = true;
            ActivateButton.setButtonText("Desactivar");
        }
    } else if(button == &ResetButton) {
        for(int i = 0; i < pDlyCompVars->DelaysArrayAct.size(); i++) {
            pDlyCompVars->DelaysArrayAct.set(i, 0.0f);
            pDlyCompVars->DelaysArrayAnt.set(i, 0.0f);
        }
        //for (int i = 0; i < pDlyCompVars->deltaPicoMax.size(); i++)
        //{ pDlyCompVars->deltaPicoMax.set(i, 0.0f);}
        for(int i = 0; i < pDlyCompVars->resultDly.size(); i++) {
            pDlyCompVars->resultDly.set(i, 0.0f);
            pDlyCompVars->resultSum.set(i, 0.0f);
            pDlyCompVars->resultCorr.set(i, 0.0f);
            pDlyCompVars->resultFase.set(i, 0.0f);
        }

        for(int i = 0; i < pDlyCompVars->ampMaxGlob.size(); i++) {
            pDlyCompVars->ampMaxGlob.set(i, pDlyCompVars->tresholdDetect);
            pDlyCompVars->ampProm.set(i, 0.0f);
        }

        pDlyCompVars->MinDlySplVal = 0;

        for(int i = 0; i < pDlyCompVars->deltaSamples.size(); i++) {
            pDlyCompVars->deltaSamples.set(i, 0);
        }

        for(int i = 0; i < pDlyCompVars->CorrSumIdx.size(); i++) {
            pDlyCompVars->CorrSumIdx.set(i, 0.0f);
        }
    }
}

Visu::~Visu() {
    stopTimer();
}

void Visu::init(dlyCompVars* DlyCompVars) {
    pDlyCompVars = DlyCompVars;
}

void Visu::paint(juce::Graphics& g) {}

void Visu::resized() {
    /*
    labelDlySpl.setText("Dly in Samples", juce::NotificationType::dontSendNotification);
    labelDlymSec.setText("Dly in mSec", juce::NotificationType::dontSendNotification);
    labelMaxAmp.setText("Max Amp", juce::NotificationType::dontSendNotification);
    labelPromAmp.setText("Prom Amp", juce::NotificationType::dontSendNotification);
    labelDeltapicos.setText("Delta Picos", juce::NotificationType::dontSendNotification);*/
    // This method is where you should set the bounds of any child
    // components that your component contains..
    labelTreshold.setBounds(50, 5, 100, 25);
    sliderTreshold.setBounds(50, 25, getWidth() - 250, 25);

    labelNumSplsInterp.setBounds(50, 55, 200, 25);
    sliderNumSplInterpolation.setBounds(50, 75, getWidth() - 250, 25);

    labelGuideTrack.setBounds(50, 100, 100, 25);
    GuideTrack.setBounds(50, 125, 100, 25);

    ActivateButton.setBounds(getWidth() - 150, 25, 100, 25);
    ResetButton.setBounds(getWidth() - 150, 75, 100, 25);

    labelActivateCh.setBounds(5, 200, 50, 20);

    int widthCh = (getWidth() - 100) / 10;

    ToggleCh1.setBounds((widthCh * 1) + 20, 200, 20, 20);
    ToggleCh2.setBounds((widthCh * 2) + 20, 200, 20, 20);
    /*ToggleCh3.setBounds((widthCh*3)+20, 200, 20, 20);
    ToggleCh4.setBounds((widthCh*4)+20, 200, 20, 20);
    ToggleCh5.setBounds((widthCh*5)+20, 200, 20, 20);
    ToggleCh6.setBounds((widthCh*6)+20, 200, 20, 20);
    ToggleCh7.setBounds((widthCh*7)+20, 200, 20, 20);
    ToggleCh8.setBounds((widthCh*8)+20, 200, 20, 20);
    ToggleCh9.setBounds((widthCh*9)+20, 200, 20, 20);
    ToggleCh10.setBounds((widthCh*10)+20, 200, 20, 20);*/

    labelDlySpl.setBounds(5, 250, 75, 25);
    labelDlymSec.setBounds(5, 300, 75, 25);
    labelMaxAmp.setBounds(5, 350, 75, 25);
    labelPromAmp.setBounds(5, 400, 75, 25);
    //labelDeltapicos.setBounds(5, 450, 75, 25);

    for(int Ch = 0; Ch < 2; Ch++) {
        auto& labelDlyCh = LabelDly[Ch];
        labelDlyCh.setBounds((widthCh * (Ch + 1)) + 20, 250, 50, 25);

        auto& labelDlyChmSec = LabelDlymSec[Ch];
        labelDlyChmSec.setBounds((widthCh * (Ch + 1)) + 20, 300, 50, 25);

        auto& labelMaxLvlCh = LabelMaxLvl[Ch];
        labelMaxLvlCh.setBounds((widthCh * (Ch + 1)) + 20, 350, 50, 25);

        auto& labelPromLvlCh = LabelPromLvl[Ch];
        labelPromLvlCh.setBounds((widthCh * (Ch + 1)) + 20, 400, 50, 25);

        /* auto& labelDeltaPicosCh = LabelDeltaPicos[Ch];
        labelDeltaPicosCh.setBounds((widthCh*(Ch+1))+20, 450, 50, 25);*/
    }

    visuWaveForm.setBounds(10, 450, getWidth() - 20, getHeight() - 460);
}

void Visu::actDatosInit() {
    sliderTreshold.setValue(pDlyCompVars->tresholdDetect);
    sliderNumSplInterpolation.setValue(pDlyCompVars->InterpNumSpls);

    ToggleCh1.setToggleState(pDlyCompVars->pistasActivasParaAnalisis.getUnchecked(0),
                             juce::NotificationType::dontSendNotification);
    ToggleCh2.setToggleState(pDlyCompVars->pistasActivasParaAnalisis.getUnchecked(1),
                             juce::NotificationType::dontSendNotification);
    /*ToggleCh3.setToggleState(pDlyCompVars->pistasActivasParaAnalisis.getUnchecked(2), juce::NotificationType::dontSendNotification);
    ToggleCh4.setToggleState(pDlyCompVars->pistasActivasParaAnalisis.getUnchecked(3), juce::NotificationType::dontSendNotification);
    ToggleCh5.setToggleState(pDlyCompVars->pistasActivasParaAnalisis.getUnchecked(4), juce::NotificationType::dontSendNotification);
    ToggleCh6.setToggleState(pDlyCompVars->pistasActivasParaAnalisis.getUnchecked(5), juce::NotificationType::dontSendNotification);
    ToggleCh7.setToggleState(pDlyCompVars->pistasActivasParaAnalisis.getUnchecked(6), juce::NotificationType::dontSendNotification);
    ToggleCh8.setToggleState(pDlyCompVars->pistasActivasParaAnalisis.getUnchecked(7), juce::NotificationType::dontSendNotification);
    ToggleCh9.setToggleState(pDlyCompVars->pistasActivasParaAnalisis.getUnchecked(8), juce::NotificationType::dontSendNotification);
    ToggleCh10.setToggleState(pDlyCompVars->pistasActivasParaAnalisis.getUnchecked(9), juce::NotificationType::dontSendNotification);*/

    startTimer(50);
}

void Visu::timerCallback() {
    for(int Ch = 0; Ch < 2; Ch++) {
        bool Activa = pDlyCompVars->pistasActivasParaAnalisis.getUnchecked(Ch);
        if(Activa || Ch == pDlyCompVars->trackRef) {
            auto& labelDlyCh = LabelDly[Ch];
            labelDlyCh.setText(juce::String(pDlyCompVars->DelaysArrayAct.getUnchecked(Ch)),
                               juce::NotificationType::dontSendNotification);

            auto& labelDlyChmSec = LabelDlymSec[Ch];
            float DlyInmSec = float(pDlyCompVars->DelaysArrayAct.getUnchecked(Ch)) / 48;
            labelDlyChmSec.setText(juce::String(DlyInmSec, 2), juce::NotificationType::dontSendNotification);
            //labelDlyChmSec.setText(juce::str, <#NotificationType notification#>)

            auto& labelMaxLvlCh = LabelMaxLvl[Ch];
            labelMaxLvlCh.setText(juce::String(pDlyCompVars->ampMaxGlob.getUnchecked(Ch), 2),
                                  juce::NotificationType::dontSendNotification);

            auto& labelPromLvlCh = LabelPromLvl[Ch];
            labelPromLvlCh.setText(juce::String(pDlyCompVars->ampProm.getUnchecked(Ch), 2),
                                   juce::NotificationType::dontSendNotification);

            //auto& labelDeltaPicosCh = LabelDeltaPicos[Ch];
            //labelDeltaPicosCh.setText(<#const String &newText#>, <#NotificationType notification#>)
        }
    }
    repaint();
}

void Visu::pushArray(juce::Array<float>* arrayData) {
    visuWaveForm.pushArray(arrayData);
    //
}

//    ***********

VisuWaveForm::VisuWaveForm() {
    Data.resize(24);
    for(int i = 0; i < Data.size(); i++) {
        Data.set(i, 0.0f);
    }
}

VisuWaveForm::~VisuWaveForm() {}

void VisuWaveForm::paint(juce::Graphics& g) {
    g.fillAll(juce::Colour::fromRGB(77, 77, 77)); // clear the background

    g.setColour(juce::Colours::grey);
    g.drawRect(getLocalBounds(), 1); // draw an outline around the component

    g.setColour(juce::Colours::white);

    /*for (int smpl = 0; smpl < Data.size()-1; smpl++)
    {
        //Line<float> hola = lineaFormaDeOnda(Ch, smpl);
        juce::Line<float> line = lineaFormaDeOnda(smpl);
        g.drawLine(line);
        //g.drawl
    }*/
}

void VisuWaveForm::resized() {}
void VisuWaveForm::pushArray(juce::Array<float>* arrayData) {
    Data.resize(arrayData->size());
    /* float max = 0.0f;
    for (int i = 0 ; i < arrayData->size(); i++) {
        if (arrayData->getUnchecked(i) > max) {
            max = arrayData->getUnchecked(i);
        }
    }*/

    float mult = 1; //max;

    for(int i = 0; i < arrayData->size(); i++) {
        Data.set(i, arrayData->getUnchecked(i) * mult);
    }

    for(int smpl = 0; smpl < Data.size() - 1; smpl++) {
        if(Data.getUnchecked(smpl) != 0) {
            std::cout << Data.getUnchecked(smpl) << "\n";
        }
    }
    std::cout << "\n";
    std::cout << "\n";
}

juce::Line<float> VisuWaveForm::lineaFormaDeOnda(int numSample) {
    juce::Line<float> line;

    int alturaDePista = getBounds().getHeight();
    int largoDePista = getBounds().getWidth();
    float relSmplPx = (float) largoDePista / (Data.size() - 1);

    int CeroY = 0.5f * alturaDePista;
    float x1 = numSample * relSmplPx;
    float y2 = CeroY + (Data.getUnchecked(numSample));
    float x2 = (numSample + 1) * relSmplPx;
    float y1 = CeroY + (Data.getUnchecked(numSample + 1));

    line.setStart(x2, y1);
    line.setEnd(x1, y2);
    return line;
}
