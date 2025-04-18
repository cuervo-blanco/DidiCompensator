#pragma once

#include "DidiCompensate/core/DelayState.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <juce_audio_processors/juce_audio_processors.h>

namespace audio_plugin::ui {
class VisuWaveForm : public juce::Component {
public:
    VisuWaveForm();
    ~VisuWaveForm() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void pushArray(juce::Array<float>* arrayData);
    juce::Line<float> lineaFormaDeOnda(int numSample);

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VisuWaveForm)

    juce::Array<float> Data;
};

class Visu : public juce::Component, public juce::Slider::Listener, public juce::Button::Listener, public juce::Timer {
public:
    explicit Visu(core::DelayState* visuSetup, juce::AudioProcessorValueTreeState& apvtsRef);
    ~Visu() override;
    void init(core::DelayState* visuSetup);
    void paint(juce::Graphics&) override;
    void resized() override;

    void timerCallback() override;

    void actDatosInit();

    void sliderValueChanged(juce::Slider* slider) override {
        if(slider == &sliderThreshold) {
            delayState->detectionThreshold = static_cast<float>(sliderThreshold.getValue());
        } else if(slider == &sliderNumSplInterpolation) {
            delayState->numInterpolationSamples = static_cast<int>(sliderNumSplInterpolation.getValue());
        }
    }
    void updateToggleState(juce::ToggleButton* Toggle) {
        if(Toggle == &ToggleCh1) {
            delayState->channelsEnabledForAnalysis.set(0, ToggleCh1.getToggleState());
        } else if(Toggle == &ToggleCh2) {
            delayState->channelsEnabledForAnalysis.set(1, ToggleCh2.getToggleState());
        }
    }

    void buttonClicked(juce::Button* button) override;
    void changeGuideTrack();
    void pushArray(juce::Array<float>* arrayData);

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Visu)
    core::DelayState* delayState;
    juce::AudioProcessorValueTreeState& apvts;

    juce::Slider sliderThreshold;
    juce::Slider sliderNumSplInterpolation;
    juce::Array<float>* threshold;
    juce::Array<bool>* pistasActivas;

    juce::TextButton ActivateButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> activateButtonAttachment;

    juce::TextButton ResetButton;

    juce::ComboBox GuideTrack;
    juce::ToggleButton ToggleCh1, ToggleCh2, ToggleCh3, ToggleCh4, ToggleCh5, ToggleCh6, ToggleCh7, ToggleCh8,
        ToggleCh9, ToggleCh10;

    juce::Label labelThreshold, labelNumSplsInterp, labelGuideTrack, labelActivateCh, labelDlySpl, labelDlymSec,
        labelMaxAmp, labelPromAmp, labelDeltapicos;

    std::array<juce::ToggleButton, 16> ToggleActCh;
    std::array<juce::Label, 16> LabelDly;
    std::array<juce::Label, 16> LabelDlymSec;
    std::array<juce::Label, 16> LabelMaxLvl;
    std::array<juce::Label, 16> LabelPromLvl;
    std::array<juce::Label, 16> LabelDeltaPicos;

    int numTracks;
    VisuWaveForm visuWaveForm;
};
} // namespace audio_plugin::ui
