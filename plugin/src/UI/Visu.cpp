#include "DidiCompensate/ui/Visu.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

namespace audio_plugin::ui {
Visu::Visu(core::DelayState* delaySetup, juce::AudioProcessorValueTreeState& apvtsRef)
    : delayState(delaySetup), apvts(apvtsRef), numTracks {10} {
    sliderThreshold.setSliderStyle(juce::Slider::SliderStyle::LinearHorizontal);
    sliderThreshold.setTextBoxStyle(juce::Slider::TextBoxRight, false, 100, 25);
    sliderThreshold.setRange(0.0005f, 0.3f);
    sliderThreshold.setValue(0.06f);
    sliderThreshold.addListener(this);
    addAndMakeVisible(sliderThreshold);

    sliderNumSplInterpolation.setSliderStyle(juce::Slider::SliderStyle::LinearHorizontal);
    sliderNumSplInterpolation.setTextBoxStyle(juce::Slider::TextBoxRight, false, 100, 25);
    sliderNumSplInterpolation.setRange(5, 500);
    sliderNumSplInterpolation.setValue(20);
    sliderNumSplInterpolation.addListener(this);
    addAndMakeVisible(sliderNumSplInterpolation);

    //ActivateButton.setToggleState(true, juce::NotificationType::dontSendNotification);
    //ActivateButton.addListener(this);
    ActivateButton.setButtonText("Compensation");
    addAndMakeVisible(ActivateButton);
    activateButtonAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        apvts, "compensationEnabled", ActivateButton);

    ResetButton.addListener(this);
    ResetButton.setButtonText("Reset");
    addAndMakeVisible(ResetButton);

    addAndMakeVisible(GuideTrack);
    GuideTrack.addItem("1", 1);
    GuideTrack.addItem("2", 2);
    GuideTrack.setSelectedId(1);
    GuideTrack.onChange = [this] { changeGuideTrack(); };

    addAndMakeVisible(ToggleCh1);
    addAndMakeVisible(ToggleCh2);

    ToggleCh1.onClick = [this] { updateToggleState(&ToggleCh1); };
    ToggleCh2.onClick = [this] { updateToggleState(&ToggleCh2); };

    addAndMakeVisible(labelThreshold);
    addAndMakeVisible(labelNumSplsInterp);
    addAndMakeVisible(labelGuideTrack);
    addAndMakeVisible(labelActivateCh);
    addAndMakeVisible(labelDlySpl);
    addAndMakeVisible(labelDlymSec);
    addAndMakeVisible(labelMaxAmp);
    addAndMakeVisible(labelPromAmp);
    addAndMakeVisible(labelDeltapicos);

    labelThreshold.setText("Threshold", juce::NotificationType::dontSendNotification);
    labelNumSplsInterp.setText("Num Spl Interpolation", juce::NotificationType::dontSendNotification);
    labelGuideTrack.setText("Guide Track", juce::NotificationType::dontSendNotification);
    labelActivateCh.setText("Act Ch", juce::NotificationType::dontSendNotification);
    labelDlySpl.setText("Dly(Smpl)", juce::NotificationType::dontSendNotification);
    labelDlymSec.setText("Dly(mSec)", juce::NotificationType::dontSendNotification);
    labelMaxAmp.setText("Max Amp", juce::NotificationType::dontSendNotification);
    labelPromAmp.setText("Prom Amp", juce::NotificationType::dontSendNotification);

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
    }

    addAndMakeVisible(visuWaveForm);
}

void Visu::changeGuideTrack() {
    delayState->referenceTrack = GuideTrack.getSelectedId() - 1;
    delayState->channelsEnabledForAnalysis.set(GuideTrack.getSelectedId() - 1, false);
    actDatosInit();
}

void Visu::buttonClicked(juce::Button* button) {
    if(button == &ResetButton) {
        for(int i = 0; i < delayState->currentDelayValues.size(); i++) {
            delayState->currentDelayValues.set(i, 0.0f);
            delayState->previousDelayValues.set(i, 0.0f);
        }
        for(int i = 0; i < delayState->delayResults.size(); i++) {
            delayState->delayResults.set(i, 0.0f);
            delayState->sumResults.set(i, 0.0f);
            delayState->correlationResults.set(i, 0.0f);
            delayState->phaseResults.set(i, 0.0f);
        }

        for(int i = 0; i < delayState->maxGlobalAmplitude.size(); i++) {
            delayState->maxGlobalAmplitude.set(i, delayState->detectionThreshold);
            delayState->averageAmplitude.set(i, 0.0f);
        }

        delayState->minimumDelayInSamples = 0;

        for(int i = 0; i < delayState->deltaSamples.size(); i++) {
            delayState->deltaSamples.set(i, 0);
        }

        for(int i = 0; i < delayState->correlationSumIndices.size(); i++) {
            delayState->correlationSumIndices.set(i, 0.0f);
        }
    }
}

Visu::~Visu() {
    stopTimer();
}

void Visu::init(core::DelayState* delaySetup) {
    delayState = delaySetup;
}

void Visu::paint(juce::Graphics& g) {}

void Visu::resized() {
    labelThreshold.setBounds(50, 5, 100, 25);
    sliderThreshold.setBounds(50, 25, getWidth() - 250, 25);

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

    labelDlySpl.setBounds(5, 250, 75, 25);
    labelDlymSec.setBounds(5, 300, 75, 25);
    labelMaxAmp.setBounds(5, 350, 75, 25);
    labelPromAmp.setBounds(5, 400, 75, 25);

    for(int Ch = 0; Ch < 2; Ch++) {
        auto& labelDlyCh = LabelDly[Ch];
        labelDlyCh.setBounds((widthCh * (Ch + 1)) + 20, 250, 50, 25);

        auto& labelDlyChmSec = LabelDlymSec[Ch];
        labelDlyChmSec.setBounds((widthCh * (Ch + 1)) + 20, 300, 50, 25);

        auto& labelMaxLvlCh = LabelMaxLvl[Ch];
        labelMaxLvlCh.setBounds((widthCh * (Ch + 1)) + 20, 350, 50, 25);

        auto& labelPromLvlCh = LabelPromLvl[Ch];
        labelPromLvlCh.setBounds((widthCh * (Ch + 1)) + 20, 400, 50, 25);
    }

    visuWaveForm.setBounds(10, 450, getWidth() - 20, getHeight() - 460);
}

void Visu::actDatosInit() {
    sliderThreshold.setValue(delayState->detectionThreshold);
    sliderNumSplInterpolation.setValue(delayState->numInterpolationSamples);

    ToggleCh1.setToggleState(delayState->channelsEnabledForAnalysis.getUnchecked(0),
                             juce::NotificationType::dontSendNotification);
    ToggleCh2.setToggleState(delayState->channelsEnabledForAnalysis.getUnchecked(1),
                             juce::NotificationType::dontSendNotification);

    startTimer(50);
}

void Visu::timerCallback() {
    for(int Ch = 0; Ch < 2; Ch++) {
        bool isActive = delayState->channelsEnabledForAnalysis.getUnchecked(Ch);
        if(isActive || Ch == delayState->referenceTrack) {
            auto& labelDlyCh = LabelDly[Ch];
            labelDlyCh.setText(juce::String(delayState->currentDelayValues.getUnchecked(Ch)),
                               juce::NotificationType::dontSendNotification);

            auto& labelDlyChmSec = LabelDlymSec[Ch];
            float DlyInmSec = float(delayState->currentDelayValues.getUnchecked(Ch)) / 48;
            labelDlyChmSec.setText(juce::String(DlyInmSec, 2), juce::NotificationType::dontSendNotification);

            auto& labelMaxLvlCh = LabelMaxLvl[Ch];
            labelMaxLvlCh.setText(juce::String(delayState->maxGlobalAmplitude.getUnchecked(Ch), 2),
                                  juce::NotificationType::dontSendNotification);

            auto& labelPromLvlCh = LabelPromLvl[Ch];
            labelPromLvlCh.setText(juce::String(delayState->averageAmplitude.getUnchecked(Ch), 2),
                                   juce::NotificationType::dontSendNotification);
        }
    }
    repaint();
}

void Visu::pushArray(juce::Array<float>* arrayData) {
    visuWaveForm.pushArray(arrayData);
}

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
}

void VisuWaveForm::resized() {}
void VisuWaveForm::pushArray(juce::Array<float>* arrayData) {
    Data.resize(arrayData->size());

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
} // namespace audio_plugin::ui
